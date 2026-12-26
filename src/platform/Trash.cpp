#include "platform/Trash.h"
#include "notes/NoteFile.h"
#include "platform/Paths.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sn
{
#ifdef _WIN32
	bool moveToTrash(const std::string &path)
	{
		std::wstring from = notes::pathFromUtf8(path).make_preferred().wstring();
		from.push_back(L'\0');
		SHFILEOPSTRUCTW operation{};
		operation.wFunc = FO_DELETE;
		operation.pFrom = from.c_str();
		operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
		return SHFileOperationW(&operation) == 0 && !operation.fAnyOperationsAborted;
	}
#else
	namespace
	{
		bool writeAll(int file, const std::string &content)
		{
			std::size_t written = 0;
			while (written < content.size())
			{
				const ssize_t count = write(file, content.data() + written, content.size() - written);
				if (count < 0 && errno == EINTR)
				{
					continue;
				}
				if (count <= 0)
				{
					return false;
				}
				written += static_cast<std::size_t>(count);
			}
			return true;
		}

		bool ensureFolder(const std::string &path)
		{
			struct stat info{};
			if (mkdir(path.c_str(), 0700) != 0 && errno != EEXIST)
			{
				return false;
			}
			return lstat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && info.st_uid == getuid();
		}

		// first folder of the file system the path is on
		std::string mountPoint(const std::string &path, dev_t device)
		{
			std::string folder = paths::parent(path);
			while (folder.size() > 1)
			{
				const std::string above = paths::parent(folder);
				struct stat info{};
				if (stat(above.c_str(), &info) != 0 || info.st_dev != device)
				{
					break;
				}
				folder = above;
			}
			return folder;
		}
	}

	// freedesktop.org trash specification
	bool moveToTrash(const std::string &path)
	{
		struct stat source{};
		struct stat home{};
		if (lstat(path.c_str(), &source) != 0)
		{
			return false;
		}
		const std::string data = paths::dataHome();
		std::error_code code;
		std::filesystem::create_directories(notes::pathFromUtf8(data), code);
		std::string trash = data + "/Trash";
		std::string recorded = path;
		if (stat(data.c_str(), &home) != 0 || home.st_dev != source.st_dev)
		{
			// a rename cannot cross file systems, every drive has its own trash
			const std::string top = mountPoint(path, source.st_dev);
			const std::string user = std::to_string(getuid());
			const std::string shared = paths::join(top, ".Trash");
			struct stat info{};
			const bool usable = lstat(shared.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && (info.st_mode & S_ISVTX);
			trash = usable && ensureFolder(shared + "/" + user) ? shared + "/" + user : paths::join(top, ".Trash-" + user);
			recorded = paths::relative(path, top);
		}
		if (!ensureFolder(trash) || !ensureFolder(trash + "/files") || !ensureFolder(trash + "/info"))
		{
			return false;
		}

		const std::time_t now = std::time(nullptr);
		std::tm local{};
		localtime_r(&now, &local);
		char date[32] = {};
		std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &local);
		const std::string info = "[Trash Info]\nPath=" + paths::percentEncode(recorded) + "\nDeletionDate=" + date + "\n";
		const std::string base = paths::fileName(path);
		for (int attempt = 1; attempt < 10000; ++attempt)
		{
			const std::string name = attempt == 1 ? base : base + "." + std::to_string(attempt);
			const std::string infoFile = trash + "/info/" + name + ".trashinfo";
			// creating the info file reserves the name
			const int file = open(infoFile.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
			if (file < 0)
			{
				if (errno == EEXIST)
				{
					continue;
				}
				return false;
			}
			const std::string target = trash + "/files/" + name;
			struct stat existing{};
			const bool written = writeAll(file, info);
			close(file);
			const bool taken = lstat(target.c_str(), &existing) == 0;
			if (written && !taken && rename(path.c_str(), target.c_str()) == 0)
			{
				return true;
			}
			unlink(infoFile.c_str());
			if (!taken)
			{
				return false;
			}
		}
		return false;
	}
#endif
}
