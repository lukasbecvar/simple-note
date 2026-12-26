// app controller: notes folder, autosave, external changes, file operations
#include "TemporaryFolder.h"
#include "core/AppController.h"
#include "notes/NoteFile.h"
#include "platform/Paths.h"
#include <catch2/catch_test_macros.hpp>

using namespace sn;

namespace
{
	std::string readText(const std::string &path)
	{
		std::string content;
		return notes::readFile(notes::pathFromUtf8(path), &content, nullptr) ? content : std::string();
	}

	void writeText(const std::string &path, const std::string &text)
	{
		REQUIRE(notes::writeFileAtomic(notes::pathFromUtf8(path), text, nullptr));
	}

	template <typename Pred>
	bool waitFor(Pred pred, int ms = 3000)
	{
		for (int waited = 0; !pred() && waited < ms; waited += 10)
		{
			EventLoop::instance().processFor(10);
		}
		return pred();
	}

	struct App
	{
		TemporaryFolder dir;
		Settings settings{dir.filePath("settings.ini")};
		std::unique_ptr<AppController> app;
		std::string notes = dir.filePath("notes");
		App()
		{
			app = std::make_unique<AppController>(&settings);
			app->setAutosaveDelay(10);
		}
		void type(const std::string &text)
		{
			app->editor()->setCursor(app->editor()->document().length());
			app->editor()->typeText(text);
		}
	};
}

TEST_CASE("First launch: choosing a folder creates a welcome note", "[app]")
{
	App a;
	CHECK_FALSE(a.app->hasNotesDirectory());
	REQUIRE(a.app->chooseNotesDirectory(a.notes));
	CHECK(a.app->hasNotesDirectory());
	CHECK(a.settings.notesDirectory() == paths::clean(a.notes));
	CHECK(paths::exists(a.notes + "/Welcome.md"));
	CHECK(a.app->currentNoteName() == "Welcome");
	CHECK(a.app->editor()->toPlainText().starts_with("Welcome to Simple Note"));
	CHECK(a.app->saveState() == AppController::SaveState::Saved);
}

TEST_CASE("The notes folder and last note are remembered", "[app]")
{
	TemporaryFolder const dir;
	const std::string ini = dir.filePath("s.ini");
	const std::string notes = dir.filePath("n");
	{
		Settings settings(ini);
		AppController app(&settings);
		app.chooseNotesDirectory(notes);
		app.createNote();
		CHECK(app.currentNoteName() == "Untitled");
	}
	Settings settings(ini);
	AppController const app(&settings);
	CHECK(app.notesDirectory() == paths::clean(notes));
	CHECK(app.currentNoteName() == "Untitled");
}

TEST_CASE("Edits are saved automatically", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string path = a.app->createNote();
	REQUIRE(a.app->currentNotePath() == path);

	a.type("Hello *world*");
	CHECK(a.app->saveState() == AppController::SaveState::Unsaved);
	REQUIRE(waitFor([&] { return a.app->saveState() == AppController::SaveState::Saved; }));
	CHECK(readText(path) == "Hello \\*world\\*\n");
}

TEST_CASE("External changes reload a clean note", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string path = a.app->createNote();
	writeText(path, "# Changed elsewhere\n");
	REQUIRE(waitFor([&] { return a.app->editor()->toPlainText() == "Changed elsewhere"; }));
	CHECK(a.app->externalState() == AppController::ExternalState::NoExternalChange);
}

TEST_CASE("Conflicting external changes are detected", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string path = a.app->createNote();
	a.app->setAutosaveDelay(100000); // keep the edit unsaved
	a.type("mine");
	writeText(path, "theirs\n");
	REQUIRE(waitFor([&] { return a.app->externalState() == AppController::ExternalState::ExternalConflict; }));

	SECTION("keep mine")
	{
		a.app->keepMine();
		CHECK(readText(path) == "mine\n");
		CHECK(a.app->externalState() == AppController::ExternalState::NoExternalChange);
	}
	SECTION("load theirs")
	{
		a.app->loadTheirs();
		CHECK(a.app->editor()->toPlainText() == "theirs");
		CHECK(readText(path) == "theirs\n");
	}
	SECTION("switching notes keeps both versions")
	{
		const std::string other = a.app->createNote();
		CHECK(a.app->currentNotePath() == other);
		CHECK(readText(path) == "theirs\n");
		CHECK(readText(a.notes + "/Untitled (conflicted copy).md") == "mine\n");
	}
}

