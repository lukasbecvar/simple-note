#include "ui/Sidebar.h"
#include "base/Text.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <cmath>

namespace sn::ui
{
	namespace
	{
		constexpr float kRowHeight = 30;
		constexpr float kTallRowHeight = 44;
		constexpr float kHeaderHeight = 28;
		constexpr int kHoldDelay = 350; // milliseconds before a pinned note can be dragged

		struct SectionName
		{
			NoteTreeModel::Section section;
			const char *key;
			const char *title;
		};

		constexpr SectionName kSections[] = {{NoteTreeModel::Section::Pinned, "pinned", "PINNED"}, {NoteTreeModel::Section::Notes, "notes", "MY NOTES"}, {NoteTreeModel::Section::External, "external", "OTHER FILES"}};
	}

	NoteList::NoteList(Widget *parent, AppController &app):
		Widget(parent),
		m_app(app),
		m_scroller(*this, false),
		m_menu(add<Menu>()),
		m_renameField(add<LineEdit>()),
		m_holdTimer(kHoldDelay,
			[this]
			{
				m_reorderPath = m_pressedPath;
				m_reorderTarget = insertionAt(m_mouse.y);
				update();
			}
		)
	{
		m_renameField.setVisible(false);
		m_renameField.setColors(theme::kBackground, theme::kAccent);
		m_renameField.setPadding(5);
		m_renameField.accepted = [this] { finishRename(true); };
		m_renameField.cancelled = [this] { finishRename(false); };
		m_renameField.focusMoved = [this](bool focused)
		{
			if (!focused)
			{
				finishRename(true);
			}
		};
		for (const std::string &key : text::split(m_app.settings()->value("collapsedSections"), ','))
		{
			for (const SectionName &name : kSections)
			{
				if (key == name.key)
				{
					m_collapsed.insert(name.section);
				}
			}
		}
		m_connections.push_back(m_app.notes()->changed.connect([this] { refresh(); }));
		m_connections.push_back(m_app.currentNoteChanged.connect([this] { showCurrentNote(); }));
		m_currentPath = m_app.currentNotePath();
	}

	void NoteList::refresh()
	{
		const NoteTreeModel &model = *m_app.notes();
		const bool sections = model.hasSections();
		m_entries.clear();
		float y = 0;
		Section previous = Section::None;
		for (int i = 0; i < model.rowCount(); ++i)
		{
			const NoteTreeModel::Row &row = model.rows()[static_cast<std::size_t>(i)];
			if (sections && row.section != previous)
			{
				m_entries.push_back({-1, row.section, y, kHeaderHeight});
				y += kHeaderHeight;
			}
			previous = row.section;
			if (sections && collapsed(row.section))
			{
				continue;
			}
			const float rowHeight = row.subtitle.empty() ? kRowHeight : kTallRowHeight;
			m_entries.push_back({i, row.section, y, rowHeight});
			y += rowHeight;
		}
		m_scroller.setContent(y, y);
		placeRenameField();
		update();
	}

	void NoteList::layout()
	{
		refresh();
	}

	void NoteList::showCurrentNote()
	{
		m_currentPath = m_app.currentNotePath();
		if (const Entry *entry = entryOf(m_currentPath))
		{
			ensureVisible(*entry);
		}
		update();
	}

	const NoteTreeModel::Row &NoteList::rowOf(const Entry &entry) const
	{
		return m_app.notes()->rows()[static_cast<std::size_t>(entry.row)];
	}

	Rect NoteList::rectOf(const Entry &entry) const
	{
		return {0, entry.y - m_scroller.offset(), width(), entry.height};
	}

	const NoteList::Entry *NoteList::entryAt(Point point) const
	{
		for (const Entry &entry : m_entries)
		{
			if (rectOf(entry).contains(point))
			{
				return &entry;
			}
		}
		return nullptr;
	}

	const NoteList::Entry *NoteList::entryOf(const std::string &path) const
	{
		for (const Entry &entry : m_entries)
		{
			if (entry.row >= 0 && rowOf(entry).path == path)
			{
				return &entry;
			}
		}
		return nullptr;
	}

	std::optional<Rect> NoteList::rowRect(const std::string &path) const
	{
		const Entry *entry = entryOf(path);
		return entry ? std::optional(rectOf(*entry)) : std::nullopt;
	}

