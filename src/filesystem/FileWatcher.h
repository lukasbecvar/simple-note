#pragma once
#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace sn
{
	class FileWatcher : public QObject
	{
		Q_OBJECT

		public:
			explicit FileWatcher(QObject *parent = nullptr);
			void setRoot(const QString &root);
			void setExtraFolders(const QStringList &folders);
			void setWatchedFile(const QString &file);
			QString watchedFile() const { return m_file; }
			void refreshFolders();

		signals:
			void treeChanged();
			void fileChanged(const QString &path);

		private:
			void onDirectoryChanged(const QString &path);
			void onFileChanged(const QString &path);
			void rewatchFile();
			QFileSystemWatcher m_watcher;
			QString m_root;
			QStringList m_extraFolders;
			QString m_file;
			QTimer m_treeTimer;
			QTimer m_fileTimer;
	};
}
