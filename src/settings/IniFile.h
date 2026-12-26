#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sn
{
	/**
	  ini file compatible with the files written by qsettings
	  keys are written as section/name, unknown entries are kept as they are
	 */
	class IniFile
	{
		public:
			explicit IniFile(std::string path);
			std::optional<std::vector<std::string>> list(std::string_view key) const;
			std::optional<std::string> value(std::string_view key) const;
			void setValue(std::string_view key, std::string_view value);
			void setList(std::string_view key, const std::vector<std::string> &values);
			void remove(std::string_view key);
			bool changed() const { return m_changed; }
			[[nodiscard]] bool save(std::string *error);

		private:
			void setRaw(std::string_view key, std::string raw);
			std::string m_path;
			std::map<std::string, std::map<std::string, std::string>> m_sections;
			bool m_changed = false;
	};
}