	std::optional<Rect> NoteList::headerRect(Section section) const
	{
		for (const Entry &entry : m_entries)
		{
			if (entry.row < 0 && entry.section == section)
			{
				return rectOf(entry);
			}
		}
		return std::nullopt;
	}

	Rect NoteList::pinRect(const Entry &entry) const
	{
		const Rect rect = rectOf(entry);
		return {rect.right() - 34, rect.center().y - 11, 22, 22};
	}

	void NoteList::ensureVisible(const Entry &entry)
	{
		const float offset = m_scroller.offset();
		if (entry.y < offset)
		{
			m_scroller.scrollTo(entry.y);
		}
		else if (entry.y + entry.height > offset + height())
		{
			m_scroller.scrollTo(entry.y + entry.height - height());
		}
	}

	void NoteList::toggleSection(Section section)
	{
		if (m_collapsed.erase(section) == 0)
		{
			m_collapsed.insert(section);
		}
		std::vector<std::string> keys;
		for (const SectionName &name : kSections)
		{
			if (collapsed(name.section))
			{
				keys.emplace_back(name.key);
			}
		}
		m_app.settings()->setValue("collapsedSections", std::string_view(text::join(keys, ",")));
		refresh();
	}

	void NoteList::activate(const std::string &path, bool isFolder)
	{
		if (isFolder)
		{
			m_app.notes()->toggleExpanded(m_app.notes()->rowOf(path));
		}
		else
		{
			m_app.openNote(path);
		}
	}

	void NoteList::removeOrDelete(const std::string &path, const std::string &name, bool isFolder)
	{
		// notes from elsewhere are only taken off the list
		if (m_app.isExternal(path))
		{
			m_app.removeExternal(path);
		}
		else
		{
			deleteRequested(path, name, isFolder);
		}
	}

	void NoteList::rename(const std::string &path)
	{
		const NoteTreeModel &model = *m_app.notes();
		const int row = model.rowOf(path);
		if (row < 0)
		{
			return;
		}
		if (const Section section = model.rows()[static_cast<std::size_t>(row)].section; model.hasSections() && collapsed(section))
		{
			toggleSection(section);
		}
		m_renameField.setText(model.rows()[static_cast<std::size_t>(row)].name);
		m_renamingPath = path;
		if (const Entry *entry = entryOf(path))
		{
			ensureVisible(*entry);
		}
		placeRenameField();
		m_renameField.focus();
		m_renameField.selectAll();
	}

	void NoteList::finishRename(bool accept)
	{
		if (m_renamingPath.empty())
		{
			return;
		}
		const std::string path = std::exchange(m_renamingPath, {});
		const std::string name = text::trimmed(m_renameField.text());
		m_renameField.setVisible(false);
		if (m_renameField.focused())
		{
			focus();
		}
		const int row = m_app.notes()->rowOf(path);
		if (accept && row >= 0 && !name.empty() && name != m_app.notes()->rows()[static_cast<std::size_t>(row)].name)
		{
			m_app.rename(path, name);
		}
		update();
	}

	void NoteList::placeRenameField()
	{
		const Entry *entry = m_renamingPath.empty() ? nullptr : entryOf(m_renamingPath);
		m_renameField.setVisible(entry != nullptr);
		if (!entry)
		{
			m_renamingPath.clear();
			return;
		}
		const Rect rect = rectOf(*entry);
		const float x = 54 + static_cast<float>(rowOf(*entry).depth) * 16 - 5;
		m_renameField.setGeometry({x, rect.center().y - 12, std::max(40.0f, width() - x - 12), 24});
	}

	int NoteList::insertionAt(float y) const
	{
		int index = 0;
		for (const Entry &entry : m_entries)
		{
			if (entry.row < 0 || entry.section != Section::Pinned)
			{
				continue;
			}
			if (y < rectOf(entry).center().y)
			{
				return index;
			}
			++index;
		}
		return index;
	}

	void NoteList::finishReorder()
	{
		const std::string path = std::exchange(m_reorderPath, {});
		const int target = std::exchange(m_reorderTarget, -1);
		const int from = m_app.notes()->rowOf(path);
		if (from >= 0 && target >= 0 && target != from && target != from + 1)
		{
			m_app.movePinned(path, target > from ? target - 1 : target);
		}
		update();
	}

