#include "notes/NoteManager.h"
#include <algorithm>
#include <cctype>
#include <iterator>
#include <system_error>

namespace fs = std::filesystem;

namespace sn::notes
{
	namespace
	{
		std::string lowerAscii(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return s;
		}

		void setError(std::string *error, std::string message)
		{
			if (error)
			{
				*error = std::move(message);
			}
		}

		fs::path normalized(const fs::path &p)
		{
			std::error_code ec;
			fs::path abs = fs::absolute(p, ec);
			if (ec)
			{
				abs = p;
			}
			return abs.lexically_normal();
		}

		void sortEntries(std::vector<NoteEntry> &entries)
		{
			std::sort(entries.begin(), entries.end(),
				[](const NoteEntry &a, const NoteEntry &b)
				{
					if (a.isFolder != b.isFolder)
					{
						return a.isFolder;
					}
					const std::string la = lowerAscii(a.name);
					const std::string lb = lowerAscii(b.name);
					return la != lb ? la < lb : a.name < b.name;
				}
			);
		}
	}

	NoteManager::NoteManager(fs::path root): m_root(normalized(root)) {}

	bool NoteManager::isNoteFile(const fs::path &path)
	{
		const std::string ext = lowerAscii(pathToUtf8(path.extension()));
		return ext == ".md" || ext == ".txt";
	}

	bool NoteManager::isPlainTextFile(const fs::path &path)
	{
		return lowerAscii(pathToUtf8(path.extension())) == ".txt";
	}

	std::string NoteManager::displayName(const fs::path &path)
	{
		return pathToUtf8(isNoteFile(path) ? path.stem() : path.filename());
	}

	std::string NoteManager::validateName(std::string_view name)
	{
		if (name.empty() || name.find_first_not_of(' ') == std::string_view::npos)
		{
			return "The name cannot be empty.";
		}
		if (name == "." || name == "..")
		{
			return "This name is reserved.";
		}
		if (name.front() == '.')
		{
			return "The name cannot start with a dot.";
		}
		if (name.back() == '.' || name.back() == ' ')
		{
			return "The name cannot end with a dot or a space.";
		}
		for (char const c : name)
		{
			if (static_cast<unsigned char>(c) < 32 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos)
			{
				return "The name cannot contain any of these characters: < > : \" / \\ | ? *";
			}
		}
		if (name.size() > 200)
		{
			return "The name is too long.";
		}
		// reserved device names on windows
		std::string upper(name);
		std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
		const std::string stem = upper.substr(0, upper.find('.'));
		static const char *reserved[] = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
		for (const char *r : reserved)
		{
			if (stem == r)
			{
				return "This name is reserved by the operating system.";
			}
		}
		return {};
	}

	bool NoteManager::contains(const fs::path &path) const
	{
		const fs::path p = normalized(path);
		auto rootIt = m_root.begin();
		auto pathIt = p.begin();
		for (; rootIt != m_root.end(); ++rootIt, ++pathIt)
		{
			if (rootIt->empty() && std::next(rootIt) == m_root.end())
			{
				break; // trailing separator
			}
			if (pathIt == p.end() || *rootIt != *pathIt)
			{
				return false;
			}
		}
		return true;
	}

	bool NoteManager::isInside(const fs::path &path, std::string *error) const
	{
		if (contains(path))
		{
			return true;
		}
		setError(error, "The path is outside of the notes folder: " + pathToUtf8(path));
		return false;
	}

	namespace
	{
		void scanFolder(const fs::path &dir, std::vector<NoteEntry> &out, int depth)
		{
			if (depth > 32)
			{
				return; // guard against symlink loops
			}
			std::error_code ec;
			fs::directory_iterator const it(dir, fs::directory_options::skip_permission_denied, ec);
			if (ec)
			{
				return;
			}
			for (const auto &entry : it)
			{
				const std::string fileName = pathToUtf8(entry.path().filename());
				if (fileName.empty() || fileName.front() == '.')
				{
					continue;
				}
				std::error_code typeEc;
				if (entry.is_directory(typeEc))
				{
					NoteEntry folder;
					folder.path = entry.path();
					folder.name = fileName;
					folder.isFolder = true;
					scanFolder(folder.path, folder.children, depth + 1);
					out.push_back(std::move(folder));
				}
				else if (entry.is_regular_file(typeEc) && NoteManager::isNoteFile(entry.path()))
				{
					NoteEntry note;
					note.path = entry.path();
					note.name = NoteManager::displayName(entry.path());
					out.push_back(std::move(note));
				}
			}
			sortEntries(out);
		}
	}

	std::vector<NoteEntry> NoteManager::scan() const
	{
		std::vector<NoteEntry> result;
		scanFolder(m_root, result, 0);
		return result;
	}

	std::optional<fs::path> NoteManager::uniquePath(const fs::path &folder, std::string_view baseName, std::string_view extension, std::string *error) const
	{
		for (int i = 1; i < 10000; ++i)
		{
			std::string name(baseName);
			if (i > 1)
			{
				name.append(" ").append(std::to_string(i));
			}
			name += extension;
			const fs::path candidate = folder / pathFromUtf8(name);
			std::error_code ec;
			if (!fs::exists(candidate, ec))
			{
				return candidate;
			}
		}
		setError(error, "Cannot find a free name in " + pathToUtf8(folder));
		return std::nullopt;
	}

