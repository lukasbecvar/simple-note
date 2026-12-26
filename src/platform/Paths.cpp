#include "platform/Paths.h"
#include "base/Text.h"
#include "notes/NoteFile.h"
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace sn::paths
{
	namespace
	{
		fs::path toPath(std::string_view path)
		{
			return notes::pathFromUtf8(path);
		}

		std::string fromPath(const fs::path &path)
		{
			std::string result = notes::pathToUtf8(path);
#ifdef _WIN32
			result = text::replaceAll(std::move(result), "\\", "/");
#endif
			return result;
		}

#ifdef _WIN32
		std::string knownFolder(const KNOWNFOLDERID &id)
		{
			PWSTR raw = nullptr;
			std::string result;
			if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)))
			{
				result = fromPath(fs::path(raw));
			}
			CoTaskMemFree(raw);
			return result;
		}
#else
		std::string environment(const char *name)
		{
			const char *value = std::getenv(name);
			return value ? std::string(value) : std::string();
		}

		// folder set in the user's xdg configuration
		std::string xdgUserFolder(std::string_view name)
		{
			const std::string config = environment("XDG_CONFIG_HOME");
			std::ifstream in(toPath(config.empty() ? home() + "/.config/user-dirs.dirs" : config + "/user-dirs.dirs"));
			const std::string prefix = std::string(name) + "=\"";
			std::string line;
			while (std::getline(in, line))
			{
				if (!line.starts_with(prefix))
				{
					continue;
				}
				const std::string value = line.substr(prefix.size(), line.rfind('"') - prefix.size());
				return text::replaceAll(value, "$HOME", home());
			}
			return {};
		}
#endif
	}

	std::string home()
	{
#ifdef _WIN32
		return knownFolder(FOLDERID_Profile);
#else
		const std::string value = environment("HOME");
		return value.empty() ? "/" : value;
#endif
	}

	std::string documents()
	{
#ifdef _WIN32
		const std::string folder = knownFolder(FOLDERID_Documents);
#else
		const std::string folder = xdgUserFolder("XDG_DOCUMENTS_DIR");
#endif
		return folder.empty() ? join(home(), "Documents") : clean(folder);
	}

	std::string configFile()
	{
#ifdef _WIN32
		return knownFolder(FOLDERID_RoamingAppData) + "/SimpleNote/SimpleNote.ini";
#else
		// same file as the versions built on qt
		const std::string config = environment("XDG_CONFIG_HOME");
		return (config.empty() ? home() + "/.config" : config) + "/SimpleNote/SimpleNote.conf";
#endif
	}

	std::string dataHome()
	{
#ifdef _WIN32
		return knownFolder(FOLDERID_LocalAppData);
#else
		const std::string data = environment("XDG_DATA_HOME");
		return data.empty() ? home() + "/.local/share" : data;
#endif
	}

	std::string clean(std::string_view path)
	{
		if (path.empty())
		{
			return {};
		}
		std::error_code code;
		fs::path absolute = fs::absolute(toPath(path), code);
		if (code)
		{
			absolute = toPath(path);
		}
		std::string result = fromPath(absolute.lexically_normal());
		while (result.size() > 1 && result.back() == '/' && result[result.size() - 2] != ':')
		{
			result.pop_back();
		}
		return result;
	}

	std::string resolve(std::string_view pathOrUrl)
	{
		std::string path = text::trimmed(pathOrUrl);
		if (path.starts_with("file:"))
		{
			path = path.substr(5);
			if (path.starts_with("//"))
			{
				// the host part, empty or localhost
				const std::size_t slash = path.find('/', 2);
				path = slash == std::string::npos ? std::string() : path.substr(slash);
			}
			path = percentDecode(path);
#ifdef _WIN32
			if (path.size() > 2 && path[0] == '/' && path[2] == ':')
			{
				path.erase(0, 1);
			}
#endif
		}
		if (path == "~" || path.starts_with("~/"))
		{
			path = home() + path.substr(1);
		}
		return clean(path);
	}

	std::string join(std::string_view folder, std::string_view name)
	{
		std::string result(folder);
		if (!result.empty() && result.back() != '/')
		{
			result += '/';
		}
		return result.append(name);
	}

	std::string parent(std::string_view path)
	{
		return fromPath(toPath(path).parent_path());
	}

	std::string fileName(std::string_view path)
	{
		return fromPath(toPath(path).filename());
	}

	std::string baseName(std::string_view path)
	{
		const std::string name = fileName(path);
		return name.substr(0, name.rfind('.'));
	}

	std::string suffix(std::string_view path)
	{
		const std::string name = fileName(path);
		const std::size_t dot = name.rfind('.');
		return dot == std::string::npos ? std::string() : name.substr(dot + 1);
	}

	std::string relative(std::string_view path, std::string_view folder)
	{
		return fromPath(toPath(path).lexically_relative(toPath(folder)));
	}

	bool isUnder(std::string_view path, std::string_view folder)
	{
		return path == folder || (path.size() > folder.size() && path.starts_with(folder) && (path[folder.size()] == '/' || folder.ends_with('/')));
	}

	bool exists(std::string_view path)
	{
		std::error_code code;
		return !path.empty() && fs::exists(toPath(path), code);
	}

	bool isFolder(std::string_view path)
	{
		std::error_code code;
		return !path.empty() && fs::is_directory(toPath(path), code);
	}

	bool isFile(std::string_view path)
	{
		std::error_code code;
		return !path.empty() && fs::is_regular_file(toPath(path), code);
	}

	bool isWritable(std::string_view path)
	{
#ifdef _WIN32
		return _waccess(toPath(path).c_str(), 2) == 0;
#else
		return access(std::string(path).c_str(), W_OK) == 0;
#endif
	}

	std::string display(std::string_view path)
	{
		const std::string base = home();
		if (base.size() > 1 && isUnder(path, base))
		{
			return "~" + std::string(path.substr(base.size()));
		}
		return std::string(path);
	}

	std::string percentDecode(std::string_view encoded)
	{
		std::string result;
		for (std::size_t i = 0; i < encoded.size(); ++i)
		{
			const bool escape = encoded[i] == '%' && i + 2 < encoded.size() && std::isxdigit(static_cast<unsigned char>(encoded[i + 1])) && std::isxdigit(static_cast<unsigned char>(encoded[i + 2]));
			if (escape)
			{
				result += static_cast<char>(std::stoi(std::string(encoded.substr(i + 1, 2)), nullptr, 16));
				i += 2;
			}
			else
			{
				result += encoded[i];
			}
		}
		return result;
	}

	std::string percentEncode(std::string_view path)
	{
		constexpr std::string_view kDigits = "0123456789ABCDEF";
		constexpr std::string_view kSafe = "/-._~:";
		std::string result;
		for (const char ch : path)
		{
			const auto byte = static_cast<unsigned char>(ch);
			if ((byte < 0x80 && std::isalnum(byte)) || kSafe.find(ch) != std::string_view::npos)
			{
				result += ch;
			}
			else
			{
				result += '%';
				result += kDigits[byte >> 4];
				result += kDigits[byte & 0x0F];
			}
		}
		return result;
	}

	std::string toFileUrl(std::string_view path)
	{
		return (path.starts_with('/') ? "file://" : "file:///") + percentEncode(path);
	}
}