	void NoteList::movePinned(const std::string &path, int step)
	{
		const int row = m_app.notes()->rowOf(path);
		if (row >= 0 && row + step >= 0 && row + step < m_app.notes()->pinnedCount())
		{
			m_app.movePinned(path, row + step);
		}
	}

	bool NoteList::mousePressed(const MouseEvent &event)
	{
		m_mouse = event.position;
		if (event.button == MouseButton::Left && m_scroller.press(event.position))
		{
			return true;
		}
		finishRename(true);
		const Entry *entry = entryAt(event.position);
		m_pressedPath.clear();
		if (!entry)
		{
			if (event.button == MouseButton::Right)
			{
				openEmptyMenu(toWindow(event.position));
			}
			else if (event.button == MouseButton::Left && event.clicks == 2)
			{
				noteRequested("", "md");
			}
			return true;
		}
		if (entry->row < 0)
		{
			if (event.button == MouseButton::Left)
			{
				toggleSection(entry->section);
			}
			return true;
		}
		const NoteTreeModel::Row row = rowOf(*entry);
		if (event.button == MouseButton::Right)
		{
			m_currentPath = row.path;
			openRowMenu(toWindow(event.position), row);
		}
		else if (event.button == MouseButton::Left && !row.isFolder && pinRect(*entry).contains(event.position))
		{
			m_app.togglePinned(row.path);
		}
		else if (event.button == MouseButton::Left)
		{
			m_pressedPath = row.path;
			if (row.section == Section::Pinned && m_app.notes()->pinnedCount() > 1)
			{
				m_holdTimer.start();
			}
		}
		return true;
	}

	void NoteList::mouseMoved(const MouseEvent &event)
	{
		m_mouse = event.position;
		if (m_scroller.drag(event.position))
		{
			placeRenameField();
			return;
		}
		if (!m_reorderPath.empty())
		{
			m_reorderTarget = insertionAt(event.position.y);
		}
		update();
	}

	void NoteList::mouseReleased(const MouseEvent &event)
	{
		m_scroller.release();
		m_holdTimer.stop();
		if (!m_reorderPath.empty())
		{
			m_pressedPath.clear();
			finishReorder();
			return;
		}
		const std::string pressed = std::exchange(m_pressedPath, {});
		const Entry *entry = entryAt(event.position);
		if (!pressed.empty() && entry && entry->row >= 0 && rowOf(*entry).path == pressed)
		{
			m_currentPath = pressed;
			activate(pressed, rowOf(*entry).isFolder);
		}
	}

	void NoteList::mouseLeft()
	{
		m_mouse = {-1, -1};
	}

	bool NoteList::wheel(float notches)
	{
		m_scroller.wheel(notches);
		return true;
	}

	void NoteList::focusChanged(bool)
	{
		if (!entryOf(m_currentPath) && !m_entries.empty())
		{
			const auto first = std::find_if(m_entries.begin(), m_entries.end(), [](const Entry &entry) { return entry.row >= 0; });
			m_currentPath = first == m_entries.end() ? std::string() : rowOf(*first).path;
		}
	}

	CursorShape NoteList::cursorShape(Point point) const
	{
		if (!m_reorderPath.empty())
		{
			return CursorShape::Grab;
		}
		const Entry *entry = entryAt(point);
		const bool link = entry && (entry->row < 0 || (!rowOf(*entry).isFolder && pinRect(*entry).contains(point)));
		return link ? CursorShape::Hand : CursorShape::Arrow;
	}

	std::string NoteList::tooltip(Point point) const
	{
		const Entry *entry = entryAt(point);
		if (!entry || entry->row < 0 || rowOf(*entry).isFolder || !pinRect(*entry).contains(point))
		{
			return {};
		}
		return rowOf(*entry).pinned ? "Unpin" : "Pin to top";
	}

