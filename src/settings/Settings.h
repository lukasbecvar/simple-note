#pragma once
#include "base/EventLoop.h"
#include "base/Signal.h"
#include "settings/IniFile.h"
#include <string>
#include <string_view>
#include <vector>

namespace sn
{
	class Settings
	{
		public:
			Settings();
			explicit Settings(const std::string &file);
			~Settings();
			Settings(const Settings &) = delete;
			Settings &operator=(const Settings &) = delete;
			std::string notesDirectory() const;
			void setNotesDirectory(const std::string &path);
			int sidebarWidth() const;
			void setSidebarWidth(int width);
			double uiScale() const;
			void setUiScale(double scale);
			static double clampUiScale(double scale);
			std::string lastOpenedNote() const;
			void setLastOpenedNote(const std::string &path);
			std::vector<std::string> expandedFolders() const;
			void setExpandedFolders(const std::vector<std::string> &folders);
			std::vector<std::string> externalNotes() const;
			void setExternalNotes(const std::vector<std::string> &paths);
			std::vector<std::string> pinnedNotes() const;
			void setPinnedNotes(const std::vector<std::string> &paths);
			// free form interface state
			std::string value(std::string_view key, std::string_view fallback = {}) const;
			int intValue(std::string_view key, int fallback) const;
			bool boolValue(std::string_view key, bool fallback) const;
			void setValue(std::string_view key, std::string_view value);
			void setValue(std::string_view key, int value);
			void setValue(std::string_view key, bool value);
			void setValue(std::string_view key, const char *value) { setValue(key, std::string_view(value)); }
			void sync();
			Signal<> uiScaleChanged;

		private:
			void store(std::string_view key, std::string_view value);
			void store(std::string_view key, const std::vector<std::string> &values);
			IniFile m_file;
			Timer m_saveTimer;
	};
}
