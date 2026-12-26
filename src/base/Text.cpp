#include "base/Text.h"
#include <hb.h>

namespace sn::text
{
	char32_t decode(std::string_view utf8, std::size_t &position)
	{
		const auto byte = [&](std::size_t index) { return static_cast<unsigned char>(utf8[index]); };
		const unsigned char first = byte(position++);
		if (first < 0x80)
		{
			return first;
		}
		int extra = 0;
		char32_t value = 0;
		char32_t smallest = 0;
		if (first >= 0xC2 && first <= 0xDF)
		{
			extra = 1;
			value = first & 0x1F;
			smallest = 0x80;
		}
		else if (first >= 0xE0 && first <= 0xEF)
		{
			extra = 2;
			value = first & 0x0F;
			smallest = 0x800;
		}
		else if (first >= 0xF0 && first <= 0xF4)
		{
			extra = 3;
			value = first & 0x07;
			smallest = 0x10000;
		}
		else
		{
			return kReplacement;
		}
		for (int i = 0; i < extra; ++i)
		{
			if (position >= utf8.size() || (byte(position) & 0xC0) != 0x80)
			{
				return kReplacement;
			}
			value = (value << 6) | (byte(position++) & 0x3F);
		}
		const bool surrogate = value >= 0xD800 && value <= 0xDFFF;
		return value < smallest || value > 0x10FFFF || surrogate ? kReplacement : value;
	}

	void append(std::string &utf8, char32_t ch)
	{
		if (ch < 0x80)
		{
			utf8 += static_cast<char>(ch);
		}
		else if (ch < 0x800)
		{
			utf8 += static_cast<char>(0xC0 | (ch >> 6));
			utf8 += static_cast<char>(0x80 | (ch & 0x3F));
		}
		else if (ch < 0x10000)
		{
			utf8 += static_cast<char>(0xE0 | (ch >> 12));
			utf8 += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
			utf8 += static_cast<char>(0x80 | (ch & 0x3F));
		}
		else
		{
			utf8 += static_cast<char>(0xF0 | (ch >> 18));
			utf8 += static_cast<char>(0x80 | ((ch >> 12) & 0x3F));
			utf8 += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
			utf8 += static_cast<char>(0x80 | (ch & 0x3F));
		}
	}

	std::u32string toUtf32(std::string_view utf8)
	{
		std::u32string result;
		result.reserve(utf8.size());
		for (std::size_t position = 0; position < utf8.size();)
		{
			result += decode(utf8, position);
		}
		return result;
	}

	std::string toUtf8(std::u32string_view text)
	{
		std::string result;
		result.reserve(text.size());
		for (const char32_t ch : text)
		{
			append(result, ch);
		}
		return result;
	}

	char32_t toLower(char32_t ch)
	{
		if (ch < 0x80)
		{
			return ch >= U'A' && ch <= U'Z' ? ch + 32 : ch;
		}
		if ((ch >= 0xC0 && ch <= 0xDE && ch != 0xD7) || (ch >= 0x391 && ch <= 0x3AB) || (ch >= 0x410 && ch <= 0x42F))
		{
			return ch + 32;
		}
		if (ch >= 0x400 && ch <= 0x40F)
		{
			return ch + 80;
		}
		if (ch == 0x178)
		{
			return 0xFF;
		}
		// upper and lower case letters alternate, starting with an odd code point in two ranges
		if ((ch >= 0x139 && ch <= 0x148) || (ch >= 0x179 && ch <= 0x17E))
		{
			return ch % 2 == 1 ? ch + 1 : ch;
		}
		if ((ch >= 0x100 && ch <= 0x137 && ch != 0x130 && ch != 0x131) || (ch >= 0x14A && ch <= 0x177) || (ch >= 0x218 && ch <= 0x21B) ||
			(ch >= 0x460 && ch <= 0x481) || (ch >= 0x48A && ch <= 0x4BF) || (ch >= 0x4D0 && ch <= 0x52F) || (ch >= 0x1EA0 && ch <= 0x1EFF))
		{
			return ch % 2 == 0 ? ch + 1 : ch;
		}
		return ch;
	}

