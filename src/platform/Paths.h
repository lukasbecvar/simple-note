#pragma once
#include <string>
#include <string_view>

// utf-8 paths with forward slashes
namespace sn::paths
{
	std::string home();
	std::string documents();
	std::string configFile();
	std::string dataHome();
	// absolute path without dots and trailing slashes
	std::string clean(std::string_view path);
	// local path, file:// url or ~/path to a clean absolute path
	std::string resolve(std::string_view pathOrUrl);
	std::string join(std::string_view folder, std::string_view name);
	std::string parent(std::string_view path);
	std::string fileName(std::string_view path);
	// file name without the last extension
	std::string baseName(std::string_view path);
	// extension without the dot
	std::string suffix(std::string_view path);
	std::string relative(std::string_view path, std::string_view folder);
	bool isUnder(std::string_view path, std::string_view folder);
	bool exists(std::string_view path);
	bool isFolder(std::string_view path);
	bool isFile(std::string_view path);
	bool isWritable(std::string_view path);
	// home folder shortened to ~
	std::string display(std::string_view path);
	std::string percentDecode(std::string_view text);
	std::string percentEncode(std::string_view path);
	std::string toFileUrl(std::string_view path);
}
