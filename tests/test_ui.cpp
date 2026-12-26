// main window driven by keyboard and mouse events, checks what ends up on disk
#include "TemporaryFolder.h"
#include "base/EventLoop.h"
#include "core/AppController.h"
#include "platform/Paths.h"
#include "ui/HeadlessHost.h"
#include "ui/MainWindow.h"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>

using namespace sn;
using namespace sn::ui;
using Section = NoteTreeModel::Section;

namespace
{
	std::string readFile(const std::string &path)
	{
		std::ifstream file(notes::pathFromUtf8(path), std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(file), {});
	}

	void writeFile(const std::string &path, const std::string &content)
	{
		std::ofstream(notes::pathFromUtf8(path), std::ios::binary) << content;
	}

	void wait(int milliseconds)
	{
		EventLoop::instance().processFor(milliseconds);
	}

	// main window on a fresh notes folder
	struct UiFixture
	{
		TemporaryFolder dir;
		std::string notes = dir.filePath("notes");
		Settings settings{dir.filePath("s.ini")};
		AppController app{&settings};
		HeadlessHost host;
		std::unique_ptr<MainWindow> window;

		explicit UiFixture(bool chooseNotes = true)
		{
			app.setAutosaveDelay(20);
			if (chooseNotes)
			{
				REQUIRE(app.chooseNotesDirectory(notes));
			}
			window = std::make_unique<MainWindow>(host, app);
			window->resize(1120, 740, 1);
			window->render();
		}

		// SIMPLENOTE_UI_SCREENSHOTS=<dir> saves screenshots for visual review
		void screenshot(const std::string &name)
		{
			if (const char *folder = std::getenv("SIMPLENOTE_UI_SCREENSHOTS"))
			{
				wait(250);
				CHECK(window->render().savePng(std::string(folder) + "/" + name + ".png"));
			}
		}

		void type(const std::string &text)
		{
			for (const char ch : text)
			{
				window->textInput(std::string(1, ch));
			}
		}

		void key(Key key) { window->keyPress({.key = key}); }

		void control(char32_t ch, bool shift = false, bool alt = false)
		{
			const int digit = ch >= U'0' && ch <= U'9' ? static_cast<int>(ch - U'0') : -1;
			window->keyPress({.key = Key::Character, .character = ch, .control = true, .shift = shift, .alt = alt, .digit = digit});
		}

		void click(Point point, MouseButton button = MouseButton::Left, int clicks = 1)
		{
			window->mouseMove(point);
			window->mousePress(point, button, clicks);
			window->mouseRelease(point, button);
			window->render();
		}

		// waits for the expected content, returns the last content seen
		static std::string waitForFile(const std::string &path, const std::string &expected)
		{
			std::string text;
			for (int waited = 0; waited <= 2000; waited += 20)
			{
				text = readFile(path);
				if (text == expected)
				{
					break;
				}
				wait(20);
			}
			return text;
		}

		NoteList &list() { return window->sidebar().list(); }
		LineEdit &title() { return window->editorPane().title(); }
		TextView &text() { return window->editorPane().text(); }
		Point emptySidebarPoint() { return list().toWindow({list().width() / 2, list().height() - 20}); }

		Point rowCenter(const std::string &path)
		{
			const std::optional<Rect> rect = list().rowRect(path);
			REQUIRE(rect);
			return list().toWindow({rect->width / 3, rect->center().y});
		}

		// clicks an item of an open menu
		void choose(const Menu &menu, const std::string &text)
		{
			REQUIRE(menu.isOpen());
			for (std::size_t i = 0; i < menu.items().size(); ++i)
			{
				if (menu.items()[i].text == text)
				{
					click(menu.toWindow(menu.itemRect(i).center()));
					return;
				}
			}
			FAIL("menu item not found");
		}
	};
}

