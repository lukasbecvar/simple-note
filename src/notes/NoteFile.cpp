#include "notes/NoteFile.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <random>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace sn::notes
{
	fs::path pathFromUtf8(std::string_view utf8)
	{
		return fs::path(std::u8string(reinterpret_cast<const char8_t *>(utf8.data()), utf8.size()));
	}

	std::string pathToUtf8(const fs::path &path)
	{
		const std::u8string s = path.u8string();
		return std::string(reinterpret_cast<const char *>(s.data()), s.size());
	}

	namespace
	{
		void setError(std::string *error, std::string message)
		{
			if (error)
			{
				*error = std::move(message);
			}
		}
	}

	bool readFile(const fs::path &path, std::string *content, std::string *error)
	{
		std::ifstream in(path, std::ios::binary);
		if (!in)
		{
			setError(error, "Cannot open " + pathToUtf8(path));
			return false;
		}
		std::string data;
		in.seekg(0, std::ios::end);
		const auto size = in.tellg();
		if (size > 0)
		{
			data.resize(static_cast<std::size_t>(size));
			in.seekg(0, std::ios::beg);
			in.read(data.data(), static_cast<std::streamsize>(data.size()));
		}
		if (in.bad())
		{
			setError(error, "Cannot read " + pathToUtf8(path));
			return false;
		}
		if (content)
		{
			*content = std::move(data);
		}
		return true;
	}

	namespace
	{
		std::string randomSuffix()
		{
			static std::atomic<unsigned> counter{0};
			std::random_device rd;
			const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
			return std::to_string(rd() ^ static_cast<unsigned>(now)) + "-" + std::to_string(counter++);
		}

		void flushToDisk(const fs::path &path)
		{
#ifdef _WIN32
			HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (h != INVALID_HANDLE_VALUE)
			{
				FlushFileBuffers(h);
				CloseHandle(h);
			}
#else
			const int fd = ::open(path.c_str(), O_RDONLY);
			if (fd >= 0)
			{
				::fsync(fd);
				::close(fd);
			}
#endif
		}

		bool replaceFile(const fs::path &from, const fs::path &to, std::string *error)
		{
#ifdef _WIN32
			if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			{
				setError(error, "Cannot replace " + pathToUtf8(to) + " (error " + std::to_string(GetLastError()) + ")");
				return false;
			}
#else
			std::error_code ec;
			fs::rename(from, to, ec);
			if (ec)
			{
				setError(error, "Cannot replace " + pathToUtf8(to) + ": " + ec.message());
				return false;
			}
#endif
			return true;
		}

		bool writeTemp(const fs::path &temp, std::string_view content, std::string *error)
		{
			std::ofstream out(temp, std::ios::binary | std::ios::trunc);
			if (!out)
			{
				setError(error, "Cannot create " + pathToUtf8(temp));
				return false;
			}
			out.write(content.data(), static_cast<std::streamsize>(content.size()));
			out.flush();
			if (!out)
			{
				setError(error, "Cannot write " + pathToUtf8(temp));
				return false;
			}
			return true;
		}
	}

	bool writeFileAtomic(const fs::path &path, std::string_view content, std::string *error)
	{
		const fs::path dir = path.has_parent_path() ? path.parent_path() : fs::path(".");
		std::string tempName(".");
		tempName.append(pathToUtf8(path.filename())).append(".sn-").append(randomSuffix()).append(".tmp");
		const fs::path temp = dir / pathFromUtf8(tempName);

		if (!writeTemp(temp, content, error))
		{
			std::error_code ignored;
			fs::remove(temp, ignored);
			return false;
		}
		flushToDisk(temp);

		// keep the permissions of an existing note
		std::error_code ec;
		const auto status = fs::status(path, ec);
		if (!ec && fs::exists(status))
		{
			fs::permissions(temp, status.permissions(), fs::perm_options::replace, ec);
		}

		if (!replaceFile(temp, path, error))
		{
			std::error_code ignored;
			fs::remove(temp, ignored);
			return false;
		}
		return true;
	}

	std::uint64_t contentHash(std::string_view content)
	{
		std::uint64_t hash = 14695981039346656037ull;
		for (unsigned char const c : content)
		{
			hash ^= c;
			hash *= 1099511628211ull;
		}
		return hash;
	}

	NoteText decodeNote(std::string raw)
	{
		NoteText note;
		if (raw.size() >= 3 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0)
		{
			note.hadBom = true;
			raw.erase(0, 3);
		}
		std::size_t crlfCount = 0;
		std::size_t lfCount = 0;
		std::string text;
		text.reserve(raw.size());
		for (std::size_t i = 0; i < raw.size(); ++i)
		{
			if (raw[i] == '\r' && i + 1 < raw.size() && raw[i + 1] == '\n')
			{
				++crlfCount;
				continue;
			}
			if (raw[i] == '\n' && (i == 0 || raw[i - 1] != '\r'))
			{
				++lfCount;
			}
			text += raw[i];
		}
		note.crlf = crlfCount > lfCount;
		note.text = std::move(text);
		return note;
	}

	std::string encodeNote(std::string_view text, bool bom, bool crlf)
	{
		std::string out;
		out.reserve(text.size() + 8);
		if (bom)
		{
			out += "\xEF\xBB\xBF";
		}
		for (char const c : text)
		{
			if (c == '\n' && crlf)
			{
				out += '\r';
			}
			out += c;
		}
		return out;
	}
}
