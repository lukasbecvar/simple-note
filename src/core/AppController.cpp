#include "core/AppController.h"
#include "notes/NoteFile.h"
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextDocument>
#include <algorithm>

namespace sn
{
	namespace
	{
		std::filesystem::path toPath(const QString &path)
		{
			return notes::pathFromUtf8(path.toStdString());
		}

		QString fromPath(const std::filesystem::path &path)
		{
			return QDir::fromNativeSeparators(QString::fromStdString(notes::pathToUtf8(path)));
		}

		QString cleanPath(const QString &path)
		{
			if (path.isEmpty())
			{
				return {};
			}
			return QDir::cleanPath(QDir::fromNativeSeparators(QFileInfo(path).absoluteFilePath()));
		}

		// local path, file:// url or ~/path to a clean absolute path
		QString resolveLocalPath(const QString &pathOrUrl)
		{
			QString path = pathOrUrl.trimmed();
			if (path.startsWith(QLatin1String("file:")))
			{
				path = QUrl(path).toLocalFile();
			}
			if (path.startsWith(QLatin1String("~/")))
			{
				path = QDir::homePath() + path.mid(1);
			}
			return cleanPath(path);
		}

		bool isUnder(const QString &path, const QString &folder)
		{
			return path == folder || path.startsWith(folder + QLatin1Char('/'));
		}

