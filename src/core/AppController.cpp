#include "core/AppController.h"
#include "base/Log.h"
#include "base/Text.h"
#include "notes/NoteFile.h"
#include "platform/Paths.h"
#include "platform/Trash.h"
#include <algorithm>
#include <filesystem>
#include <iterator>
#include <system_error>

namespace sn
{
	namespace
	{
		std::filesystem::path toPath(const std::string &path)
		{
			return notes::pathFromUtf8(path);
		}

		std::string fromPath(const std::filesystem::path &path)
		{
			return paths::clean(notes::pathToUtf8(path));
		}

		bool contains(const std::vector<std::string> &list, const std::string &value)
		{
			return std::find(list.begin(), list.end(), value) != list.end();
		}

		std::vector<std::string> with(std::vector<std::string> list, const std::string &value)
		{
			list.push_back(value);
			return list;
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

	AppController::AppController(Settings *settings): m_settings(settings), m_saveTimer(600, [this] { save(); })
	{
		m_connections = {
			m_editor.contentModified.connect([this] { onEditorModified(); }),
			m_watcher.treeChanged.connect([this] { rescan(); }),
			m_watcher.fileChanged.connect([this](const std::string &path) { onFileChanged(path); }),
			m_model.expandedFoldersChanged.connect([this] { m_settings->setExpandedFolders(m_model.expandedFolders()); }),
		};

		for (const std::string &path : m_settings->externalNotes())
		{
			if (const std::string clean = paths::clean(path); !clean.empty() && !contains(m_external, clean))
			{
				m_external.push_back(clean);
			}
		}
		for (const std::string &path : m_settings->pinnedNotes())
		{
			if (const std::string clean = paths::clean(path); !clean.empty() && !contains(m_pinned, clean))
			{
				m_pinned.push_back(clean);
			}
		}
		m_model.setPinned(m_pinned);
		updateExternal();

		const std::string saved = m_settings->notesDirectory();
		if (!saved.empty() && paths::isFolder(saved))
		{
			setRoot(paths::clean(saved));
			m_model.setExpandedFolders(m_settings->expandedFolders());
			const std::string last = m_settings->lastOpenedNote();
			if (!last.empty() && paths::exists(last) && canOpen(last))
			{
				openNote(last);
			}
			else if (const std::string first = m_model.firstNote(); !first.empty())
			{
				openNote(first);
			}
		}
	}

	AppController::~AppController()
	{
		shutdown();
	}

	std::string AppController::version() const
	{
		return SIMPLENOTE_VERSION;
	}

	std::string AppController::defaultNotesDirectory() const
	{
		return paths::join(paths::documents(), "SimpleNotes");
	}

	std::string AppController::notesDirectoryDisplay() const
	{
		return paths::display(m_root);
	}

	std::string AppController::currentNoteName() const
	{
		return m_currentPath.empty() ? std::string() : paths::baseName(m_currentPath);
	}

	std::string AppController::currentNoteFolder() const
	{
		if (m_currentPath.empty())
		{
			return {};
		}
		if (isExternal(m_currentPath))
		{
			return paths::display(paths::parent(m_currentPath));
		}
		const std::string folder = paths::relative(paths::parent(m_currentPath), m_root);
		return folder == "." ? std::string() : folder;
	}

	void AppController::report(const std::string &message)
	{
		log::warn("app", message);
		errorOccurred.emit(message);
	}

	bool AppController::chooseNotesDirectory(const std::string &pathOrUrl)
	{
		const std::string path = paths::resolve(pathOrUrl);
		if (path.empty())
		{
			report("Please choose a folder.");
			return false;
		}
		std::error_code code;
		std::filesystem::create_directories(toPath(path), code);
		if (!paths::isFolder(path))
		{
			report(text::arg("The folder %1 could not be created.", path));
			return false;
		}
		if (!paths::isWritable(path))
		{
			report(text::arg("The folder %1 is not writable.", path));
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
				report(error);
			}
		}
		if (const std::string first = m_model.firstNote(); !first.empty())
		{
			openNote(first);
		}
		return true;
	}

