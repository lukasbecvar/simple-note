#pragma once
#include <string>
#include <string_view>
#include <vector>

// utf-8 helpers
namespace sn::text
{
	constexpr char32_t kReplacement = 0xFFFD;

	// decodes one code point and moves the position behind it, invalid bytes give kReplacement
	char32_t decode(std::string_view utf8, std::size_t &position);
	void append(std::string &utf8, char32_t ch);
	std::u32string toUtf32(std::string_view utf8);
	std::string toUtf8(std::u32string_view text);
	char32_t toLower(char32_t ch);
	std::string toLower(std::string_view utf8);
	bool isLetterOrNumber(char32_t ch);
	bool isSpace(char32_t ch);
	// combining marks, joiners and modifiers that never start a visible character
	bool extendsCharacter(char32_t ch);
	std::string trimmed(std::string_view utf8);
	bool containsIgnoreCase(std::string_view text, std::string_view needle);
	bool startsWithIgnoreCase(std::string_view text, std::string_view prefix);
	int compareIgnoreCase(std::string_view a, std::string_view b);
	std::vector<std::string> split(std::string_view text, char separator);
	std::string join(const std::vector<std::string> &parts, std::string_view separator);
	std::string replaceAll(std::string text, std::string_view from, std::string_view to);
	// replaces %1 in a message
	std::string arg(std::string_view message, std::string_view value);
}