	bool NoteList::keyPressed(const KeyEvent &event)
	{
		if (renaming())
		{
			return false;
		}
		const Entry *entry = entryOf(m_currentPath);
		if (!entry)
		{
			return false;
		}
		const NoteTreeModel::Row row = rowOf(*entry);
		const bool vertical = event.key == Key::Up || event.key == Key::Down;
		if (vertical && event.alt && row.section == Section::Pinned)
		{
			movePinned(row.path, event.key == Key::Up ? -1 : 1);
		}
		else if (vertical)
		{
			const std::ptrdiff_t step = event.key == Key::Up ? -1 : 1;
			std::ptrdiff_t index = entry - m_entries.data() + step;
			const auto count = static_cast<std::ptrdiff_t>(m_entries.size());
			while (index >= 0 && index < count && m_entries[static_cast<std::size_t>(index)].row < 0)
			{
				index += step;
			}
			if (index >= 0 && index < count)
			{
				const Entry &next = m_entries[static_cast<std::size_t>(index)];
				m_currentPath = rowOf(next).path;
				ensureVisible(next);
			}
		}
		else if ((event.key == Key::Left || event.key == Key::Right) && row.isFolder)
		{
			m_app.notes()->setExpanded(row.path, event.key == Key::Right);
		}
		else if (event.key == Key::Return)
		{
			activate(row.path, row.isFolder);
		}
		else if (event.key == Key::F2)
		{
			rename(row.path);
		}
		else if (event.key == Key::Delete)
		{
			removeOrDelete(row.path, row.name, row.isFolder);
		}
		else
		{
			return false;
		}
		update();
		return true;
	}

	void NoteList::openRowMenu(Point position, const NoteTreeModel::Row &row)
	{
		const std::string path = row.path;
		const std::string name = row.name;
		const int index = m_app.notes()->rowOf(path);
		const int pinned = m_app.notes()->pinnedCount();
		std::vector<Menu::Item> items;
		if (row.isFolder)
		{
			items.push_back({"New note here", "notePlus", "", [this, path] { noteRequested(path, "md"); }});
			items.push_back({"New text file here", "note", "", [this, path] { noteRequested(path, "txt"); }});
			items.push_back({"New folder here", "folderPlus", "", [this, path] { folderRequested(path); }});
		}
		else
		{
			items.push_back({"Open", "note", "", [this, path] { m_app.openNote(path); }});
			items.push_back({row.pinned ? "Unpin" : "Pin to top", "pin", "Ctrl+Shift+P", [this, path] { m_app.togglePinned(path); }});
		}
		if (row.section == Section::Pinned && index > 0)
		{
			items.push_back({"Move up", "", "Alt+↑", [this, path] { movePinned(path, -1); }});
		}
		if (row.section == Section::Pinned && index < pinned - 1)
		{
			items.push_back({"Move down", "", "Alt+↓", [this, path] { movePinned(path, 1); }});
		}
		items.emplace_back();
		items.push_back({"Rename", "pencil", "F2", [this, path] { rename(path); }});
		items.push_back({"Show in file manager", "external", "", [this, path] { m_app.showInFileManager(path); }});
		items.emplace_back();
		if (row.external)
		{
			items.push_back({"Remove from list", "close", "Del", [this, path] { m_app.removeExternal(path); }});
		}
		else
		{
			items.push_back({"Delete", "trash", "Del", [this, path, name, folder = row.isFolder] { deleteRequested(path, name, folder); }, true, true});
		}
		m_menu.openAt(position, std::move(items));
	}

	void NoteList::openEmptyMenu(Point position)
	{
		m_menu.openAt(position,
			{
				{"New note", "notePlus", "Ctrl+N", [this] { noteRequested("", "md"); }},
				{"New text file", "note", "Ctrl+Alt+N", [this] { noteRequested("", "txt"); }},
				{"New folder", "folderPlus", "Ctrl+Shift+N", [this] { folderRequested(""); }},
				{"Open file…", "import", "Ctrl+O", [this] { importRequested(); }},
				{},
				{"Open notes folder", "external", "", [this] { m_app.showInFileManager(""); }},
				{"Refresh", "", "", [this] { m_app.refresh(); }},
			}
		);
	}

	void NoteList::paintHeader(Canvas &canvas, const Entry &entry) const
	{
		const Rect rect = rectOf(entry);
		const bool over = hovered() && rect.contains(m_mouse);
		if (over)
		{
			canvas.fillRounded({6, rect.y + 4, rect.width - 12, rect.height - 4}, theme::kRadiusSmall, theme::kHover);
		}
		const float middle = rect.y + 15.5f;
		graphics::drawIcon(canvas, collapsed(entry.section) ? "chevronRight" : "chevronDown", {15.5f, middle}, 11, theme::kTextMuted);
		for (const SectionName &name : kSections)
		{
			if (name.section == entry.section)
			{
				drawText(canvas, name.title, theme::textStyle(10, over ? theme::kTextSecondary : theme::kTextMuted, 600, 1), {25, middle - 8, rect.width - 40, 16});
			}
		}
	}