		const char *kWelcomeNote = R"(# Welcome to Simple Note

Simple Note keeps your notes as plain **Markdown files** in the folder you chose. You can open them with any other editor, sync them, or back them up however you like.

## Writing

You write formatted text directly - no Markdown syntax needed. Use the toolbar or keyboard shortcuts:

- **Bold** with Ctrl+B, *italic* with Ctrl+I, <u>underline</u> with Ctrl+U
- Headings with Ctrl+1 … Ctrl+3, back to normal text with Ctrl+0
- Lists with Ctrl+Shift+8 (bullets), Ctrl+Shift+7 (numbers) and Ctrl+Shift+9 (checklist)

If you know Markdown, the usual shortcuts work too: start a line with `# ` for a heading, `- ` for a list or `[ ] ` for a checklist.

## Checklist

- [x] Choose a notes folder
- [ ] Create your first note
- [ ] Organise notes into folders

> Everything is saved automatically.
)";
	}

	AppController::AppController(Settings *settings, QObject *parent): QObject(parent), m_settings(settings)
	{
		m_saveTimer.setSingleShot(true);
		m_saveTimer.setInterval(600);
		connect(&m_saveTimer, &QTimer::timeout, this, [this] { save(); });
		connect(&m_editor, &editor::EditorController::contentModified, this, &AppController::onEditorModified);
		connect(&m_editor, &editor::EditorController::documentChanged, this,
			[this]
			{
				// qml editor attached its document, show the open note
				if (!m_currentPath.isEmpty())
				{
					loadFromDisk(false);
				}
			}
		);
		connect(&m_watcher, &FileWatcher::treeChanged, this, &AppController::rescan);
		connect(&m_watcher, &FileWatcher::fileChanged, this, &AppController::onFileChanged);
		connect(&m_model, &NoteTreeModel::expandedFoldersChanged, this, [this] { m_settings->setExpandedFolders(m_model.expandedFolders()); });

		for (const QString &path : m_settings->externalNotes())
		{
			if (const QString clean = cleanPath(path); !clean.isEmpty() && !m_external.contains(clean))
			{
				m_external << clean;
			}
		}
		for (const QString &path : m_settings->pinnedNotes())
		{
			if (const QString clean = cleanPath(path); !clean.isEmpty() && !m_pinned.contains(clean))
			{
				m_pinned << clean;
			}
		}
		m_model.setPinned(m_pinned);
		updateExternal();

		const QString saved = m_settings->notesDirectory();
		if (!saved.isEmpty() && QFileInfo(saved).isDir())
		{
			setRoot(cleanPath(saved));
			m_model.setExpandedFolders(m_settings->expandedFolders());
			const QString last = m_settings->lastOpenedNote();
			if (!last.isEmpty() && QFileInfo::exists(last) && canOpen(last))
			{
				openNote(last);
			}
			else if (const QString first = m_model.firstNote(); !first.isEmpty())
			{
				openNote(first);
			}
		}
	}

	AppController::~AppController()
	{
		shutdown();
	}

	QString AppController::version() const
	{
		return QStringLiteral(SIMPLENOTE_VERSION);
	}

	QString AppController::defaultNotesDirectory() const
	{
		QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
		if (documents.isEmpty())
		{
			documents = QDir::homePath();
		}
		return QDir(documents).filePath(QStringLiteral("SimpleNotes"));
	}

	QString AppController::notesDirectoryDisplay() const
	{
		const QString home = QDir::homePath();
		if (m_root.startsWith(home + QLatin1Char('/')))
		{
			return QStringLiteral("~") + m_root.mid(home.size());
		}
		return QDir::toNativeSeparators(m_root);
	}

	QString AppController::currentNoteName() const
	{
		return m_currentPath.isEmpty() ? QString() : QFileInfo(m_currentPath).completeBaseName();
	}

	QString AppController::currentNoteFolder() const
	{
		if (m_currentPath.isEmpty())
		{
			return {};
		}
		if (isExternal(m_currentPath))
		{
			const QString dir = QFileInfo(m_currentPath).path();
			const QString home = QDir::homePath();
			return isUnder(dir, home) ? QStringLiteral("~") + dir.mid(home.size()) : dir;
		}
		const QString folder = QDir(m_root).relativeFilePath(QFileInfo(m_currentPath).path());
		return folder == QLatin1String(".") ? QString() : folder;
	}

	void AppController::report(const QString &message)
	{
		qWarning("%s", qPrintable(message));
		emit errorOccurred(message);
	}

	bool AppController::chooseNotesDirectory(const QString &pathOrUrl)
	{
		const QString path = resolveLocalPath(pathOrUrl);
		if (path.isEmpty())
		{
			report(tr("Please choose a folder."));
			return false;
		}
		if (!QDir().mkpath(path))
		{
			report(tr("The folder %1 could not be created.").arg(QDir::toNativeSeparators(path)));
			return false;
		}
		if (!QFileInfo(path).isWritable())
		{
			report(tr("The folder %1 is not writable.").arg(QDir::toNativeSeparators(path)));
			return false;
		}

		shutdown();
		closeNote();
		m_settings->setNotesDirectory(path);
		setRoot(path);

		if (m_model.noteCount() == 0)
		{
			std::string error;
			if (m_manager->createNote(m_manager->root(), "Welcome", kWelcomeNote, ".md", &error))
			{
				rescan();
			}
			else
			{
				report(QString::fromStdString(error));
			}
		}
		if (const QString first = m_model.firstNote(); !first.isEmpty())
		{
			openNote(first);
		}
		return true;
	}

	void AppController::setRoot(const QString &root)
	{
		m_root = root;
		m_manager = std::make_unique<notes::NoteManager>(toPath(root));
		m_watcher.setRoot(root);
		rescan();
		emit notesDirectoryChanged();
	}

	void AppController::rescan()
	{
		updateExternal();
		if (!m_manager)
		{
			return;
		}
		m_model.setTree(m_root, m_manager->scan());
	}

	void AppController::refresh()
	{
		m_watcher.refreshFolders();
		rescan();
	}

	void AppController::openNote(const QString &rawPath)
	{
		const QString path = cleanPath(rawPath);
		if (path == m_currentPath || path.isEmpty())
		{
			return;
		}
		if (!canOpen(path))
		{
			report(tr("This note is outside of the notes folder."));
			return;
		}

		// leave the current note in a safe state
		if (!m_currentPath.isEmpty())
		{
			emit aboutToLeaveNote();
			if (m_externalState != ExternalState::NoExternalChange && m_dirty)
			{
				saveConflictCopy();
			}
			else
			{
				save();
			}
		}

		m_currentPath = path;
		m_watcher.setWatchedFile(path);
		m_settings->setLastOpenedNote(path);
		setExternalState(ExternalState::NoExternalChange);
		m_model.reveal(path);
		loadFromDisk(false);
		emit currentNoteChanged();
		emit currentNotePinnedChanged();
	}

	bool AppController::canOpen(const QString &path) const
	{
		return isExternal(path) || (m_manager && m_manager->contains(toPath(path)));
	}

	bool AppController::isExternal(const QString &path) const
	{
		return !path.isEmpty() && m_external.contains(path);
	}

	bool AppController::isPinned(const QString &path) const
	{
		return !path.isEmpty() && m_pinned.contains(path);
	}

	void AppController::setExternalNotes(const QStringList &paths)
	{
		m_external = paths;
		m_settings->setExternalNotes(paths);
		updateExternal();
	}

	void AppController::setPinnedNotes(const QStringList &paths)
	{
		const bool wasPinned = currentNotePinned();
		m_pinned = paths;
		m_settings->setPinnedNotes(paths);
		m_model.setPinned(paths);
		if (wasPinned != currentNotePinned())
		{
			emit currentNotePinnedChanged();
		}
	}

	void AppController::updateExternal()
	{
		// missing files stay remembered (e.g. an unmounted drive) but are not listed
		QStringList existing;
		QStringList folders;
		for (const QString &path : m_external)
		{
			if (QFileInfo(path).isFile())
			{
				existing << path;
			}
			if (const QString folder = QFileInfo(path).path(); !folders.contains(folder))
			{
				folders << folder;
			}
		}
		m_model.setExternal(existing);
		m_watcher.setExtraFolders(folders);
	}

	bool AppController::importNote(const QString &pathOrUrl)
	{
		const QString path = resolveLocalPath(pathOrUrl);
		if (path.isEmpty() || !QFileInfo(path).isFile())
		{
			report(tr("The file %1 does not exist.").arg(QDir::toNativeSeparators(path.isEmpty() ? pathOrUrl : path)));
			return false;
		}
		if (!notes::NoteManager::isNoteFile(toPath(path)))
		{
			report(tr("Only Markdown (.md) and text (.txt) files can be opened."));
			return false;
		}
		if (!(m_manager && m_manager->contains(toPath(path))) && !m_external.contains(path))
		{
			setExternalNotes(m_external + QStringList{path});
		}
		openNote(path);
		return m_currentPath == path;
	}

	void AppController::removeExternal(const QString &rawPath)
	{
		const QString path = cleanPath(rawPath);
		if (!m_external.contains(path))
		{
			return;
		}
		const bool current = path == m_currentPath;
		if (current)
		{
			closeNote();
		}
		QStringList external = m_external;
		external.removeAll(path);
		QStringList pinned = m_pinned;
		pinned.removeAll(path);
		setPinnedNotes(pinned);
		setExternalNotes(external);
		if (current)
		{
			if (const QString first = m_model.firstNote(); !first.isEmpty())
			{
				openNote(first);
			}
		}
	}

	void AppController::setPinned(const QString &rawPath, bool pinned)
	{
		const QString path = cleanPath(rawPath);
		if (path.isEmpty() || isPinned(path) == pinned)
		{
			return;
		}
		if (pinned && (!canOpen(path) || !notes::NoteManager::isNoteFile(toPath(path))))
		{
			return; // only notes can be pinned
		}
		QStringList list = m_pinned;
		if (pinned)
		{
			list << path;
		}
		else
		{
			list.removeAll(path);
		}
		setPinnedNotes(list);
	}

	void AppController::movePinned(const QString &rawPath, int index)
	{
		const QString path = cleanPath(rawPath);
		QStringList order = m_model.visiblePinned();
		const auto from = order.indexOf(path);
		if (from < 0 || index < 0 || index >= order.size() || from == index)
		{
			return;
		}
		order.move(from, index);
		// pins of notes that are not listed right now keep their place at the end
		for (const QString &pinned : m_pinned)
		{
			if (!order.contains(pinned))
			{
				order << pinned;
			}
		}
		setPinnedNotes(order);
	}

	void AppController::togglePinned(const QString &rawPath)
	{
		const QString path = cleanPath(rawPath);
		setPinned(path, !isPinned(path));
	}

	void AppController::closeNote()
	{
		if (m_currentPath.isEmpty())
		{
			return;
		}
		save();
		m_currentPath.clear();
		m_dirty = false;
		m_watcher.setWatchedFile(QString());
		setExternalState(ExternalState::NoExternalChange);
		setSaveState(SaveState::Saved);
		m_loading = true;
		m_editor.loadMarkdown(QString());
		m_loading = false;
		emit currentNoteChanged();
		emit currentNotePinnedChanged();
		emit noteLoaded();
	}

	void AppController::loadFromDisk(bool keepCursor)
	{
		QString text;
		std::string raw;
		std::string error;
		if (notes::readFile(toPath(m_currentPath), &raw, &error))
		{
			m_diskHash = notes::contentHash(raw);
			const notes::NoteText note = notes::decodeNote(raw);
			m_bom = note.hadBom;
			m_crlf = note.crlf;
			text = QString::fromStdString(note.text);
		}
		else
		{
			report(QString::fromStdString(error));
			m_diskHash = 0;
		}
		m_saveTimer.stop();
		m_loading = true;
		if (notes::NoteManager::isPlainTextFile(toPath(m_currentPath)))
		{
			m_editor.loadPlainText(text);
		}
		else
		{
			m_editor.loadMarkdown(text);
		}
		m_loading = false;
		m_savedMarkdown = m_editor.text();
		m_dirty = false;
		setSaveState(SaveState::Saved);
		if (!keepCursor)
		{
			emit noteLoaded();
		}
	}

	void AppController::onEditorModified()
	{
		if (m_loading || m_currentPath.isEmpty())
		{
			return;
		}
		m_dirty = true;
		setSaveState(SaveState::Unsaved);
		if (m_externalState == ExternalState::NoExternalChange)
		{
			m_saveTimer.start();
		}
	}

	bool AppController::save()
	{
		m_saveTimer.stop();
		if (!m_dirty || m_currentPath.isEmpty() || !m_manager)
		{
			return true;
		}
		if (m_externalState == ExternalState::ExternalConflict)
		{
			return false; // waiting for the user to decide
		}

		const QString markdownText = m_editor.text();
		if (markdownText == m_savedMarkdown && QFileInfo::exists(m_currentPath))
		{
			// no semantic change (e.g. formatting toggled back), keep the file as is
			m_dirty = false;
			setSaveState(SaveState::Saved);
			return true;
		}
		const std::string markdown = markdownText.toStdString();
		const std::string content = notes::encodeNote(markdown, m_bom, m_crlf);
		const std::uint64_t hash = notes::contentHash(content);

		std::string error;
		auto failed = [&]
		{
			setSaveState(SaveState::SaveFailed);
			report(tr("Could not save the note: %1").arg(QString::fromStdString(error)));
			return false;
		};
		// make sure nobody changed the file since we last read or wrote it
		if (m_externalState == ExternalState::NoExternalChange && QFileInfo::exists(m_currentPath))
		{
			std::string onDisk;
			if (!notes::readFile(toPath(m_currentPath), &onDisk, &error))
			{
				return failed();
			}
			if (notes::contentHash(onDisk) != m_diskHash)
			{
				setExternalState(ExternalState::ExternalConflict);
				return false;
			}
		}
		if (hash != m_diskHash || !QFileInfo::exists(m_currentPath))
		{
			setSaveState(SaveState::Saving);
			if (!notes::writeFileAtomic(toPath(m_currentPath), content, &error))
			{
				return failed();
			}
			m_diskHash = hash;
		}
		m_savedMarkdown = markdownText;
		m_dirty = false;
		if (m_editor.document())
		{
			m_editor.document()->setModified(false);
		}
		setExternalState(ExternalState::NoExternalChange);
		setSaveState(SaveState::Saved);
		return true;
	}

	void AppController::saveNow()
	{
		save();
	}

	void AppController::shutdown()
	{
		if (m_currentPath.isEmpty())
		{
			return;
		}
		emit aboutToLeaveNote();
		if (m_externalState == ExternalState::ExternalConflict && m_dirty)
		{
			saveConflictCopy();
		}
		else
		{
			save();
		}
		m_settings->sync();
	}

	QString AppController::saveConflictCopy()
	{
		const std::string content = notes::encodeNote(m_editor.text().toStdString(), m_bom, m_crlf);
		const auto folder = toPath(QFileInfo(m_currentPath).path());
		const std::string extension = QStringLiteral(".%1").arg(QFileInfo(m_currentPath).suffix().toLower()).toStdString();
		std::string error;
		const bool external = isExternal(m_currentPath);
		// external notes get the copy next to them, outside the notes folder
		notes::NoteManager local(folder);
		notes::NoteManager *manager = external ? &local : m_manager.get();
		const auto copy = manager ? manager->createNote(folder, currentNoteName().toStdString() + " (conflicted copy)", content, extension, &error) : std::nullopt;
		if (!copy)
		{
			report(tr("Could not save a copy of your changes: %1").arg(QString::fromStdString(error)));
			return {};
		}
		m_dirty = false;
		const QString created = fromPath(*copy);
		if (external)
		{
			setExternalNotes(m_external + QStringList{created});
		}
		rescan();
		return created;
	}

	void AppController::keepMine()
	{
		if (m_currentPath.isEmpty())
		{
			return;
		}
		// overwrite whatever is on disk with the editor content
		const QString markdown = m_editor.text();
		const std::string content = notes::encodeNote(markdown.toStdString(), m_bom, m_crlf);
		std::string error;
		if (!notes::writeFileAtomic(toPath(m_currentPath), content, &error))
		{
			setSaveState(SaveState::SaveFailed);
			report(tr("Could not save the note: %1").arg(QString::fromStdString(error)));
			return;
		}
		m_diskHash = notes::contentHash(content);
		m_savedMarkdown = markdown;
		m_dirty = false;
		m_watcher.setWatchedFile(m_currentPath);
		setExternalState(ExternalState::NoExternalChange);
		setSaveState(SaveState::Saved);
		rescan();
	}

	void AppController::loadTheirs()
	{
		if (m_currentPath.isEmpty())
		{
			return;
		}
		if (!QFileInfo::exists(m_currentPath))
		{
			m_dirty = false;
			closeNote();
			return;
		}
		setExternalState(ExternalState::NoExternalChange);
		loadFromDisk(true);
	}

	void AppController::onFileChanged(const QString &path)
	{
		if (path != m_currentPath)
		{
			return;
		}
		if (!QFileInfo::exists(path))
		{
			// deleted or renamed elsewhere, keep the text and let the user decide
			setExternalState(ExternalState::ExternalDeleted);
			return;
		}
		std::string content;
		if (!notes::readFile(toPath(path), &content, nullptr))
		{
			return; // unreadable for a moment, e.g. while another program writes it
		}
		const std::uint64_t hash = notes::contentHash(content);
		if (hash == m_diskHash)
		{
			if (m_externalState == ExternalState::ExternalDeleted)
			{
				setExternalState(ExternalState::NoExternalChange);
			}
			return; // our own write, or no real change
		}
		if (!m_dirty)
		{
			setExternalState(ExternalState::NoExternalChange);
			loadFromDisk(true); // silently follow external edits
		}
		else
		{
			setExternalState(ExternalState::ExternalConflict);
		}
	}

	void AppController::setSaveState(SaveState state)
	{
		if (m_saveState == state)
		{
			return;
		}
		m_saveState = state;
		emit saveStateChanged();
	}

	void AppController::setExternalState(ExternalState state)
	{
		if (m_externalState == state)
		{
			return;
		}
		m_externalState = state;
		emit externalStateChanged();
	}

	QString AppController::createNote(const QString &folder, const QString &type)
	{
		if (!m_manager)
		{
			return {};
		}
		const QString dir = folder.isEmpty() ? m_root : (isFolder(folder) ? folder : QFileInfo(folder).path());
		const std::string extension = type.compare(QLatin1String("txt"), Qt::CaseInsensitive) == 0 ? ".txt" : ".md";
		std::string error;
		const auto path = m_manager->createNote(toPath(dir), "Untitled", {}, extension, &error);
		if (!path)
		{
			report(QString::fromStdString(error));
			return {};
		}
		const QString created = fromPath(*path);
		m_watcher.refreshFolders();
		rescan();
		openNote(created);
		return created;
	}

	QString AppController::createFolder(const QString &folder)
	{
		if (!m_manager)
		{
			return {};
		}
		const QString dir = folder.isEmpty() ? m_root : (isFolder(folder) ? folder : QFileInfo(folder).path());
		std::string error;
		const auto path = m_manager->createFolder(toPath(dir), "New folder", &error);
		if (!path)
		{
			report(QString::fromStdString(error));
			return {};
		}
		m_model.setExpanded(dir, true);
		m_watcher.refreshFolders();
		rescan();
		return fromPath(*path);
	}

	void AppController::pathMoved(const QString &from, const QString &to)
	{
		if (m_currentPath == from || m_currentPath.startsWith(from + QLatin1Char('/')))
		{
			m_currentPath = to + m_currentPath.mid(from.size());
			m_watcher.setWatchedFile(m_currentPath);
			m_settings->setLastOpenedNote(m_currentPath);
			emit currentNoteChanged();
		}
		auto remap = [&](QStringList list)
		{
			for (QString &path : list)
			{
				if (isUnder(path, from))
				{
					path = to + path.mid(from.size());
				}
			}
			return list;
		};
		if (std::any_of(m_external.begin(), m_external.end(), [&](const QString &path) { return isUnder(path, from); }))
		{
			setExternalNotes(remap(m_external));
		}
		if (std::any_of(m_pinned.begin(), m_pinned.end(), [&](const QString &path) { return isUnder(path, from); }))
		{
			setPinnedNotes(remap(m_pinned));
		}
		QStringList expanded = m_model.expandedFolders();
		for (QString &folder : expanded)
		{
			if (folder == from || folder.startsWith(from + QLatin1Char('/')))
			{
				folder = to + folder.mid(from.size());
			}
		}
		m_model.setExpandedFolders(expanded);
	}

	bool AppController::rename(const QString &rawPath, const QString &newName)
	{
		const QString path = cleanPath(rawPath);
		const bool external = isExternal(path);
		if (!m_manager && !external)
		{
			return false;
		}
		const bool isCurrent = path == m_currentPath;
		if (isCurrent)
		{
			save();
		}
		std::string error;
		// external notes are renamed in their own folder
		notes::NoteManager local(toPath(QFileInfo(path).path()));
		notes::NoteManager &manager = external ? local : *m_manager;
		const auto result = manager.rename(toPath(path), newName.trimmed().toStdString(), &error);
		if (!result)
		{
			report(QString::fromStdString(error));
			return false;
		}
		const QString renamed = fromPath(*result);
		if (renamed != path)
		{
			pathMoved(path, renamed);
		}
		// a typed extension can turn a markdown note into plain text or back
		if (isCurrent && notes::NoteManager::isPlainTextFile(*result) != m_editor.plainText())
		{
			loadFromDisk(false);
		}
		m_watcher.refreshFolders();
		rescan();
		return true;
	}

	bool AppController::move(const QString &rawPath, const QString &targetFolder)
	{
		if (!m_manager)
		{
			return false;
		}
		const QString path = cleanPath(rawPath);
		if (isExternal(path))
		{
			report(tr("Notes outside of the notes folder cannot be moved."));
			return false;
		}
		if (isUnder(m_currentPath, path))
		{
			save();
		}
		const QString target = targetFolder.isEmpty() ? m_root : cleanPath(targetFolder);
		std::string error;
		const auto result = m_manager->move(toPath(path), toPath(target), &error);
		if (!result)
		{
			report(QString::fromStdString(error));
			return false;
		}
		const QString moved = fromPath(*result);
		if (moved != path)
		{
			pathMoved(path, moved);
			m_model.setExpanded(target, true);
		}
		m_watcher.refreshFolders();
		rescan();
		return true;
	}

	bool AppController::remove(const QString &rawPath)
	{
		const QString path = cleanPath(rawPath);
		if (isExternal(path))
		{
			removeExternal(path); // never deletes a file outside the notes folder
			return true;
		}
		if (!m_manager)
		{
			return false;
		}
		const auto fsPath = toPath(path);
		if (!m_manager->contains(fsPath) || path == m_root)
		{
			report(tr("This item cannot be deleted."));
			return false;
		}
		const bool folder = QFileInfo(path).isDir();
		if (folder && !m_manager->folderContainsOnlyNotes(fsPath))
		{
			report(tr("\"%1\" contains files that are not notes, so it was not deleted.").arg(QFileInfo(path).fileName()));
			return false;
		}
		if (!folder && !notes::NoteManager::isNoteFile(fsPath))
		{
			report(tr("Only notes and folders can be deleted."));
			return false;
		}

		const bool containsCurrent = m_currentPath == path || m_currentPath.startsWith(path + QLatin1Char('/'));
		if (containsCurrent)
		{
			m_dirty = false; // deleted by the user, do not write it back
			m_saveTimer.stop();
			closeNote();
		}

		if (!QFile::moveToTrash(path))
		{
			std::string error;
			if (!m_manager->remove(fsPath, &error))
			{
				report(QString::fromStdString(error));
				rescan();
				return false;
			}
		}
		QStringList pinned = m_pinned;
		pinned.erase(std::remove_if(pinned.begin(), pinned.end(), [&](const QString &pinnedPath) { return isUnder(pinnedPath, path); }), pinned.end());
		if (pinned != m_pinned)
		{
			setPinnedNotes(pinned);
		}
		m_watcher.refreshFolders();
		rescan();
		if (containsCurrent)
		{
			if (const QString first = m_model.firstNote(); !first.isEmpty())
			{
				openNote(first);
			}
		}
		return true;
	}

	bool AppController::isFolder(const QString &path) const
	{
		return QFileInfo(path).isDir();
	}

	QString AppController::parentFolder(const QString &path) const
	{
		return QFileInfo(path).path();
	}

	void AppController::showInFileManager(const QString &path)
	{
		const QString target = path.isEmpty() ? m_root : (isFolder(path) ? path : QFileInfo(path).path());
		QDesktopServices::openUrl(QUrl::fromLocalFile(target));
	}

	bool AppController::openLink(const QString &href)
	{
		if (href.isEmpty() || href.startsWith(QLatin1Char('#')))
		{
			return false;
		}
		const QUrl url(href);
		if (url.scheme().isEmpty() || url.isLocalFile())
		{
			QString local = url.isLocalFile() ? url.toLocalFile() : QUrl::fromPercentEncoding(href.toUtf8());
			local = local.section(QLatin1Char('#'), 0, 0);
			const QString base = m_currentPath.isEmpty() ? m_root : QFileInfo(m_currentPath).path();
			QString target = cleanPath(QDir(base).absoluteFilePath(local));
			if (QFileInfo(target).suffix().isEmpty())
			{
				if (QFileInfo::exists(target + QStringLiteral(".md")))
				{
					target += QStringLiteral(".md");
				}
				else if (QFileInfo::exists(target + QStringLiteral(".txt")))
				{
					target += QStringLiteral(".txt");
				}
			}
			if (notes::NoteManager::isNoteFile(toPath(target)) && canOpen(target))
			{
				if (QFileInfo::exists(target))
				{
					openNote(target);
					return true;
				}
				report(tr("The note \"%1\" does not exist.").arg(local));
				return false;
			}
			return QDesktopServices::openUrl(QUrl::fromLocalFile(target));
		}
		return QDesktopServices::openUrl(url);
	}
}
