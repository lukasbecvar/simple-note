#include "settings/Settings.h"
#include <algorithm>

namespace sn
{
	namespace
	{
		constexpr auto kNotesDirectory = "notes/directory";
		constexpr auto kLastOpenedNote = "notes/lastOpened";
		constexpr auto kExpandedFolders = "notes/expandedFolders";
		constexpr auto kExternalNotes = "notes/external";
		constexpr auto kPinnedNotes = "notes/pinned";
		constexpr auto kSidebarWidth = "ui/sidebarWidth";
		constexpr auto kWindowGeometry = "ui/windowGeometry";
		constexpr auto kUiScale = "ui/scale";
		constexpr double kMinUiScale = 0.8;
		constexpr double kMaxUiScale = 2.0;
	}

	Settings::Settings(QObject *parent): QObject(parent) {}
	Settings::Settings(const QString &iniFile, QObject *parent): QObject(parent), m_settings(iniFile, QSettings::IniFormat) {}

	QString Settings::notesDirectory() const
	{
		return m_settings.value(kNotesDirectory).toString();
	}

	void Settings::setNotesDirectory(const QString &path)
	{
		if (path == notesDirectory())
		{
			return;
		}
		m_settings.setValue(kNotesDirectory, path);
		m_settings.remove(kLastOpenedNote);
		m_settings.remove(kExpandedFolders);
		m_settings.sync();
		emit notesDirectoryChanged();
	}

	int Settings::sidebarWidth() const
	{
		return m_settings.value(kSidebarWidth, 260).toInt();
	}

	void Settings::setSidebarWidth(int width)
	{
		if (width == sidebarWidth())
		{
			return;
		}
		m_settings.setValue(kSidebarWidth, width);
		emit sidebarWidthChanged();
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
		return clampUiScale(m_settings.value(kUiScale, 1.0).toDouble());
	}

	void Settings::setUiScale(double scale)
	{
		const double value = clampUiScale(scale);
		if (qFuzzyCompare(value, uiScale()))
		{
			return;
		}
		m_settings.setValue(kUiScale, value);
		m_settings.sync();
		emit uiScaleChanged();
	}

	QString Settings::lastOpenedNote() const
	{
		return m_settings.value(kLastOpenedNote).toString();
	}

	void Settings::setLastOpenedNote(const QString &path)
	{
		m_settings.setValue(kLastOpenedNote, path);
	}

	QByteArray Settings::windowGeometry() const
	{
		return m_settings.value(kWindowGeometry).toByteArray();
	}

	void Settings::setWindowGeometry(const QByteArray &geometry)
	{
		m_settings.setValue(kWindowGeometry, geometry);
	}

	QStringList Settings::expandedFolders() const
	{
		return m_settings.value(kExpandedFolders).toStringList();
	}

	void Settings::setExpandedFolders(const QStringList &folders)
	{
		m_settings.setValue(kExpandedFolders, folders);
	}

	QStringList Settings::externalNotes() const
	{
		return m_settings.value(kExternalNotes).toStringList();
	}

	void Settings::setExternalNotes(const QStringList &paths)
	{
		m_settings.setValue(kExternalNotes, paths);
	}

	QStringList Settings::pinnedNotes() const
	{
		return m_settings.value(kPinnedNotes).toStringList();
	}

	void Settings::setPinnedNotes(const QStringList &paths)
	{
		m_settings.setValue(kPinnedNotes, paths);
	}

	QVariant Settings::value(const QString &key, const QVariant &fallback) const
	{
		return m_settings.value(QStringLiteral("ui/") + key, fallback);
	}

	void Settings::setValue(const QString &key, const QVariant &value)
	{
		m_settings.setValue(QStringLiteral("ui/") + key, value);
	}

	void Settings::sync()
	{
		m_settings.sync();
	}
}