	void NoteList::paintRow(Canvas &canvas, const Entry &entry) const
	{
		const NoteTreeModel::Row &row = rowOf(entry);
		const Rect rect = rectOf(entry);
		const Rect box{6, rect.y + 1, rect.width - 12, rect.height - 2};
		const bool over = hovered() && m_reorderPath.empty() && rect.contains(m_mouse);
		const bool current = !row.isFolder && row.path == m_app.currentNotePath();
		const bool moving = row.path == m_reorderPath;
		if (moving || current || over)
		{
			canvas.fillRounded(box, theme::kRadiusSmall, moving ? theme::kSurfaceRaised : current ? theme::kAccentSoft : theme::kHover);
		}
		if (moving || (focused() && row.path == m_currentPath))
		{
			canvas.strokeRounded(box, theme::kRadiusSmall, 1, moving ? theme::kAccent : theme::kAccent.withOpacity(0.5f));
		}
		if (current)
		{
			canvas.fill({box.x, box.y + 5, 2, box.height - 10}, theme::kAccent);
		}
		const float x = 12 + static_cast<float>(row.depth) * 16;
		const float middle = rect.center().y;
		if (row.isFolder)
		{
			graphics::drawIcon(canvas, row.expanded ? "chevronDown" : "chevronRight", {x + 8, middle}, 16, over ? theme::kText : theme::kTextSecondary);
		}
		const char *icon = row.isFolder ? (row.expanded ? "folderOpen" : "folder") : row.external ? "noteOpen" : "note";
		graphics::drawIcon(canvas, icon, {x + 29, middle}, 16, current ? theme::kAccent : row.isFolder ? Color::rgb(0xb59a6e) : theme::kTextSecondary);
		if (row.path == m_renamingPath)
		{
			return;
		}
		const float left = x + 42;
		const float space = rect.width - left - (row.isFolder ? 12 : 34);
		const graphics::TextStyle style = theme::textStyle(theme::kFontSize, current || over ? theme::kText : Color::rgb(0xcfcfcf));
		const float suffix = row.plainText ? textWidth(".txt", style, scale()) : 0;
		const float nameWidth = std::max(0.0f, std::min(textWidth(row.name, style, scale()), space - suffix));
		const float nameTop = row.subtitle.empty() ? rect.y : rect.y + 4;
		const float nameHeight = row.subtitle.empty() ? rect.height : 20;
		drawText(canvas, row.name, style, {left, nameTop, nameWidth, nameHeight}, Align::Left, graphics::Elide::Right);
		if (row.plainText)
		{
			drawText(canvas, ".txt", theme::textStyle(theme::kFontSize, theme::kTextMuted), {left + nameWidth, nameTop, suffix, nameHeight});
		}
		if (!row.subtitle.empty())
		{
			const std::string subtitle = row.external ? row.subtitle : text::replaceAll(row.subtitle, "/", " / ");
			drawText(canvas, subtitle, theme::textStyle(11, theme::kTextMuted), {left, rect.y + 24, space, 15}, Align::Left, graphics::Elide::Middle);
		}
		if (!row.isFolder && (row.pinned || over))
		{
			const Rect pin = pinRect(entry);
			const bool overPin = over && pin.contains(m_mouse);
			if (overPin)
			{
				canvas.fillRounded(pin, theme::kRadiusSmall, theme::kHover);
			}
			graphics::drawIcon(canvas, "pin", pin.center(), 13, overPin ? theme::kText : row.pinned ? theme::kAccent : theme::kTextMuted);
		}
	}

