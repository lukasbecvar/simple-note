#include "filesystem/FileWatcher.h"
#include <QDirIterator>
#include <QFileInfo>

namespace sn
{
	FileWatcher::FileWatcher(QObject *parent): QObject(parent)
	{
		m_treeTimer.setSingleShot(true);
		m_treeTimer.setInterval(250);
		m_fileTimer.setSingleShot(true);
		m_fileTimer.setInterval(150);

		connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &FileWatcher::onDirectoryChanged);
		connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &FileWatcher::onFileChanged);
		connect(&m_treeTimer, &QTimer::timeout, this,
			[this]
			{
				refreshFolders();
				emit treeChanged();
			}
		);
		connect(&m_fileTimer, &QTimer::timeout, this,
			[this]
			{
				rewatchFile();
				if (!m_file.isEmpty())
				{
					emit fileChanged(m_file);
				}
			}
		);
	}

	void FileWatcher::setRoot(const QString &root)
	{
		if (!m_watcher.directories().isEmpty())
		{
			m_watcher.removePaths(m_watcher.directories());
		}
		m_root = root;
		refreshFolders();
	}

	void FileWatcher::setExtraFolders(const QStringList &folders)
	{
		m_extraFolders = folders;
		refreshFolders();
	}

	void FileWatcher::refreshFolders()
	{
		QStringList wanted;
		if (!m_root.isEmpty())
		{
			wanted << m_root;
			QDirIterator it(m_root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
			while (it.hasNext())
			{
				const QString dir = it.next();
				if (!it.fileName().startsWith(QLatin1Char('.')) && !dir.contains(QLatin1String("/.")))
				{
					wanted << dir;
				}
			}
		}
		for (const QString &dir : m_extraFolders)
		{
			if (!wanted.contains(dir) && QFileInfo(dir).isDir())
			{
				wanted << dir;
			}
		}
		const QStringList current = m_watcher.directories();
		QStringList stale;
		for (const QString &dir : current)
		{
			if (!wanted.contains(dir))
			{
				stale << dir;
			}
		}
		if (!stale.isEmpty())
		{
			m_watcher.removePaths(stale);
		}
		QStringList added;
		for (const QString &dir : wanted)
		{
			if (!current.contains(dir))
			{
				added << dir;
			}
		}
		if (!added.isEmpty())
		{
			m_watcher.addPaths(added);
		}
	}

	void FileWatcher::setWatchedFile(const QString &file)
	{
		if (!m_file.isEmpty())
		{
			m_watcher.removePath(m_file);
		}
		m_file = file;
		rewatchFile();
	}

	void FileWatcher::rewatchFile()
	{
		if (!m_file.isEmpty() && !m_watcher.files().contains(m_file) && QFileInfo::exists(m_file))
		{
			m_watcher.addPath(m_file);
		}
	}

	void FileWatcher::onDirectoryChanged(const QString &)
	{
		m_treeTimer.start();
		if (!m_file.isEmpty())
		{
			m_fileTimer.start();
		}
	}

	void FileWatcher::onFileChanged(const QString &path)
	{
		if (path == m_file)
		{
			m_fileTimer.start();
		}
	}
}
