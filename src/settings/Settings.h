#pragma once
#include <QByteArray>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace sn
{
	class Settings : public QObject
	{
			Q_OBJECT
			Q_PROPERTY(QString notesDirectory READ notesDirectory WRITE setNotesDirectory NOTIFY notesDirectoryChanged)
			Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth NOTIFY sidebarWidthChanged)
			Q_PROPERTY(double uiScale READ uiScale WRITE setUiScale NOTIFY uiScaleChanged)

		public:
			explicit Settings(QObject *parent = nullptr);
			Settings(const QString &iniFile, QObject *parent);
			QString notesDirectory() const;
			void setNotesDirectory(const QString &path);
			int sidebarWidth() const;
			void setSidebarWidth(int width);
			double uiScale() const;
			void setUiScale(double scale);
			static double clampUiScale(double scale);
			QString lastOpenedNote() const;
			void setLastOpenedNote(const QString &path);
			QByteArray windowGeometry() const;
			void setWindowGeometry(const QByteArray &geometry);
			QStringList expandedFolders() const;
			void setExpandedFolders(const QStringList &folders);
			QStringList externalNotes() const;
			void setExternalNotes(const QStringList &paths);
			QStringList pinnedNotes() const;
			void setPinnedNotes(const QStringList &paths);
			void sync();
			Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback = QVariant()) const;
			Q_INVOKABLE void setValue(const QString &key, const QVariant &value);

		signals:
			void notesDirectoryChanged();
			void sidebarWidthChanged();
			void uiScaleChanged();

		private:
			QSettings m_settings;
	};
}