	void NoteList::paint(Canvas &canvas)
	{
		placeRenameField();
		canvas.save();
		canvas.clip(bounds());
		for (const Entry &entry : m_entries)
		{
			const Rect rect = rectOf(entry);
			if (rect.bottom() < 0 || rect.y > height())
			{
				continue;
			}
			entry.row < 0 ? paintHeader(canvas, entry) : paintRow(canvas, entry);
		}
		if (m_entries.empty())
		{
			const std::string &filter = m_app.notes()->filter();
			const std::string message = filter.empty() ? "No notes yet.\nCreate one with Ctrl+N." : text::arg("No notes match “%1”", filter);
			const graphics::TextStyle style = theme::textStyle(theme::kFontSize, theme::kTextMuted);
			const float space = width() - 40;
			const float textHeight = paragraphHeight(message, style, space, scale(), 1.3f);
			drawParagraph(canvas, message, style, {20, (height() - textHeight) / 2, space, textHeight}, 1.3f, true);
		}
		canvas.restore();
	}

	void NoteList::paintOver(Canvas &canvas)
	{
		if (!m_reorderPath.empty() && m_reorderTarget >= 0)
		{
			int index = 0;
			float y = -1;
			for (const Entry &entry : m_entries)
			{
				if (entry.row >= 0 && entry.section == Section::Pinned)
				{
					const Rect rect = rectOf(entry);
					y = index < m_reorderTarget ? rect.bottom() : index == m_reorderTarget ? rect.y : y;
					++index;
				}
			}
			canvas.fill({12, y - 1, width() - 24, 2}, theme::kAccent);
		}
		m_scroller.paint(canvas, hovered());
	}

	Sidebar::Sidebar(Widget *parent, AppController &app):
		Widget(parent),
		m_app(app),
		m_newNote(add<IconButton>("notePlus", "New note  (Ctrl+N)", [this] { createNote(); }, 19.0f)),
		m_newFolder(add<IconButton>("folderPlus", "New folder  (Ctrl+Shift+N)", [this] { createFolder(); }, 19.0f)),
		m_import(add<IconButton>("import", "Open a file from elsewhere  (Ctrl+O)", [this] { importRequested(); }, 19.0f)),
		m_search(add<LineEdit>()),
		m_list(add<NoteList>(app))
	{
		m_search.setIcon("search");
		m_search.setPlaceholder("Search notes");
		m_search.changed = [this] { m_app.notes()->setFilter(m_search.text()); };
		m_search.cancelled = [this]
		{
			clearSearch();
			window()->setFocus(nullptr);
		};
		m_search.movedDown = [this] { m_list.focus(); };
		m_search.accepted = [this]
		{
			const NoteTreeModel &model = *m_app.notes();
			if (!model.filter().empty() && model.rowCount() > 0)
			{
				m_app.openNote(std::string(model.rows()[0].path));
			}
		};
		m_list.noteRequested = [this](const std::string &folder, const std::string &type) { createNote(folder, type); };
		m_list.folderRequested = [this](const std::string &folder) { createFolder(folder); };
		m_list.importRequested = [this] { importRequested(); };
		m_list.deleteRequested = [this](const std::string &path, const std::string &name, bool isFolder) { deleteRequested(path, name, isFolder); };
	}

	void Sidebar::clearSearch()
	{
		m_search.setText("");
		m_app.notes()->setFilter("");
	}

	void Sidebar::focusSearch()
	{
		m_search.focus();
		m_search.selectAll();
	}

	void Sidebar::createNote(const std::string &folder, const std::string &type)
	{
		clearSearch();
		if (!m_app.createNote(folder, type).empty())
		{
			noteCreated();
		}
	}

	void Sidebar::createFolder(const std::string &folder)
	{
		clearSearch();
		if (const std::string created = m_app.createFolder(folder); !created.empty())
		{
			m_list.rename(created);
		}
	}

	void Sidebar::layout()
	{
		m_import.setGeometry({width() - 40, 8, 32, 32});
		m_newFolder.setGeometry({width() - 74, 8, 32, 32});
		m_newNote.setGeometry({width() - 108, 8, 32, 32});
		m_search.setGeometry({12, 48, width() - 24, 30});
		m_list.setGeometry({0, 86, width(), std::max(0.0f, height() - 86)});
	}

	void Sidebar::paint(Canvas &canvas)
	{
		canvas.fill(bounds(), theme::kSidebar);
		drawText(canvas, "NOTES", theme::textStyle(11, theme::kTextSecondary, 600, 1.1f), {16, 8, 100, 32});
	}
}
