#pragma once
#include "base/EventLoop.h"
#include "base/Signal.h"
#include "editor/EditorController.h"
#include "filesystem/FileWatcher.h"
#include "notes/NoteManager.h"
#include "notes/NoteTreeModel.h"
#include "settings/Settings.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sn
{
	class AppController
	{

		public:
			enum class SaveState
			{
				Saved,
				Unsaved,
				Saving,
				SaveFailed
			};

			enum class ExternalState
			{
				NoExternalChange,
				ExternalConflict,
				ExternalDeleted
			};

			explicit AppController(Settings *settings);
			~AppController();
			AppController(const AppController &) = delete;
			AppController &operator=(const AppController &) = delete;
			std::string notesDirectory() const { return m_root; }
			std::string notesDirectoryDisplay() const;
			bool hasNotesDirectory() const { return !m_root.empty(); }
			std::string defaultNotesDirectory() const;
			std::string currentNotePath() const { return m_currentPath; }
			std::string currentNoteName() const;
			std::string currentNoteFolder() const;
			bool hasCurrentNote() const { return !m_currentPath.empty(); }
			bool currentNoteExternal() const { return isExternal(m_currentPath); }
			bool currentNotePinned() const { return isPinned(m_currentPath); }
			SaveState saveState() const { return m_saveState; }
			ExternalState externalState() const { return m_externalState; }
			NoteTreeModel *notes() { return &m_model; }
			editor::EditorController *editor() { return &m_editor; }
			Settings *settings() { return m_settings; }
			std::string version() const;
			bool chooseNotesDirectory(const std::string &pathOrUrl);
			void openNote(const std::string &path);
			bool importNote(const std::string &pathOrUrl);
			void removeExternal(const std::string &path);
			bool isExternal(const std::string &path) const;
			bool isPinned(const std::string &path) const;
			void setPinned(const std::string &path, bool pinned);
			void togglePinned(const std::string &path);
			void movePinned(const std::string &path, int index);
			void closeNote();
			std::string createNote(const std::string &folder = {}, const std::string &type = "md");
			std::string createFolder(const std::string &folder = {});
			bool rename(const std::string &path, const std::string &newName);
			bool move(const std::string &path, const std::string &targetFolder);
			bool remove(const std::string &path);
			bool isFolder(const std::string &path) const;
			std::string parentFolder(const std::string &path) const;
			void showInFileManager(const std::string &path);
			bool openLink(const std::string &href);
			void refresh();
			void saveNow();
			void keepMine();
			void loadTheirs();
			void shutdown();
			void setAutosaveDelay(int ms) { m_saveTimer.setInterval(ms); }
			// opens links and folders in other programs
			void setUrlOpener(std::function<bool(const std::string &)> opener) { m_urlOpener = std::move(opener); }
			Signal<> notesDirectoryChanged;
			Signal<> aboutToLeaveNote;
			Signal<> currentNoteChanged;
			Signal<> saveStateChanged;
			Signal<> externalStateChanged;
			Signal<> currentNotePinnedChanged;
			Signal<std::string> errorOccurred;
			Signal<> noteLoaded;

		private:
			void setRoot(const std::string &root);
			void rescan();
			bool save();
			void loadFromDisk(bool keepCursor);
			void setSaveState(SaveState state);
			void setExternalState(ExternalState state);
			void onEditorModified();
			void onFileChanged(const std::string &path);
			void pathMoved(const std::string &from, const std::string &to);
			std::string saveConflictCopy();
			void report(const std::string &message);
			bool canOpen(const std::string &path) const;
			void setExternalNotes(const std::vector<std::string> &paths);
			void setPinnedNotes(const std::vector<std::string> &paths);
			void updateExternal();
			bool openUrl(const std::string &url);
			Settings *m_settings = nullptr;
			std::unique_ptr<notes::NoteManager> m_manager;
			NoteTreeModel m_model;
			editor::EditorController m_editor;
			FileWatcher m_watcher;
			Timer m_saveTimer;
			std::string m_root;
			std::string m_currentPath;
			std::vector<std::string> m_external;
			std::vector<std::string> m_pinned;
			std::function<bool(const std::string &)> m_urlOpener;
			std::vector<Connection> m_connections;
			bool m_dirty = false;
			bool m_loading = false;
			std::uint64_t m_diskHash = 0;
			std::string m_savedMarkdown;
			bool m_bom = false;
			bool m_crlf = false;
			SaveState m_saveState = SaveState::Saved;
			ExternalState m_externalState = ExternalState::NoExternalChange;
	};
}