TEST_CASE("Renaming and deleting the open note", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string path = a.app->createNote();
	a.type("content");
	REQUIRE(a.app->rename(path, "Ideas"));
	CHECK(a.app->currentNoteName() == "Ideas");
	CHECK(readText(a.notes + "/Ideas.md") == "content\n");
	CHECK_FALSE(paths::exists(path));
	CHECK_FALSE(a.app->rename(a.app->currentNotePath(), "Welcome"));
	REQUIRE(a.app->remove(a.app->currentNotePath()));
	CHECK_FALSE(paths::exists(a.notes + "/Ideas.md"));
	CHECK(a.app->currentNoteName() == "Welcome");
}

TEST_CASE("Search filters notes by file name", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string folder = a.app->createFolder();
	a.app->rename(folder, "Projects");
	a.app->createNote(a.notes + "/Projects");
	a.app->rename(a.app->currentNotePath(), "Simple Note plan");
	NoteTreeModel *model = a.app->notes();
	model->setFilter("plan");
	REQUIRE(model->rowCount() == 1);
	CHECK(model->rows()[0].name == "Simple Note plan");
	CHECK(model->rows()[0].subtitle == "Projects");
	model->setFilter({});
	CHECK(model->rowCount() >= 2);
}

TEST_CASE("A file from elsewhere is edited in place", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string outside = a.dir.filePath("elsewhere");
	REQUIRE(std::filesystem::create_directories(outside));
	const std::string file = outside + "/Readme.md";
	writeText(file, "# Readme\n");
	REQUIRE(a.app->importNote(paths::toFileUrl(file)));
	CHECK(a.app->currentNotePath() == file);
	CHECK(a.app->currentNoteExternal());
	CHECK(a.settings.externalNotes() == std::vector<std::string>{file});
	CHECK_FALSE(paths::exists(a.notes + "/Readme.md"));
	NoteTreeModel *model = a.app->notes();
	const int row = model->rowOf(file);
	REQUIRE(row == model->rowCount() - 1);
	CHECK(model->rowOf(a.notes + "/Welcome.md") < row);
	CHECK(model->rows()[static_cast<std::size_t>(row)].external);
	CHECK(model->rows()[static_cast<std::size_t>(row)].section == NoteTreeModel::Section::External);
	CHECK(model->hasSections());
	a.type(" text");
	REQUIRE(waitFor([&] { return a.app->saveState() == AppController::SaveState::Saved; }));
	CHECK(readText(file) == "# Readme text\n");

	SECTION("renaming keeps it in its folder")
	{
		REQUIRE(a.app->rename(file, "Guide"));
		const std::string renamed = outside + "/Guide.md";
		CHECK(a.app->currentNotePath() == renamed);
		CHECK(paths::exists(renamed));
		CHECK(a.settings.externalNotes() == std::vector<std::string>{renamed});
		CHECK_FALSE(a.app->move(renamed, a.notes));
	}
	SECTION("removing it from the list keeps the file")
	{
		REQUIRE(a.app->remove(file));
		CHECK(paths::exists(file));
		CHECK(model->rowOf(file) == -1);
		CHECK(a.settings.externalNotes().empty());
		CHECK(a.app->currentNoteName() == "Welcome");
	}
	SECTION("it is remembered")
	{
		a.app.reset();
		AppController again(&a.settings);
		CHECK(again.isExternal(file));
		CHECK(again.notes()->rowOf(file) == again.notes()->rowCount() - 1);
		CHECK(again.currentNotePath() == file);
	}
}

