#pragma once
#include "editor/EditorController.h"
#include "filesystem/FileWatcher.h"
#include "notes/NoteManager.h"
#include "notes/NoteTreeModel.h"
#include "settings/Settings.h"
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <memory>
#include <optional>

namespace sn
{
	class AppController : public QObject
	{
			Q_OBJECT
			Q_PROPERTY(QString notesDirectory READ notesDirectory NOTIFY notesDirectoryChanged)
			Q_PROPERTY(QString notesDirectoryDisplay READ notesDirectoryDisplay NOTIFY notesDirectoryChanged)
			Q_PROPERTY(bool hasNotesDirectory READ hasNotesDirectory NOTIFY notesDirectoryChanged)
			Q_PROPERTY(QString defaultNotesDirectory READ defaultNotesDirectory CONSTANT)
			Q_PROPERTY(QString currentNotePath READ currentNotePath NOTIFY currentNoteChanged)
			Q_PROPERTY(QString currentNoteName READ currentNoteName NOTIFY currentNoteChanged)
			Q_PROPERTY(QString currentNoteFolder READ currentNoteFolder NOTIFY currentNoteChanged)
			Q_PROPERTY(bool hasCurrentNote READ hasCurrentNote NOTIFY currentNoteChanged)
			Q_PROPERTY(bool currentNoteExternal READ currentNoteExternal NOTIFY currentNoteChanged)
			Q_PROPERTY(bool currentNotePinned READ currentNotePinned NOTIFY currentNotePinnedChanged)
			Q_PROPERTY(SaveState saveState READ saveState NOTIFY saveStateChanged)
			Q_PROPERTY(ExternalState externalState READ externalState NOTIFY externalStateChanged)
			Q_PROPERTY(sn::NoteTreeModel *notes READ notes CONSTANT)
			Q_PROPERTY(sn::editor::EditorController *editor READ editor CONSTANT)
			Q_PROPERTY(sn::Settings *settings READ settings CONSTANT)
			Q_PROPERTY(QString version READ version CONSTANT)

		public:
			enum class SaveState
			{
				Saved,
				Unsaved,
				Saving,
				SaveFailed
			};
			Q_ENUM(SaveState)

			enum class ExternalState
			{
				NoExternalChange,
				ExternalConflict,
				ExternalDeleted
			};
			Q_ENUM(ExternalState)

			explicit AppController(Settings *settings, QObject *parent = nullptr);
			~AppController() override;
			QString notesDirectory() const { return m_root; }
			QString notesDirectoryDisplay() const;
			bool hasNotesDirectory() const { return !m_root.isEmpty(); }
			QString defaultNotesDirectory() const;
			QString currentNotePath() const { return m_currentPath; }
			QString currentNoteName() const;
			QString currentNoteFolder() const;
			bool hasCurrentNote() const { return !m_currentPath.isEmpty(); }
			bool currentNoteExternal() const { return isExternal(m_currentPath); }
			bool currentNotePinned() const { return isPinned(m_currentPath); }
			SaveState saveState() const { return m_saveState; }
			ExternalState externalState() const { return m_externalState; }
			NoteTreeModel *notes() { return &m_model; }
			editor::EditorController *editor() { return &m_editor; }
			Settings *settings() { return m_settings; }
			QString version() const;
			Q_INVOKABLE bool chooseNotesDirectory(const QString &pathOrUrl);
			Q_INVOKABLE void openNote(const QString &path);
			Q_INVOKABLE bool importNote(const QString &pathOrUrl);
			Q_INVOKABLE void removeExternal(const QString &path);
			Q_INVOKABLE bool isExternal(const QString &path) const;
			Q_INVOKABLE bool isPinned(const QString &path) const;
			Q_INVOKABLE void setPinned(const QString &path, bool pinned);
			Q_INVOKABLE void togglePinned(const QString &path);
			Q_INVOKABLE void movePinned(const QString &path, int index);
			Q_INVOKABLE void closeNote();
			Q_INVOKABLE QString createNote(const QString &folder = QString(), const QString &type = QStringLiteral("md"));
			Q_INVOKABLE QString createFolder(const QString &folder = QString());
			Q_INVOKABLE bool rename(const QString &path, const QString &newName);
			Q_INVOKABLE bool move(const QString &path, const QString &targetFolder);
			Q_INVOKABLE bool remove(const QString &path);
			Q_INVOKABLE bool isFolder(const QString &path) const;
			Q_INVOKABLE QString parentFolder(const QString &path) const;
			Q_INVOKABLE void showInFileManager(const QString &path);
			Q_INVOKABLE bool openLink(const QString &href);
			Q_INVOKABLE void refresh();
			Q_INVOKABLE void saveNow();
			Q_INVOKABLE void keepMine();
			Q_INVOKABLE void loadTheirs();
			Q_INVOKABLE void shutdown();
			Q_INVOKABLE void requestRestart() { m_restartRequested = true; }
			bool restartRequested() const { return m_restartRequested; }
			void setAutosaveDelay(int ms) { m_saveTimer.setInterval(ms); }

		signals:
			void notesDirectoryChanged();
			void aboutToLeaveNote();
			void currentNoteChanged();
			void saveStateChanged();
			void externalStateChanged();
			void currentNotePinnedChanged();
			void errorOccurred(const QString &message);
			void noteLoaded();

		private:
			void setRoot(const QString &root);
			void rescan();
			bool save();
			void loadFromDisk(bool keepCursor);
			void setSaveState(SaveState state);
			void setExternalState(ExternalState state);
			void onEditorModified();
			void onFileChanged(const QString &path);
			void pathMoved(const QString &from, const QString &to);
			QString saveConflictCopy();
			void report(const QString &message);
			bool canOpen(const QString &path) const;
			void setExternalNotes(const QStringList &paths);
			void setPinnedNotes(const QStringList &paths);
			void updateExternal();
			Settings *m_settings = nullptr;
			std::unique_ptr<notes::NoteManager> m_manager;
			NoteTreeModel m_model;
			editor::EditorController m_editor;
			FileWatcher m_watcher;
			QTimer m_saveTimer;
			QString m_root;
			QString m_currentPath;
			QStringList m_external;
			QStringList m_pinned;
			bool m_dirty = false;
			bool m_loading = false;
			bool m_restartRequested = false;
			std::uint64_t m_diskHash = 0;
			QString m_savedMarkdown;
			bool m_bom = false;
			bool m_crlf = false;
			SaveState m_saveState = SaveState::Saved;
			ExternalState m_externalState = ExternalState::NoExternalChange;
	};
}