TEST_CASE("Typing in the editor produces the expected Markdown file", "[ui]")
{
	UiFixture ui;
	// welcome note opened and shown without being modified
	CHECK(ui.app.editor()->text().find("Welcome to Simple Note") != std::string::npos);
	CHECK(ui.app.saveState() == AppController::SaveState::Saved);

	const std::string path = ui.app.createNote();
	REQUIRE_FALSE(path.empty());
	ui.text().focus();
	ui.type("# Shopping");
	ui.key(Key::Return);
	ui.type("- [ ] milk");
	ui.key(Key::Return);
	ui.type("bread");
	ui.key(Key::Return);
	ui.key(Key::Return); // ends the list
	ui.type("Buy ");
	ui.control(U'b');
	ui.type("today");
	ui.control(U'b');
	ui.type(".");
	const std::string typed = "# Shopping\n\n- [ ] milk\n- [ ] bread\n\nBuy **today**.\n";
	CHECK(UiFixture::waitForFile(path, typed) == typed);

	// ctrl+2 turns the paragraph into a heading
	ui.control(U'2');
	const std::string heading = "# Shopping\n\n- [ ] milk\n- [ ] bread\n\n## Buy today.\n";
	CHECK(UiFixture::waitForFile(path, heading) == heading);

	// undo restores the paragraph
	ui.control(U'z');
	CHECK(UiFixture::waitForFile(path, typed) == typed);

	// clicking a checkbox checks the item
	const Rect milk = ui.text().positionRect(9);
	ui.click(ui.text().toWindow({milk.x - 17, milk.center().y}));
	const std::string checked = "# Shopping\n\n- [x] milk\n- [ ] bread\n\nBuy **today**.\n";
	CHECK(UiFixture::waitForFile(path, checked) == checked);
	ui.screenshot("ui-editor");

	// ctrl+k opens the link popup
	ui.control(U'k');
	CHECK(ui.window->editorPane().linkPopup().isOpen());
	ui.screenshot("ui-link");
	ui.key(Key::Escape);
	CHECK_FALSE(ui.window->editorPane().linkPopup().isOpen());
	CHECK(ui.text().focused());

	ui.control(U',');
	CHECK(ui.window->settingsDialog().isOpen());
	ui.screenshot("ui-settings");
	ui.key(Key::Escape);
	CHECK_FALSE(ui.window->settingsDialog().isOpen());

	ui.click(ui.rowCenter(path), MouseButton::Right);
	CHECK(ui.list().menu().isOpen());
	ui.screenshot("ui-menu");
	ui.key(Key::Escape);
	CHECK_FALSE(ui.list().menu().isOpen());
}

TEST_CASE("The mouse wheel scrolls the editor by a useful amount", "[ui]")
{
	UiFixture ui;
	std::string content;
	for (int i = 0; i < 200; ++i)
	{
		content += "Line of text\n\n";
	}
	const std::string path = paths::join(ui.notes, "long.md");
	writeFile(path, content);
	ui.app.openNote(path);
	REQUIRE(ui.text().scrollOffset() == 0);
	for (int i = 0; i < 3; ++i)
	{
		ui.window->mouseWheel(ui.text().windowRect().center(), -1);
	}
	wait(200);
	CHECK(ui.text().scrollOffset() >= 300);

	// the caret stays visible when it moves out of the view
	ui.text().focus();
	ui.window->keyPress({.key = Key::End, .control = true});
	const Rect caret = ui.text().caretRect();
	CHECK(caret.y >= 0);
	CHECK(caret.bottom() <= ui.text().height());
}

TEST_CASE("The caret moves between lines and text is selected with the mouse", "[ui]")
{
	UiFixture ui;
	const std::string path = paths::join(ui.notes, "lines.md");
	writeFile(path, "first line\n\nab\n\nthird line\n");
	ui.app.openNote(path);
	ui.text().focus();
	editor::EditorController &editor = *ui.app.editor();
	editor.setCursor(8);
	const float column = ui.text().caretRect().x;
	ui.key(Key::Down);
	CHECK(editor.cursor() == 13);
	// the column is kept over a short line
	ui.key(Key::Down);
	CHECK(editor.cursor() > 14);
	CHECK(std::abs(ui.text().caretRect().x - column) < 8);
	ui.key(Key::Home);
	CHECK(editor.cursor() == 14);
	ui.window->keyPress({.key = Key::End, .shift = true});
	CHECK(editor.selectedText() == "third line");

	const Rect from = ui.text().positionRect(0);
	const Rect to = ui.text().positionRect(5);
	ui.window->mousePress(ui.text().toWindow({from.x + 1, from.center().y}), MouseButton::Left);
	ui.window->mouseMove(ui.text().toWindow({to.x, to.center().y}));
	ui.window->mouseRelease(ui.text().toWindow({to.x, to.center().y}), MouseButton::Left);
	CHECK(editor.selectedText() == "first");
	CHECK(ui.host.primary == "first");
	ui.click(ui.text().toWindow({to.x + 15, to.center().y}), MouseButton::Left, 2);
	CHECK(editor.selectedText() == "line");
}

TEST_CASE("Formatting survives copy and paste", "[ui]")
{
	UiFixture ui;
	const std::string path = paths::join(ui.notes, "copy.md");
	writeFile(path, "Some **bold** text\n");
	ui.app.openNote(path);
	ui.text().focus();
	ui.control(U'a');
	ui.control(U'c');
	CHECK(ui.host.text == "Some bold text");
	CHECK(ui.host.html.find("<strong>bold</strong>") != std::string::npos);
	const std::string target = ui.app.createNote();
	ui.text().focus();
	ui.control(U'v');
	CHECK(UiFixture::waitForFile(target, "Some **bold** text\n") == "Some **bold** text\n");
}

