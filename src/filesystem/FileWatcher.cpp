#include "filesystem/FileWatcher.h"
#include "base/Log.h"
#include "notes/NoteFile.h"
#include "platform/Paths.h"
#include <atomic>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <system_error>
#include <thread>
#include <tuple>

#ifndef _WIN32
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace sn
{
#ifdef _WIN32
	// compares folder contents twice a second
	class FileWatcher::Backend
	{
		public:
			explicit Backend(FileWatcher *owner): m_owner(owner), m_timer(kInterval, [this] { check(); }) { m_timer.start(); }

			void watch(const std::set<std::string> &folders)
			{
				for (auto it = m_folders.begin(); it != m_folders.end();)
				{
					it = folders.contains(it->first) ? std::next(it) : m_folders.erase(it);
				}
				for (const std::string &folder : folders)
				{
					if (!m_folders.contains(folder))
					{
						m_folders[folder] = snapshot(folder);
					}
				}
			}

		private:
			static constexpr int kInterval = 500;
			using Snapshot = std::map<std::string, std::pair<fs::file_time_type, std::uintmax_t>>;

			static Snapshot snapshot(const std::string &folder)
			{
				Snapshot result;
				std::error_code code;
				for (fs::directory_iterator it(notes::pathFromUtf8(folder), code), end; !code && it != end; it.increment(code))
				{
					std::error_code ignored;
					const bool file = it->is_regular_file(ignored);
					result[notes::pathToUtf8(it->path().filename())] = file ? std::pair(it->last_write_time(ignored), it->file_size(ignored)) : std::pair(fs::file_time_type{}, std::uintmax_t{0});
				}
				return result;
			}

			void check()
			{
				std::vector<std::tuple<std::string, std::string, bool>> changes;
				for (auto &[folder, known] : m_folders)
				{
					Snapshot current = snapshot(folder);
					for (const auto &[name, state] : current)
					{
						const auto before = known.find(name);
						if (before == known.end() || before->second != state)
						{
							changes.emplace_back(folder, name, before == known.end());
						}
					}
					for (const auto &[name, state] : known)
					{
						if (!current.contains(name))
						{
							changes.emplace_back(folder, name, true);
						}
					}
					known = std::move(current);
				}
				m_timer.start();
				for (const auto &[folder, name, structural] : changes)
				{
					m_owner->onChange(folder, name, structural);
				}
			}

			FileWatcher *m_owner = nullptr;
			std::map<std::string, Snapshot> m_folders;
			Timer m_timer;
	};
#else
	class FileWatcher::Backend
	{
		public:
			explicit Backend(FileWatcher *owner): m_owner(owner), m_inotify(inotify_init1(IN_NONBLOCK | IN_CLOEXEC)), m_stop(eventfd(0, EFD_CLOEXEC))
			{
				if (m_inotify < 0 || m_stop < 0)
				{
					log::warn("watcher", std::string("cannot watch files: ") + std::strerror(errno));
					return;
				}
				m_thread = std::thread([this] { run(); });
			}

			~Backend()
			{
				if (m_thread.joinable())
				{
					const std::uint64_t one = 1;
					if (write(m_stop, &one, sizeof(one)) == sizeof(one))
					{
						m_thread.join();
					}
				}
				for (const int file : {m_inotify, m_stop})
				{
					if (file >= 0)
					{
						close(file);
					}
				}
			}

			Backend(const Backend &) = delete;
			Backend &operator=(const Backend &) = delete;

			void watch(const std::set<std::string> &folders)
			{
				if (m_inotify < 0)
				{
					return;
				}
				const std::lock_guard lock(m_mutex);
				for (auto it = m_folders.begin(); it != m_folders.end();)
				{
					if (folders.contains(it->second))
					{
						++it;
						continue;
					}
					inotify_rm_watch(m_inotify, it->first);
					it = m_folders.erase(it);
				}
				// adding a known folder again gives the same id, a recreated one gets a new id
				for (const std::string &folder : folders)
				{
					const int id = inotify_add_watch(m_inotify, folder.c_str(), IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE | IN_MODIFY | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR);
					if (id >= 0)
					{
						m_folders[id] = folder;
					}
					else if (errno == ENOSPC && !m_limitReported)
					{
						m_limitReported = true;
						log::warn("watcher", "too many folders to watch, " + folder + " and others are left out");
					}
				}
			}

		private:
			void run()
			{
				alignas(inotify_event) char buffer[16384];
				while (true)
				{
					pollfd files[] = {{m_inotify, POLLIN, 0}, {m_stop, POLLIN, 0}};
					if (poll(files, 2, -1) < 0 && errno != EINTR)
					{
						return;
					}
					if (files[1].revents)
					{
						return;
					}
					const ssize_t size = read(m_inotify, buffer, sizeof(buffer));
					for (ssize_t at = 0; at < size;)
					{
						const auto *event = reinterpret_cast<const inotify_event *>(buffer + at);
						report(*event);
						at += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
					}
				}
			}

			// watcher thread
			void report(const inotify_event &event)
			{
				std::string folder;
				{
					const std::lock_guard lock(m_mutex);
					const auto known = m_folders.find(event.wd);
					if (known == m_folders.end())
					{
						return;
					}
					folder = known->second;
					if (event.mask & IN_IGNORED)
					{
						m_folders.erase(known);
						return;
					}
				}
				const std::string name = event.len > 0 ? event.name : "";
				const bool structural = !(event.mask & (IN_CLOSE_WRITE | IN_MODIFY));
				const std::weak_ptr<bool> alive = m_alive;
				EventLoop::instance().post(
					[owner = m_owner, alive, folder, name, structural]
					{
						if (!alive.expired())
						{
							owner->onChange(folder, name, structural);
						}
					}
				);
			}

			FileWatcher *m_owner = nullptr;
			int m_inotify = -1;
			int m_stop = -1;
			std::mutex m_mutex;
			std::map<int, std::string> m_folders; // guarded by m_mutex
			bool m_limitReported = false;
			std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
			std::thread m_thread;
	};
#endif

	FileWatcher::FileWatcher():
		m_treeTimer(250,
			[this]
			{
				refreshFolders();
				treeChanged.emit();
			}
		),
		m_fileTimer(150,
			[this]
			{
				if (!m_file.empty())
				{
					fileChanged.emit(m_file);
				}
			}
		),
		m_backend(std::make_unique<Backend>(this))
	{
	}

	FileWatcher::~FileWatcher() = default;

	void FileWatcher::setRoot(const std::string &root)
	{
		m_root = root;
		refreshFolders();
	}

	void FileWatcher::setExtraFolders(const std::vector<std::string> &folders)
	{
		m_extraFolders = folders;
		refreshFolders();
	}

	void FileWatcher::setWatchedFile(const std::string &file)
	{
		m_file = file;
		m_fileTimer.stop();
	}

	void FileWatcher::refreshFolders()
	{
		std::set<std::string> wanted;
		if (paths::isFolder(m_root))
		{
			wanted.insert(m_root);
			std::error_code code;
			fs::recursive_directory_iterator it(notes::pathFromUtf8(m_root), fs::directory_options::skip_permission_denied, code);
			for (const fs::recursive_directory_iterator end; !code && it != end; it.increment(code))
			{
				std::error_code ignored;
				if (!it->is_directory(ignored) || it->is_symlink(ignored))
				{
					continue;
				}
				if (notes::pathToUtf8(it->path().filename()).starts_with('.'))
				{
					it.disable_recursion_pending();
					continue;
				}
				wanted.insert(paths::clean(notes::pathToUtf8(it->path())));
			}
		}
		for (const std::string &folder : m_extraFolders)
		{
			if (paths::isFolder(folder))
			{
				wanted.insert(folder);
			}
		}
		m_backend->watch(wanted);
	}

	void FileWatcher::onChange(const std::string &folder, const std::string &name, bool structural)
	{
		if (structural)
		{
			m_treeTimer.start();
		}
		if (!m_file.empty() && (name.empty() || paths::join(folder, name) == m_file))
		{
			m_fileTimer.start();
		}
	}
}