	std::optional<fs::path> NoteManager::createNote(const fs::path &folder, std::string_view baseName, std::string_view content, std::string_view extension, std::string *error)
	{
		if (extension != ".md" && extension != ".txt")
		{
			setError(error, "Notes can only be .md or .txt files.");
			return std::nullopt;
		}
		const fs::path dir = folder.empty() ? m_root : normalized(folder);
		if (!isInside(dir, error))
		{
			return std::nullopt;
		}
		if (const std::string invalid = validateName(baseName); !invalid.empty())
		{
			setError(error, invalid);
			return std::nullopt;
		}
		std::error_code ec;
		fs::create_directories(dir, ec);
		const std::optional<fs::path> path = uniquePath(dir, baseName, extension, error);
		if (!path || !writeFileAtomic(*path, content, error))
		{
			return std::nullopt;
		}
		return path;
	}

	std::optional<fs::path> NoteManager::createFolder(const fs::path &folder, std::string_view baseName, std::string *error)
	{
		const fs::path dir = folder.empty() ? m_root : normalized(folder);
		if (!isInside(dir, error))
		{
			return std::nullopt;
		}
		if (const std::string invalid = validateName(baseName); !invalid.empty())
		{
			setError(error, invalid);
			return std::nullopt;
		}
		const std::optional<fs::path> path = uniquePath(dir, baseName, "", error);
		if (!path)
		{
			return std::nullopt;
		}
		std::error_code ec;
		if (!fs::create_directories(*path, ec) || ec)
		{
			setError(error, "Cannot create folder " + pathToUtf8(*path) + (ec ? ": " + ec.message() : ""));
			return std::nullopt;
		}
		return path;
	}

	std::optional<fs::path> NoteManager::rename(const fs::path &entry, std::string_view newName, std::string *error)
	{
		const fs::path from = normalized(entry);
		if (!isInside(from, error))
		{
			return std::nullopt;
		}
		if (from == m_root)
		{
			setError(error, "The notes folder itself cannot be renamed here.");
			return std::nullopt;
		}

		std::error_code ec;
		const bool isFolder = fs::is_directory(from, ec);
		if (!isFolder && !isNoteFile(from))
		{
			setError(error, "Only notes and folders can be renamed.");
			return std::nullopt;
		}

		std::string name(newName);
		std::string extension = isFolder ? std::string() : pathToUtf8(from.extension());
		if (!isFolder && isNoteFile(pathFromUtf8(name)))
		{
			// a typed ".md" or ".txt" chooses the note type
			extension = lowerAscii(pathToUtf8(pathFromUtf8(name).extension()));
			name.resize(name.size() - extension.size());
		}
		if (const std::string invalid = validateName(name); !invalid.empty())
		{
			setError(error, invalid);
			return std::nullopt;
		}

		const fs::path to = from.parent_path() / pathFromUtf8(name + extension);
		if (to == from)
		{
			return from;
		}

		// a case-only rename is allowed on case-insensitive filesystems
		const bool sameEntry = fs::exists(to, ec) && fs::equivalent(from, to, ec);
		if (fs::exists(to, ec) && !sameEntry)
		{
			setError(error, "\"" + name + "\" already exists.");
			return std::nullopt;
		}

		fs::rename(from, to, ec);
		if (ec)
		{
			setError(error, "Cannot rename: " + ec.message());
			return std::nullopt;
		}
		return to;
	}

	std::optional<fs::path> NoteManager::move(const fs::path &entry, const fs::path &targetFolder, std::string *error)
	{
		const fs::path from = normalized(entry);
		const fs::path dir = targetFolder.empty() ? m_root : normalized(targetFolder);
		if (!isInside(from, error) || !isInside(dir, error))
		{
			return std::nullopt;
		}
		if (from == m_root)
		{
			setError(error, "The notes folder cannot be moved.");
			return std::nullopt;
		}

		std::error_code ec;
		if (!fs::is_directory(dir, ec))
		{
			setError(error, "The target is not a folder.");
			return std::nullopt;
		}
		const bool isFolder = fs::is_directory(from, ec);
		if (!isFolder && !isNoteFile(from))
		{
			setError(error, "Only notes and folders can be moved.");
			return std::nullopt;
		}
		if (isFolder && NoteManager(from).contains(dir))
		{
			setError(error, "A folder cannot be moved into itself.");
			return std::nullopt;
		}

		const fs::path to = dir / from.filename();
		if (to == from)
		{
			return from;
		}
		if (fs::exists(to, ec))
		{
			setError(error, "\"" + pathToUtf8(from.filename()) + "\" already exists in the target folder.");
			return std::nullopt;
		}
		fs::rename(from, to, ec);
		if (ec)
		{
			setError(error, "Cannot move: " + ec.message());
			return std::nullopt;
		}
		return to;
	}

	bool NoteManager::folderContainsOnlyNotes(const fs::path &folder) const
	{
		std::error_code ec;
		for (fs::recursive_directory_iterator it(folder, fs::directory_options::none, ec), end; !ec && it != end; it.increment(ec))
		{
			std::error_code typeEc;
			if (it->is_directory(typeEc))
			{
				continue;
			}
			if (!it->is_regular_file(typeEc) || !isNoteFile(it->path()))
			{
				return false;
			}
		}
		return !ec;
	}

	bool NoteManager::remove(const fs::path &entry, std::string *error)
	{
		const fs::path path = normalized(entry);
		if (!isInside(path, error))
		{
			return false;
		}
		if (path == m_root)
		{
			setError(error, "The notes folder itself cannot be deleted.");
			return false;
		}

		std::error_code ec;
		if (fs::is_directory(path, ec))
		{
			if (!folderContainsOnlyNotes(path))
			{
				setError(error, "The folder contains files that are not notes, so it was not deleted.");
				return false;
			}
			fs::remove_all(path, ec);
		}
		else if (isNoteFile(path))
		{
			fs::remove(path, ec);
		}
		else
		{
			setError(error, "Only notes and folders can be deleted.");
			return false;
		}
		if (ec)
		{
			setError(error, "Cannot delete: " + ec.message());
			return false;
		}
		return true;
	}
}