TEST_CASE("A link is added in the popup", "[ui]")
{
	UiFixture ui;
	const std::string path = ui.app.createNote();
	ui.text().focus();
	ui.type("web");
	ui.control(U'a');
	ui.control(U'k');
	ui.type("https://example.com");
	ui.key(Key::Return);
	CHECK(UiFixture::waitForFile(path, "[web](https://example.com)\n") == "[web](https://example.com)\n");
}

TEST_CASE("A new folder can be named right away", "[ui]")
{
	UiFixture ui;
	std::string name = "Projects";
	SECTION("with the shortcut")
	{
		ui.control(U'n', true);
	}
	SECTION("from the context menu")
	{
		name = "Archive";
		ui.click(ui.emptySidebarPoint(), MouseButton::Right);
		ui.choose(ui.list().menu(), "New folder");
	}
	// longer than the delay of the folder watcher, which rescans the tree
	wait(700);
	ui.screenshot("ui-new-folder");
	REQUIRE(ui.list().renaming());
	REQUIRE(ui.list().renameField().focused());
	ui.type(name);
	ui.key(Key::Return);
	CHECK(paths::isFolder(paths::join(ui.notes, name)));
	CHECK_FALSE(paths::exists(paths::join(ui.notes, "New folder")));
}

TEST_CASE("Double click on the empty sidebar area creates a note", "[ui]")
{
	UiFixture ui;
	ui.click(ui.emptySidebarPoint(), MouseButton::Left, 2);
	CHECK(ui.app.currentNotePath() == paths::join(ui.notes, "Untitled.md"));
	CHECK(paths::exists(paths::join(ui.notes, "Untitled.md")));
	CHECK_FALSE(paths::exists(paths::join(ui.notes, "Untitled 2.md")));
}

TEST_CASE("The title follows the open note", "[ui]")
{
	UiFixture ui;
	const std::string welcome = paths::join(ui.notes, "Welcome.md");
	ui.control(U'n');
	REQUIRE(ui.title().focused());

	SECTION("after leaving the title unchanged")
	{
		ui.text().focus();
		ui.click(ui.rowCenter(welcome));
	}
	SECTION("after confirming a new name")
	{
		ui.type("Groceries");
		ui.key(Key::Return);
		CHECK(ui.text().focused());
		ui.click(ui.rowCenter(welcome));
		CHECK(paths::exists(paths::join(ui.notes, "Groceries.md")));
	}
	SECTION("a name still being typed goes to the note it was typed for")
	{
		ui.type("Groceries");
		ui.click(ui.rowCenter(welcome));
		CHECK_FALSE(ui.title().focused());
		CHECK(paths::exists(paths::join(ui.notes, "Groceries.md")));
		CHECK_FALSE(paths::exists(paths::join(ui.notes, "Untitled.md")));
	}
	CHECK(ui.app.currentNotePath() == welcome);
	CHECK(ui.title().text() == "Welcome");
	// the other note keeps its own name
	ui.text().focus();
	CHECK(paths::exists(welcome));
}

TEST_CASE("Plain text notes are edited and saved verbatim", "[ui]")
{
	UiFixture ui;
	ui.control(U'n', false, true);
	const std::string path = ui.app.currentNotePath();
	REQUIRE(path == paths::join(ui.notes, "Untitled.txt"));
	ui.text().focus();
	// markdown shortcuts and formatting do nothing in plain text
	ui.type("# not a heading");
	ui.key(Key::Return);
	ui.type("- [ ] x");
	ui.control(U'b');
	ui.type(" **y**");
	const std::string expected = "# not a heading\n- [ ] x **y**";
	CHECK(UiFixture::waitForFile(path, expected) == expected);
	ui.screenshot("ui-plain-text");
}

TEST_CASE("Pinned notes can be reordered by dragging", "[ui]")
{
	UiFixture ui;
	std::vector<std::string> notes;
	for (int i = 0; i < 3; ++i)
	{
		notes.push_back(ui.app.createNote());
		ui.app.togglePinned(notes.back());
	}
	REQUIRE(ui.app.notes()->visiblePinned() == notes);

	// drag the last pinned note above the first
	const Point from = ui.rowCenter(notes[2]);
	const Point to = ui.rowCenter(notes[0]) - Point{0, 8};
	ui.window->mousePress(from, MouseButton::Left);
	wait(400);
	ui.window->mouseMove({from.x, (from.y + to.y) / 2});
	ui.window->mouseMove(to);
	ui.screenshot("ui-pinned-drag");
	ui.window->mouseRelease(to, MouseButton::Left);
	const std::vector<std::string> expected{notes[2], notes[0], notes[1]};
	CHECK(ui.app.notes()->visiblePinned() == expected);
	CHECK(ui.settings.pinnedNotes() == expected);

	// a slow click on a row that cannot be dragged still opens the note
	const std::string welcome = paths::join(ui.notes, "Welcome.md");
	const Point row = ui.rowCenter(welcome);
	ui.window->mousePress(row, MouseButton::Left);
	wait(400);
	ui.window->mouseRelease(row, MouseButton::Left);
	CHECK(ui.app.currentNotePath() == welcome);
}

