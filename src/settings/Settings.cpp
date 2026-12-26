#include "settings/Settings.h"
#include "base/Log.h"
#include "platform/Paths.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cwchar>
#include <locale>
#include <sstream>

#ifdef _WIN32
#include "notes/NoteFile.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace sn
{
	namespace
	{
		constexpr auto kNotesDirectory = "notes/directory";
		constexpr auto kLastOpenedNote = "notes/lastOpened";
		constexpr auto kExpandedFolders = "notes/expandedFolders";
		constexpr auto kExternalNotes = "notes/external";
		constexpr auto kPinnedNotes = "notes/pinned";
		constexpr auto kSidebarWidth = "sidebarWidth";
		constexpr auto kUiScale = "ui/scale";
		constexpr double kMinUiScale = 0.8;
		constexpr double kMaxUiScale = 2.0;
		constexpr int kSaveDelay = 300;

#ifdef _WIN32
		// earlier versions kept the settings in the registry
		void importRegistry(IniFile &file)
		{
			for (const std::string group : {"notes", "ui"})
			{
				const std::wstring path = L"Software\\SimpleNote\\SimpleNote\\" + notes::pathFromUtf8(group).wstring();
				HKEY key = nullptr;
				if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS)
				{
					continue;
				}
				for (DWORD index = 0;; ++index)
				{
					wchar_t name[256] = {};
					DWORD nameSize = 256;
					DWORD type = 0;
					DWORD size = 0;
					if (RegEnumValueW(key, index, name, &nameSize, nullptr, &type, nullptr, &size) != ERROR_SUCCESS)
					{
						break;
					}
					std::vector<wchar_t> data(size / sizeof(wchar_t) + 2);
					if (RegQueryValueExW(key, name, nullptr, nullptr, reinterpret_cast<BYTE *>(data.data()), &size) != ERROR_SUCCESS)
					{
						continue;
					}
					const std::string entry = group + "/" + notes::pathToUtf8(std::filesystem::path(name));
					if (type == REG_DWORD)
					{
						file.setValue(entry, std::to_string(*reinterpret_cast<const std::int32_t *>(data.data())));
					}
					else if (type == REG_SZ)
					{
						file.setValue(entry, notes::pathToUtf8(std::filesystem::path(data.data())));
					}
					else if (type == REG_MULTI_SZ)
					{
						std::vector<std::string> values;
						for (const wchar_t *item = data.data(); *item; item += std::wcslen(item) + 1)
						{
							values.push_back(notes::pathToUtf8(std::filesystem::path(item)));
						}
						file.setList(entry, values);
					}
				}
				RegCloseKey(key);
			}
		}
#endif
	}

	Settings::Settings(): Settings(paths::configFile())
	{
#ifdef _WIN32
		if (!paths::exists(paths::configFile()))
		{
			importRegistry(m_file);
		}
#endif
	}

	Settings::Settings(const std::string &file): m_file(file), m_saveTimer(kSaveDelay, [this] { sync(); }) {}

	Settings::~Settings()
	{
		sync();
	}

	void Settings::store(std::string_view key, std::string_view value)
	{
		m_file.setValue(key, value);
		m_saveTimer.start();
	}

	void Settings::store(std::string_view key, const std::vector<std::string> &values)
	{
		m_file.setList(key, values);
		m_saveTimer.start();
	}

	std::string Settings::notesDirectory() const
	{
		return m_file.value(kNotesDirectory).value_or("");
	}

	void Settings::setNotesDirectory(const std::string &path)
	{
		if (path == notesDirectory())
		{
			return;
		}
		store(kNotesDirectory, path);
		m_file.remove(kLastOpenedNote);
		m_file.remove(kExpandedFolders);
		sync();
	}

	int Settings::sidebarWidth() const
	{
		return intValue(kSidebarWidth, 260);
	}

	void Settings::setSidebarWidth(int width)
	{
		setValue(kSidebarWidth, width);
	}

	double Settings::clampUiScale(double scale)
	{
		if (!(scale > 0.0))
		{
			return 1.0;
		}
		return std::clamp(scale, kMinUiScale, kMaxUiScale);
	}

	double Settings::uiScale() const
	{
		std::istringstream in(m_file.value(kUiScale).value_or("1"));
		in.imbue(std::locale::classic());
		double scale = 0.0;
		in >> scale;
		return clampUiScale(in.fail() ? 1.0 : scale);
	}

	void Settings::setUiScale(double scale)
	{
		const double value = clampUiScale(scale);
		if (std::abs(value - uiScale()) < 1e-6)
		{
			return;
		}
		std::ostringstream out;
		out.imbue(std::locale::classic());
		out << value;
		store(kUiScale, out.str());
		sync();
		uiScaleChanged.emit();
	}

	std::string Settings::lastOpenedNote() const
	{
		return m_file.value(kLastOpenedNote).value_or("");
	}

	void Settings::setLastOpenedNote(const std::string &path)
	{
		store(kLastOpenedNote, path);
	}

	std::vector<std::string> Settings::expandedFolders() const
	{
		return m_file.list(kExpandedFolders).value_or(std::vector<std::string>{});
	}

	void Settings::setExpandedFolders(const std::vector<std::string> &folders)
	{
		store(kExpandedFolders, folders);
	}

	std::vector<std::string> Settings::externalNotes() const
	{
		return m_file.list(kExternalNotes).value_or(std::vector<std::string>{});
	}

	void Settings::setExternalNotes(const std::vector<std::string> &paths)
	{
		store(kExternalNotes, paths);
	}

	std::vector<std::string> Settings::pinnedNotes() const
	{
		return m_file.list(kPinnedNotes).value_or(std::vector<std::string>{});
	}

	void Settings::setPinnedNotes(const std::vector<std::string> &paths)
	{
		store(kPinnedNotes, paths);
	}

	std::string Settings::value(std::string_view key, std::string_view fallback) const
	{
		return m_file.value("ui/" + std::string(key)).value_or(std::string(fallback));
	}

	int Settings::intValue(std::string_view key, int fallback) const
	{
		const std::string stored = value(key);
		int number = 0;
		const auto [end, error] = std::from_chars(stored.data(), stored.data() + stored.size(), number);
		return error == std::errc() && end != stored.data() ? number : fallback;
	}

	bool Settings::boolValue(std::string_view key, bool fallback) const
	{
		const std::string stored = value(key);
		return stored.empty() ? fallback : stored == "true" || stored == "1";
	}

	void Settings::setValue(std::string_view key, std::string_view value)
	{
		store("ui/" + std::string(key), value);
	}

	void Settings::setValue(std::string_view key, int value)
	{
		setValue(key, std::string_view(std::to_string(value)));
	}

	void Settings::setValue(std::string_view key, bool value)
	{
		setValue(key, std::string_view(value ? "true" : "false"));
	}

	void Settings::sync()
	{
		m_saveTimer.stop();
		std::string error;
		if (m_file.changed() && !m_file.save(&error))
		{
			log::warn("settings", "cannot save the settings: " + error);
		}
	}
}
