#pragma once
#include "core/AppController.h"
#include "ui/Controls.h"
#include "ui/Popup.h"
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace sn::ui
{
	// notes, folders and section headers
	class NoteList: public Widget
	{
		public:
			using Section = NoteTreeModel::Section;
			NoteList(Widget *parent, AppController &app);
			std::function<void(const std::string &folder, const std::string &type)> noteRequested;
			std::function<void(const std::string &folder)> folderRequested;
			std::function<void()> importRequested;
			std::function<void(const std::string &path, const std::string &name, bool isFolder)> deleteRequested;
			void rename(const std::string &path);
			bool renaming() const { return !m_renamingPath.empty(); }
			LineEdit &renameField() { return m_renameField; }
			// areas in list coordinates, nothing for hidden rows
			std::optional<Rect> rowRect(const std::string &path) const;
			std::optional<Rect> headerRect(Section section) const;
			const Menu &menu() const { return m_menu; }

			void layout() override;
			void paint(Canvas &canvas) override;
			void paintOver(Canvas &canvas) override;
			bool clipsChildren() const override { return true; }
			bool focusable() const override { return true; }
			bool mousePressed(const MouseEvent &event) override;
			void mouseMoved(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &event) override;
			void mouseLeft() override;
			bool wheel(float notches) override;
			bool keyPressed(const KeyEvent &event) override;
			void focusChanged(bool focused) override;
			CursorShape cursorShape(Point point) const override;
			std::string tooltip(Point point) const override;

		private:
			struct Entry
			{
				int row = -1; // -1 for a header
				Section section = Section::None;
				float y = 0;
				float height = 0;
			};

			void refresh();
			void showCurrentNote();
			bool collapsed(Section section) const { return m_collapsed.contains(section); }
			void toggleSection(Section section);
			const NoteTreeModel::Row &rowOf(const Entry &entry) const;
			const Entry *entryAt(Point point) const;
			const Entry *entryOf(const std::string &path) const;
			Rect rectOf(const Entry &entry) const;
			Rect pinRect(const Entry &entry) const;
			void ensureVisible(const Entry &entry);
			void activate(const std::string &path, bool isFolder);
			void removeOrDelete(const std::string &path, const std::string &name, bool isFolder);
			void finishRename(bool accept);
			void placeRenameField();
			int insertionAt(float y) const;
			void finishReorder();
			void movePinned(const std::string &path, int step);
			void openRowMenu(Point position, const NoteTreeModel::Row &row);
			void openEmptyMenu(Point position);
			void paintHeader(Canvas &canvas, const Entry &entry) const;
			void paintRow(Canvas &canvas, const Entry &entry) const;
			AppController &m_app;
			Scroller m_scroller;
			Menu &m_menu;
			LineEdit &m_renameField;
			std::vector<Entry> m_entries;
			std::set<Section> m_collapsed;
			std::string m_renamingPath;
			std::string m_currentPath; // row for the keyboard
			std::string m_pressedPath;
			std::string m_reorderPath;
			int m_reorderTarget = -1;
			Point m_mouse;
			Timer m_holdTimer;
			std::vector<Connection> m_connections;
	};

	class Sidebar: public Widget
	{
		public:
			Sidebar(Widget *parent, AppController &app);
			std::function<void()> noteCreated;
			std::function<void()> importRequested;
			std::function<void(const std::string &path, const std::string &name, bool isFolder)> deleteRequested;
			void focusSearch();
			void createNote(const std::string &folder = {}, const std::string &type = "md");
			void createFolder(const std::string &folder = {});
			NoteList &list() { return m_list; }
			LineEdit &search() { return m_search; }
			void layout() override;
			void paint(Canvas &canvas) override;

		private:
			void clearSearch();
			AppController &m_app;
			IconButton &m_newNote;
			IconButton &m_newFolder;
			IconButton &m_import;
			LineEdit &m_search;
			NoteList &m_list;
	};
}