TEST_CASE("Importing a note from the notes folder just opens it", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string path = a.app->createNote();
	a.app->openNote(a.notes + "/Welcome.md");
	REQUIRE(a.app->importNote(path));
	CHECK(a.app->currentNotePath() == path);
	CHECK_FALSE(a.app->currentNoteExternal());
	CHECK(a.settings.externalNotes().empty());
	CHECK_FALSE(a.app->importNote(a.dir.filePath("missing.md")));
	const std::string other = a.dir.filePath("image.png");
	writeText(other, "x");
	CHECK_FALSE(a.app->importNote(other));
}

TEST_CASE("Pinned notes are listed first", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const std::string folder = a.app->createFolder();
	REQUIRE(a.app->rename(folder, "Projects"));
	const std::string projects = a.notes + "/Projects";
	a.app->createNote(projects);
	const std::string note = a.app->currentNotePath();
	a.app->setPinned(projects, true);
	CHECK_FALSE(a.app->isPinned(projects));
	NoteTreeModel *model = a.app->notes();
	model->setExpanded(projects, false);
	CHECK(model->rowOf(note) == -1);
	a.app->togglePinned(note);
	CHECK(a.app->currentNotePinned());
	CHECK(a.settings.pinnedNotes() == std::vector<std::string>{note});
	REQUIRE(model->rowOf(note) == 0);
	CHECK(model->rows()[0].pinned);
	CHECK(model->rows()[0].section == NoteTreeModel::Section::Pinned);
	CHECK(model->rows()[0].subtitle == "Projects");
	CHECK(model->firstNote() == note);

	// listed once, not again in the expanded folder
	model->setExpanded(projects, true);
	int count = 0;
	for (int i = 0; i < model->rowCount(); ++i)
	{
		count += model->rows()[static_cast<std::size_t>(i)].path == note ? 1 : 0;
	}
	CHECK(count == 1);

	SECTION("renaming the folder keeps the pin")
	{
		REQUIRE(a.app->rename(projects, "Work"));
		const std::string moved = a.notes + "/Work/Untitled.md";
		CHECK(a.app->isPinned(moved));
		CHECK(model->rowOf(moved) == 0);
	}
	SECTION("unpinning puts it back into the tree")
	{
		a.app->togglePinned(note);
		CHECK_FALSE(a.app->currentNotePinned());
		CHECK(a.settings.pinnedNotes().empty());
		CHECK(model->rowOf(note) > model->rowOf(projects));
		CHECK_FALSE(model->hasSections());
	}
	SECTION("deleting drops the pin")
	{
		REQUIRE(a.app->remove(note));
		CHECK(a.settings.pinnedNotes().empty());
	}
}

TEST_CASE("Pinned notes keep a custom order", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	std::vector<std::string> created;
	for (int i = 0; i < 3; ++i)
	{
		created.push_back(a.app->createNote());
		a.app->togglePinned(created.back());
	}
	NoteTreeModel *model = a.app->notes();
	CHECK(model->pinnedCount() == 3);
	a.app->movePinned(created[0], 2);
	CHECK(model->visiblePinned() == std::vector<std::string>{created[1], created[2], created[0]});
	CHECK(model->rowOf(created[0]) == 2);
	CHECK(a.settings.pinnedNotes() == std::vector<std::string>{created[1], created[2], created[0]});
	a.app->movePinned(created[0], 5); // out of range, nothing happens
	a.app->movePinned(a.notes + "/Welcome.md", 0); // not pinned
	CHECK(model->visiblePinned() == std::vector<std::string>{created[1], created[2], created[0]});
	model->setFilter("Untitled");
	CHECK(model->pinnedCount() == 0);
}

TEST_CASE("The interface scale is stored and kept in range", "[app]")
{
	TemporaryFolder dir;
	const std::string ini = dir.filePath("settings.ini");
	{
		Settings settings(ini);
		CHECK(settings.uiScale() == 1.0);
		settings.setUiScale(1.25);
	}
	Settings settings(ini);
	CHECK(settings.uiScale() == 1.25);
	settings.setUiScale(5.0);
	CHECK(settings.uiScale() == 2.0);
	settings.setUiScale(0.1);
	CHECK(settings.uiScale() == 0.8);
	CHECK(Settings::clampUiScale(0.0) == 1.0);
}
