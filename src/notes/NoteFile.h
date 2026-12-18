#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace sn::notes
{
	std::filesystem::path pathFromUtf8(std::string_view utf8);
	std::string pathToUtf8(const std::filesystem::path &path);
	[[nodiscard]] bool readFile(const std::filesystem::path &path, std::string *content, std::string *error);
	[[nodiscard]] bool writeFileAtomic(const std::filesystem::path &path, std::string_view content, std::string *error);
	std::uint64_t contentHash(std::string_view content);

	struct NoteText
	{
		std::string text;
		bool hadBom = false;
		bool crlf = false;
	};

	NoteText decodeNote(std::string raw);
	std::string encodeNote(std::string_view text, bool bom, bool crlf);
}
