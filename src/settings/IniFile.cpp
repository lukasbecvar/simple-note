#include "settings/IniFile.h"
#include "base/Text.h"
#include "notes/NoteFile.h"
#include <cctype>
#include <filesystem>
#include <system_error>
#include <utility>

namespace sn
{
	namespace
	{
		constexpr std::string_view kNoValue = "@Invalid()";

		std::pair<std::string, std::string> splitKey(std::string_view key)
		{
			const std::size_t slash = key.find('/');
			if (slash == std::string_view::npos)
			{
				return {"General", std::string(key)};
			}
			return {std::string(key.substr(0, slash)), std::string(key.substr(slash + 1))};
		}

		int hexDigit(char ch)
		{
			if (ch >= '0' && ch <= '9')
			{
				return ch - '0';
			}
			const int lower = std::tolower(static_cast<unsigned char>(ch));
			return lower >= 'a' && lower <= 'f' ? lower - 'a' + 10 : -1;
		}

		// \x escapes are utf-16 units
		void appendUnit(std::string &out, char32_t unit, char32_t &high)
		{
			if (unit >= 0xD800 && unit <= 0xDBFF)
			{
				high = unit;
				return;
			}
			if (unit >= 0xDC00 && unit <= 0xDFFF)
			{
				text::append(out, high ? 0x10000 + ((high - 0xD800) << 10) + (unit - 0xDC00) : text::kReplacement);
				high = 0;
				return;
			}
			text::append(out, unit);
		}

		std::string decodeVariant(std::string value)
		{
			if (value.starts_with("@@"))
			{
				value.erase(0, 1);
			}
			return value;
		}

		std::vector<std::string> parse(std::string_view raw)
		{
			std::vector<std::string> values;
			std::string current;
			bool quoted = false;
			bool wasQuoted = false;
			char32_t high = 0;
			const auto finish = [&]
			{
				while (!wasQuoted && !current.empty() && (current.back() == ' ' || current.back() == '\t'))
				{
					current.pop_back();
				}
				values.push_back(decodeVariant(std::move(current)));
				current.clear();
				wasQuoted = false;
			};
			for (std::size_t i = 0; i < raw.size(); ++i)
			{
				const char ch = raw[i];
				if (ch == '\\' && i + 1 < raw.size())
				{
					const char escaped = raw[++i];
					constexpr std::string_view kCodes = "abfnrtv\"?'\\";
					constexpr std::string_view kValues = "\a\b\f\n\r\t\v\"?'\\";
					if (escaped == 'x')
					{
						char32_t unit = 0;
						while (i + 1 < raw.size() && hexDigit(raw[i + 1]) >= 0)
						{
							unit = unit * 16 + static_cast<char32_t>(hexDigit(raw[++i]));
						}
						appendUnit(current, unit, high);
					}
					else if (escaped >= '0' && escaped <= '7')
					{
						char32_t unit = static_cast<char32_t>(escaped - '0');
						while (i + 1 < raw.size() && raw[i + 1] >= '0' && raw[i + 1] <= '7')
						{
							unit = unit * 8 + static_cast<char32_t>(raw[++i] - '0');
						}
						appendUnit(current, unit, high);
					}
					else if (const std::size_t code = kCodes.find(escaped); code != std::string_view::npos)
					{
						current += kValues[code];
					}
				}
				else if (ch == '"')
				{
					quoted = !quoted;
					wasQuoted = true;
				}
				else if (ch == ',' && !quoted)
				{
					finish();
				}
				else if (!(current.empty() && !quoted && !wasQuoted && (ch == ' ' || ch == '\t')))
				{
					current += ch;
				}
			}
			finish();
			return values;
		}

		std::string encode(std::string_view value)
		{
			std::string out;
			bool quotes = value.empty() || value.front() == ' ' || value.back() == ' ';
			if (value.starts_with('@'))
			{
				out += '@';
			}
			for (const char ch : value)
			{
				switch (ch)
				{
					case '\n':
						out += "\\n";
						break;
					case '\r':
						out += "\\r";
						break;
					case '\t':
						out += "\\t";
						break;
					case '"':
					case '\\':
						out += '\\';
						out += ch;
						break;
					case ';':
					case ',':
					case '=':
						quotes = true;
						out += ch;
						break;
					default:
						out += ch;
						break;
				}
			}
			return quotes ? '"' + out + '"' : out;
		}
	}

	IniFile::IniFile(std::string path): m_path(std::move(path))
	{
		std::string content;
		std::error_code code;
		const std::filesystem::path file = notes::pathFromUtf8(m_path);
		if (!std::filesystem::exists(file, code) || !notes::readFile(file, &content, nullptr))
		{
			return;
		}
		std::string section = "General";
		for (std::string &line : text::split(content, '\n'))
		{
			if (!line.empty() && line.back() == '\r')
			{
				line.pop_back();
			}
			if (line.empty() || line[0] == ';' || line[0] == '#')
			{
				continue;
			}
			if (line.front() == '[' && line.back() == ']')
			{
				section = line.substr(1, line.size() - 2);
				continue;
			}
			if (const std::size_t equals = line.find('='); equals != std::string::npos)
			{
				m_sections[section][line.substr(0, equals)] = line.substr(equals + 1);
			}
		}
	}

	std::optional<std::vector<std::string>> IniFile::list(std::string_view key) const
	{
		const auto [section, name] = splitKey(key);
		const auto entries = m_sections.find(section);
		if (entries == m_sections.end())
		{
			return std::nullopt;
		}
		const auto entry = entries->second.find(name);
		if (entry == entries->second.end())
		{
			return std::nullopt;
		}
		if (entry->second == kNoValue || entry->second.empty())
		{
			return std::vector<std::string>{};
		}
		return parse(entry->second);
	}

	std::optional<std::string> IniFile::value(std::string_view key) const
	{
		const std::optional<std::vector<std::string>> values = list(key);
		if (!values)
		{
			return std::nullopt;
		}
		// an unquoted comma makes a list out of a plain string
		return text::join(*values, ",");
	}

	void IniFile::setRaw(std::string_view key, std::string raw)
	{
		const auto [section, name] = splitKey(key);
		std::string &stored = m_sections[section][name];
		if (stored != raw)
		{
			stored = std::move(raw);
			m_changed = true;
		}
	}

	void IniFile::setValue(std::string_view key, std::string_view value)
	{
		setRaw(key, value.empty() ? std::string() : encode(value));
	}

	void IniFile::setList(std::string_view key, const std::vector<std::string> &values)
	{
		std::vector<std::string> encoded;
		for (const std::string &value : values)
		{
			encoded.push_back(encode(value));
		}
		setRaw(key, encoded.empty() ? std::string(kNoValue) : text::join(encoded, ", "));
	}

	void IniFile::remove(std::string_view key)
	{
		const auto [section, name] = splitKey(key);
		if (const auto entries = m_sections.find(section); entries != m_sections.end() && entries->second.erase(name) > 0)
		{
			m_changed = true;
		}
	}

	bool IniFile::save(std::string *error)
	{
		std::string content;
		for (const auto &[section, entries] : m_sections)
		{
			if (entries.empty())
			{
				continue;
			}
			content += (content.empty() ? "[" : "\n[") + section + "]\n";
			for (const auto &[name, raw] : entries)
			{
				content.append(name).append("=").append(raw).append("\n");
			}
		}
		const std::filesystem::path file = notes::pathFromUtf8(m_path);
		std::error_code code;
		std::filesystem::create_directories(file.parent_path(), code);
		if (!notes::writeFileAtomic(file, content, error))
		{
			return false;
		}
		m_changed = false;
		return true;
	}
}