	std::string toLower(std::string_view utf8)
	{
		std::string result;
		result.reserve(utf8.size());
		for (std::size_t position = 0; position < utf8.size();)
		{
			append(result, toLower(decode(utf8, position)));
		}
		return result;
	}

	bool isLetterOrNumber(char32_t ch)
	{
		switch (hb_unicode_general_category(hb_unicode_funcs_get_default(), ch))
		{
			case HB_UNICODE_GENERAL_CATEGORY_LOWERCASE_LETTER:
			case HB_UNICODE_GENERAL_CATEGORY_UPPERCASE_LETTER:
			case HB_UNICODE_GENERAL_CATEGORY_TITLECASE_LETTER:
			case HB_UNICODE_GENERAL_CATEGORY_MODIFIER_LETTER:
			case HB_UNICODE_GENERAL_CATEGORY_OTHER_LETTER:
			case HB_UNICODE_GENERAL_CATEGORY_DECIMAL_NUMBER:
			case HB_UNICODE_GENERAL_CATEGORY_LETTER_NUMBER:
			case HB_UNICODE_GENERAL_CATEGORY_OTHER_NUMBER:
				return true;
			default:
				return false;
		}
	}

	bool isSpace(char32_t ch)
	{
		return ch == U' ' || (ch >= 0x09 && ch <= 0x0D) || ch == 0x85 || ch == 0xA0 || ch == 0x1680 || (ch >= 0x2000 && ch <= 0x200A) || ch == 0x2028 || ch == 0x2029 || ch == 0x202F || ch == 0x205F || ch == 0x3000;
	}

	bool extendsCharacter(char32_t ch)
	{
		if (ch < 0x300)
		{
			return false;
		}
		if (ch == 0x200D || (ch >= 0xFE00 && ch <= 0xFE0F) || (ch >= 0x1F3FB && ch <= 0x1F3FF) || (ch >= 0xE0020 && ch <= 0xE007F))
		{
			return true;
		}
		switch (hb_unicode_general_category(hb_unicode_funcs_get_default(), ch))
		{
			case HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK:
			case HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK:
			case HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK:
				return true;
			default:
				return false;
		}
	}

	std::string trimmed(std::string_view utf8)
	{
		const std::u32string text = toUtf32(utf8);
		std::size_t from = 0;
		std::size_t to = text.size();
		while (from < to && isSpace(text[from]))
		{
			++from;
		}
		while (to > from && isSpace(text[to - 1]))
		{
			--to;
		}
		return toUtf8(std::u32string_view(text).substr(from, to - from));
	}

	bool containsIgnoreCase(std::string_view text, std::string_view needle)
	{
		return toLower(text).find(toLower(needle)) != std::string::npos;
	}

	bool startsWithIgnoreCase(std::string_view text, std::string_view prefix)
	{
		return toLower(text).starts_with(toLower(prefix));
	}

	int compareIgnoreCase(std::string_view a, std::string_view b)
	{
		return toLower(a).compare(toLower(b));
	}

	std::vector<std::string> split(std::string_view text, char separator)
	{
		std::vector<std::string> parts;
		std::size_t from = 0;
		while (true)
		{
			const std::size_t to = text.find(separator, from);
			parts.emplace_back(text.substr(from, to == std::string_view::npos ? to : to - from));
			if (to == std::string_view::npos)
			{
				return parts;
			}
			from = to + 1;
		}
	}

	std::string join(const std::vector<std::string> &parts, std::string_view separator)
	{
		std::string result;
		for (std::size_t i = 0; i < parts.size(); ++i)
		{
			if (i > 0)
			{
				result += separator;
			}
			result += parts[i];
		}
		return result;
	}

	std::string replaceAll(std::string text, std::string_view from, std::string_view to)
	{
		for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
		{
			text.replace(at, from.size(), to);
		}
		return text;
	}

	std::string arg(std::string_view message, std::string_view value)
	{
		return replaceAll(std::string(message), "%1", value);
	}
}