TEST_CASE("Sidebar sections fold away and stay folded", "[ui]")
{
	UiFixture ui;
	const std::string pinned = ui.app.createNote();
	ui.app.togglePinned(pinned);
	REQUIRE(ui.list().rowRect(pinned));
	const auto clickHeader = [&]
	{
		const std::optional<Rect> header = ui.list().headerRect(Section::Pinned);
		REQUIRE(header);
		ui.click(ui.list().toWindow({40, header->center().y}));
	};
	clickHeader();
	CHECK_FALSE(ui.list().rowRect(pinned));
	CHECK(ui.settings.value("collapsedSections") == "pinned");
	// the other sections stay open
	CHECK(ui.list().rowRect(paths::join(ui.notes, "Welcome.md")));
	ui.screenshot("ui-sections-folded");
	clickHeader();
	CHECK(ui.list().rowRect(pinned));
	CHECK(ui.settings.value("collapsedSections").empty());
}

TEST_CASE("Sections and notes from elsewhere are listed", "[ui]")
{
	UiFixture ui;
	const std::string outside = ui.dir.filePath("outside.md");
	writeFile(outside, "text\n");
	ui.host.files = {outside};
	ui.control(U'o');
	CHECK(ui.app.currentNotePath() == outside);
	CHECK(ui.list().headerRect(Section::External));
	CHECK(ui.list().headerRect(Section::Notes));
	CHECK_FALSE(ui.list().headerRect(Section::Pinned));
	ui.screenshot("ui-sections-external");

	// delete only takes it off the list
	ui.list().focus();
	ui.key(Key::Delete);
	CHECK_FALSE(ui.window->confirmDialog().isOpen());
	CHECK_FALSE(ui.list().rowRect(outside));
	CHECK(paths::exists(outside));
}

TEST_CASE("Deleting a note asks first", "[ui]")
{
	UiFixture ui;
	const std::string path = ui.app.createNote();
	ui.list().focus();
	ui.key(Key::Delete);
	REQUIRE(ui.window->confirmDialog().isOpen());
	ui.screenshot("ui-delete");
	ui.key(Key::Escape);
	CHECK(paths::exists(path));
	ui.key(Key::Delete);
	ui.key(Key::Return);
	CHECK_FALSE(paths::exists(path));
}

TEST_CASE("Searching filters the list and opens the first match", "[ui]")
{
	UiFixture ui;
	const std::string path = paths::join(ui.notes, "Recipes.md");
	writeFile(path, "text\n");
	ui.app.refresh();
	ui.control(U'f');
	ui.type("reci");
	CHECK(ui.list().rowRect(path));
	CHECK_FALSE(ui.list().rowRect(paths::join(ui.notes, "Welcome.md")));
	ui.key(Key::Return);
	CHECK(ui.app.currentNotePath() == path);
	ui.key(Key::Escape);
	CHECK(ui.app.notes()->filter().empty());
}

TEST_CASE("The notes folder is chosen on the first start", "[ui]")
{
	UiFixture ui(false);
	ui.screenshot("ui-welcome");
	// nothing but the welcome screen reacts
	ui.control(U'n');
	CHECK_FALSE(ui.app.hasNotesDirectory());
	ui.host.folder = ui.notes;
	ui.key(Key::Tab);
	ui.key(Key::Return);
	CHECK(ui.app.hasNotesDirectory());
	CHECK(ui.list().rowRect(paths::join(ui.notes, "Welcome.md")));
}

TEST_CASE("The interface can be larger", "[ui]")
{
	UiFixture ui;
	const float scale = GENERATE(1.0f, 1.5f, 2.0f);
	ui.window->resize(static_cast<int>(1120 * scale), static_cast<int>(740 * scale), scale);
	CHECK(ui.window->width() == 1120);
	ui.app.errorOccurred.emit("Something is wrong");
	CHECK(ui.window->toast().message() == "Something is wrong");
	ui.screenshot("ui-scale-" + std::to_string(static_cast<int>(scale * 100)));
}