	void AppController::setRoot(const std::string &root)
	{
		m_root = root;
		m_manager = std::make_unique<notes::NoteManager>(toPath(root));
		m_watcher.setRoot(root);
		rescan();
		notesDirectoryChanged.emit();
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

	void AppController::openNote(const std::string &rawPath)
	{
		const std::string path = paths::clean(rawPath);
		if (path == m_currentPath || path.empty())
		{
			return;
		}
		if (!canOpen(path))
		{
			report("This note is outside of the notes folder.");
			return;
		}

		// leave the current note in a safe state
		if (!m_currentPath.empty())
		{
			aboutToLeaveNote.emit();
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
		currentNoteChanged.emit();
		currentNotePinnedChanged.emit();
	}

	bool AppController::canOpen(const std::string &path) const
	{
		return isExternal(path) || (m_manager && m_manager->contains(toPath(path)));
	}

	bool AppController::isExternal(const std::string &path) const
	{
		return !path.empty() && contains(m_external, path);
	}

	bool AppController::isPinned(const std::string &path) const
	{
		return !path.empty() && contains(m_pinned, path);
	}

	void AppController::setExternalNotes(const std::vector<std::string> &paths)
	{
		m_external = paths;
		m_settings->setExternalNotes(paths);
		updateExternal();
	}

	void AppController::setPinnedNotes(const std::vector<std::string> &paths)
	{
		const bool wasPinned = currentNotePinned();
		m_pinned = paths;
		m_settings->setPinnedNotes(paths);
		m_model.setPinned(paths);
		if (wasPinned != currentNotePinned())
		{
			currentNotePinnedChanged.emit();
		}
	}

	void AppController::updateExternal()
	{
		// missing files stay remembered (e.g. an unmounted drive) but are not listed
		std::vector<std::string> existing;
		std::vector<std::string> folders;
		for (const std::string &path : m_external)
		{
			if (paths::isFile(path))
			{
				existing.push_back(path);
			}
			if (const std::string folder = paths::parent(path); !contains(folders, folder))
			{
				folders.push_back(folder);
			}
		}
		m_model.setExternal(existing);
		m_watcher.setExtraFolders(folders);
	}

	bool AppController::importNote(const std::string &pathOrUrl)
	{
		const std::string path = paths::resolve(pathOrUrl);
		if (path.empty() || !paths::isFile(path))
		{
			report(text::arg("The file %1 does not exist.", path.empty() ? pathOrUrl : path));
			return false;
		}
		if (!notes::NoteManager::isNoteFile(toPath(path)))
		{
			report("Only Markdown (.md) and text (.txt) files can be opened.");
			return false;
		}
		if (!(m_manager && m_manager->contains(toPath(path))) && !contains(m_external, path))
		{
			setExternalNotes(with(m_external, path));
		}
		openNote(path);
		return m_currentPath == path;
	}

	void AppController::removeExternal(const std::string &rawPath)
	{
		const std::string path = paths::clean(rawPath);
		if (!contains(m_external, path))
		{
			return;
		}
		const bool current = path == m_currentPath;
		if (current)
		{
			closeNote();
		}
		std::vector<std::string> external = m_external;
		std::erase(external, path);
		std::vector<std::string> pinned = m_pinned;
		std::erase(pinned, path);
		setPinnedNotes(pinned);
		setExternalNotes(external);
		if (current)
		{
			if (const std::string first = m_model.firstNote(); !first.empty())
			{
				openNote(first);
			}
		}
	}

	void AppController::setPinned(const std::string &rawPath, bool pinned)
	{
		const std::string path = paths::clean(rawPath);
		if (path.empty() || isPinned(path) == pinned)
		{
			return;
		}
		if (pinned && (!canOpen(path) || !notes::NoteManager::isNoteFile(toPath(path))))
		{
			return; // only notes can be pinned
		}
		std::vector<std::string> list = m_pinned;
		if (pinned)
		{
			list.push_back(path);
		}
		else
		{
			std::erase(list, path);
		}
		setPinnedNotes(list);
	}

	void AppController::movePinned(const std::string &rawPath, int index)
	{
		const std::string path = paths::clean(rawPath);
		std::vector<std::string> order = m_model.visiblePinned();
		const auto from = std::find(order.begin(), order.end(), path);
		if (from == order.end() || index < 0 || index >= static_cast<int>(order.size()) || std::distance(order.begin(), from) == index)
		{
			return;
		}
		order.erase(from);
		order.insert(order.begin() + index, path);
		// pins of notes that are not listed right now keep their place at the end
		for (const std::string &pinned : m_pinned)
		{
			if (!contains(order, pinned))
			{
				order.push_back(pinned);
			}
		}
		setPinnedNotes(order);
	}

	void AppController::togglePinned(const std::string &rawPath)
	{
		const std::string path = paths::clean(rawPath);
		setPinned(path, !isPinned(path));
	}

	void AppController::closeNote()
	{
		if (m_currentPath.empty())
		{
			return;
		}
		save();
		m_currentPath.clear();
		m_dirty = false;
		m_watcher.setWatchedFile({});
		setExternalState(ExternalState::NoExternalChange);
		setSaveState(SaveState::Saved);
		m_loading = true;
		m_editor.loadMarkdown({});
		m_loading = false;
		currentNoteChanged.emit();
		currentNotePinnedChanged.emit();
		noteLoaded.emit();
	}

	void AppController::loadFromDisk(bool keepCursor)
	{
		std::string text;
		std::string raw;
		std::string error;
		if (notes::readFile(toPath(m_currentPath), &raw, &error))
		{
			m_diskHash = notes::contentHash(raw);
			const notes::NoteText note = notes::decodeNote(raw);
			m_bom = note.hadBom;
			m_crlf = note.crlf;
			text = note.text;
		}
		else
		{
			report(error);
			m_diskHash = 0;
		}
		m_saveTimer.stop();
		m_loading = true;
		const editor::Selection selection = m_editor.selection();
		if (notes::NoteManager::isPlainTextFile(toPath(m_currentPath)))
		{
			m_editor.loadPlainText(text);
		}
		else
		{
			m_editor.loadMarkdown(text);
		}
		if (keepCursor)
		{
			m_editor.select(selection.anchor, selection.cursor);
		}
		m_loading = false;
		m_savedMarkdown = m_editor.text();
		m_dirty = false;
		setSaveState(SaveState::Saved);
		if (!keepCursor)
		{
			noteLoaded.emit();
		}
	}

	void AppController::onEditorModified()
	{
		if (m_loading || m_currentPath.empty())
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
		if (!m_dirty || m_currentPath.empty() || !m_manager)
		{
			return true;
		}
		if (m_externalState == ExternalState::ExternalConflict)
		{
			return false; // waiting for the user to decide
		}

		const std::string markdownText = m_editor.text();
		if (markdownText == m_savedMarkdown && paths::exists(m_currentPath))
		{
			// no semantic change (e.g. formatting toggled back), keep the file as is
			m_dirty = false;
			setSaveState(SaveState::Saved);
			return true;
		}
		const std::string markdown = markdownText;
		const std::string content = notes::encodeNote(markdown, m_bom, m_crlf);
		const std::uint64_t hash = notes::contentHash(content);

		std::string error;
		auto failed = [&]
		{
			setSaveState(SaveState::SaveFailed);
			report(text::arg("Could not save the note: %1", error));
			return false;
		};
		// make sure nobody changed the file since we last read or wrote it
		if (m_externalState == ExternalState::NoExternalChange && paths::exists(m_currentPath))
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
		if (hash != m_diskHash || !paths::exists(m_currentPath))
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
		if (m_currentPath.empty())
		{
			return;
		}
		aboutToLeaveNote.emit();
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

	std::string AppController::saveConflictCopy()
	{
		const std::string content = notes::encodeNote(m_editor.text(), m_bom, m_crlf);
		const auto folder = toPath(paths::parent(m_currentPath));
		const std::string extension = "." + text::toLower(paths::suffix(m_currentPath));
		std::string error;
		const bool external = isExternal(m_currentPath);
		// external notes get the copy next to them, outside the notes folder
		notes::NoteManager local(folder);
		notes::NoteManager *manager = external ? &local : m_manager.get();
		const auto copy = manager ? manager->createNote(folder, currentNoteName() + " (conflicted copy)", content, extension, &error) : std::nullopt;
		if (!copy)
		{
			report(text::arg("Could not save a copy of your changes: %1", error));
			return {};
		}
		m_dirty = false;
		const std::string created = fromPath(*copy);
		if (external)
		{
			setExternalNotes(with(m_external, created));
		}
		rescan();
		return created;
	}

	void AppController::keepMine()
	{
		if (m_currentPath.empty())
		{
			return;
		}
		// overwrite whatever is on disk with the editor content
		const std::string markdown = m_editor.text();
		const std::string content = notes::encodeNote(markdown, m_bom, m_crlf);
		std::string error;
		if (!notes::writeFileAtomic(toPath(m_currentPath), content, &error))
		{
			setSaveState(SaveState::SaveFailed);
			report(text::arg("Could not save the note: %1", error));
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
		if (m_currentPath.empty())
		{
			return;
		}
		if (!paths::exists(m_currentPath))
		{
			m_dirty = false;
			closeNote();
			return;
		}
		setExternalState(ExternalState::NoExternalChange);
		loadFromDisk(true);
	}

	void AppController::onFileChanged(const std::string &path)
	{
		if (path != m_currentPath)
		{
			return;
		}
		if (!paths::exists(path))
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
		saveStateChanged.emit();
	}

	void AppController::setExternalState(ExternalState state)
	{
		if (m_externalState == state)
		{
			return;
		}
		m_externalState = state;
		externalStateChanged.emit();
	}

	std::string AppController::createNote(const std::string &folder, const std::string &type)
	{
		if (!m_manager)
		{
			return {};
		}
		const std::string dir = folder.empty() ? m_root : (isFolder(folder) ? folder : paths::parent(folder));
		const std::string extension = text::toLower(type) == "txt" ? ".txt" : ".md";
		std::string error;
		const auto path = m_manager->createNote(toPath(dir), "Untitled", {}, extension, &error);
		if (!path)
		{
			report(error);
			return {};
		}
		const std::string created = fromPath(*path);
		m_watcher.refreshFolders();
		rescan();
		openNote(created);
		return created;
	}

	std::string AppController::createFolder(const std::string &folder)
	{
		if (!m_manager)
		{
			return {};
		}
		const std::string dir = folder.empty() ? m_root : (isFolder(folder) ? folder : paths::parent(folder));
		std::string error;
		const auto path = m_manager->createFolder(toPath(dir), "New folder", &error);
		if (!path)
		{
			report(error);
			return {};
		}
		m_model.setExpanded(dir, true);
		m_watcher.refreshFolders();
		rescan();
		return fromPath(*path);
	}

	void AppController::pathMoved(const std::string &from, const std::string &to)
	{
		if (m_currentPath == from || paths::isUnder(m_currentPath, from))
		{
			m_currentPath = to + m_currentPath.substr(from.size());
			m_watcher.setWatchedFile(m_currentPath);
			m_settings->setLastOpenedNote(m_currentPath);
			currentNoteChanged.emit();
		}
		auto remap = [&](std::vector<std::string> list)
		{
			for (std::string &path : list)
			{
				if (paths::isUnder(path, from))
				{
					path = to + path.substr(from.size());
				}
			}
			return list;
		};
		if (std::any_of(m_external.begin(), m_external.end(), [&](const std::string &path) { return paths::isUnder(path, from); }))
		{
			setExternalNotes(remap(m_external));
		}
		if (std::any_of(m_pinned.begin(), m_pinned.end(), [&](const std::string &path) { return paths::isUnder(path, from); }))
		{
			setPinnedNotes(remap(m_pinned));
		}
		std::vector<std::string> expanded = m_model.expandedFolders();
		for (std::string &folder : expanded)
		{
			if (paths::isUnder(folder, from))
			{
				folder = to + folder.substr(from.size());
			}
		}
		m_model.setExpandedFolders(expanded);
	}

	bool AppController::rename(const std::string &rawPath, const std::string &newName)
	{
		const std::string path = paths::clean(rawPath);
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
		notes::NoteManager local(toPath(paths::parent(path)));
		notes::NoteManager &manager = external ? local : *m_manager;
		const auto result = manager.rename(toPath(path), text::trimmed(newName), &error);
		if (!result)
		{
			report(error);
			return false;
		}
		const std::string renamed = fromPath(*result);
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

	bool AppController::move(const std::string &rawPath, const std::string &targetFolder)
	{
		if (!m_manager)
		{
			return false;
		}
		const std::string path = paths::clean(rawPath);
		if (isExternal(path))
		{
			report("Notes outside of the notes folder cannot be moved.");
			return false;
		}
		if (paths::isUnder(m_currentPath, path))
		{
			save();
		}
		const std::string target = targetFolder.empty() ? m_root : paths::clean(targetFolder);
		std::string error;
		const auto result = m_manager->move(toPath(path), toPath(target), &error);
		if (!result)
		{
			report(error);
			return false;
		}
		const std::string moved = fromPath(*result);
		if (moved != path)
		{
			pathMoved(path, moved);
			m_model.setExpanded(target, true);
		}
		m_watcher.refreshFolders();
		rescan();
		return true;
	}

	bool AppController::remove(const std::string &rawPath)
	{
		const std::string path = paths::clean(rawPath);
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
			report("This item cannot be deleted.");
			return false;
		}
		const bool folder = paths::isFolder(path);
		if (folder && !m_manager->folderContainsOnlyNotes(fsPath))
		{
			report(text::arg("\"%1\" contains files that are not notes, so it was not deleted.", paths::fileName(path)));
			return false;
		}
		if (!folder && !notes::NoteManager::isNoteFile(fsPath))
		{
			report("Only notes and folders can be deleted.");
			return false;
		}

		const bool containsCurrent = m_currentPath == path || paths::isUnder(m_currentPath, path);
		if (containsCurrent)
		{
			m_dirty = false; // deleted by the user, do not write it back
			m_saveTimer.stop();
			closeNote();
		}

		if (!moveToTrash(path))
		{
			std::string error;
			if (!m_manager->remove(fsPath, &error))
			{
				report(error);
				rescan();
				return false;
			}
		}
		std::vector<std::string> pinned = m_pinned;
		pinned.erase(std::remove_if(pinned.begin(), pinned.end(), [&](const std::string &pinnedPath) { return paths::isUnder(pinnedPath, path); }), pinned.end());
		if (pinned != m_pinned)
		{
			setPinnedNotes(pinned);
		}
		m_watcher.refreshFolders();
		rescan();
		if (containsCurrent)
		{
			if (const std::string first = m_model.firstNote(); !first.empty())
			{
				openNote(first);
			}
		}
		return true;
	}

	bool AppController::isFolder(const std::string &path) const
	{
		return paths::isFolder(path);
	}

	std::string AppController::parentFolder(const std::string &path) const
	{
		return paths::parent(path);
	}

	void AppController::showInFileManager(const std::string &path)
	{
		const std::string target = path.empty() ? m_root : (isFolder(path) ? path : paths::parent(path));
		openUrl(paths::toFileUrl(target));
	}

	bool AppController::openUrl(const std::string &url)
	{
		if (m_urlOpener && m_urlOpener(url))
		{
			return true;
		}
		report(text::arg("Could not open %1.", url));
		return false;
	}

	bool AppController::openLink(const std::string &href)
	{
		if (href.empty() || href.starts_with('#'))
		{
			return false;
		}
		const std::size_t colon = href.find(':');
		const bool file = href.starts_with("file:");
		// one letter is a windows drive, not a scheme
		const bool scheme = colon != std::string::npos && colon > 1 && href.find_first_of("/ ") > colon;
		if (file || !scheme)
		{
			const std::string local = file ? paths::resolve(href) : paths::percentDecode(href.substr(0, href.find('#')));
			const std::string base = m_currentPath.empty() ? m_root : paths::parent(m_currentPath);
			const bool absolute = notes::pathFromUtf8(local).is_absolute();
			std::string target = paths::clean(absolute ? local : paths::join(base, local));
			if (paths::suffix(target).empty())
			{
				if (paths::exists(target + ".md"))
				{
					target += ".md";
				}
				else if (paths::exists(target + ".txt"))
				{
					target += ".txt";
				}
			}
			if (notes::NoteManager::isNoteFile(toPath(target)) && canOpen(target))
			{
				if (paths::exists(target))
				{
					openNote(target);
					return true;
				}
				report(text::arg("The note \"%1\" does not exist.", local));
				return false;
			}
			return openUrl(paths::toFileUrl(target));
		}
		return openUrl(href);
	}
}
