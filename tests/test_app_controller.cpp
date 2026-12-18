// app controller: notes folder, autosave, external changes, file operations
#include "QtStringMaker.h"
#include "core/AppController.h"
#include "notes/NoteFile.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QThread>
#include <QUrl>
#include <catch2/catch_test_macros.hpp>

using namespace sn;

namespace
{
	QString readText(const QString &path)
	{
		QFile f(path);
		if (!f.open(QIODevice::ReadOnly))
		{
			return {};
		}
		return QString::fromUtf8(f.readAll());
	}

	void writeText(const QString &path, const QString &text)
	{
		REQUIRE(notes::writeFileAtomic(notes::pathFromUtf8(path.toStdString()), text.toStdString(), nullptr));
	}

	template <typename Pred>
	bool waitFor(Pred pred, int ms = 3000)
	{
		QElapsedTimer timer;
		timer.start();
		while (!pred() && timer.elapsed() < ms)
		{
			QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
			QThread::msleep(5);
		}
		return pred();
	}

	struct App
	{
		QTemporaryDir dir;
		Settings settings{dir.filePath(QStringLiteral("settings.ini")), nullptr};
		QTextDocument doc;
		std::unique_ptr<AppController> app;
		QString notes = dir.filePath(QStringLiteral("notes"));
		App()
		{
			app = std::make_unique<AppController>(&settings);
			app->setAutosaveDelay(10);
			app->editor()->setDocument(&doc);
		}
		void type(const QString &text)
		{
			QTextCursor c(&doc);
			c.movePosition(QTextCursor::End);
			c.insertText(text);
		}
	};
}

TEST_CASE("First launch: choosing a folder creates a welcome note", "[app]")
{
	App a;
	CHECK_FALSE(a.app->hasNotesDirectory());
	REQUIRE(a.app->chooseNotesDirectory(a.notes));
	CHECK(a.app->hasNotesDirectory());
	CHECK(a.settings.notesDirectory() == QDir::cleanPath(a.notes));
	CHECK(QFile::exists(a.notes + QStringLiteral("/Welcome.md")));
	CHECK(a.app->currentNoteName() == QStringLiteral("Welcome"));
	CHECK(a.doc.toPlainText().startsWith(QStringLiteral("Welcome to Simple Note")));
	CHECK(a.app->saveState() == AppController::SaveState::Saved);
}

TEST_CASE("The notes folder and last note are remembered", "[app]")
{
	QTemporaryDir const dir;
	const QString ini = dir.filePath(QStringLiteral("s.ini"));
	const QString notes = dir.filePath(QStringLiteral("n"));
	{
		Settings settings(ini, nullptr);
		AppController app(&settings);
		app.chooseNotesDirectory(notes);
		app.createNote();
		CHECK(app.currentNoteName() == QStringLiteral("Untitled"));
	}
	Settings settings(ini, nullptr);
	AppController const app(&settings);
	CHECK(app.notesDirectory() == QDir::cleanPath(notes));
	CHECK(app.currentNoteName() == QStringLiteral("Untitled"));
}

TEST_CASE("Edits are saved automatically", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString path = a.app->createNote();
	REQUIRE(a.app->currentNotePath() == path);

	a.type(QStringLiteral("Hello *world*"));
	CHECK(a.app->saveState() == AppController::SaveState::Unsaved);
	REQUIRE(waitFor([&] { return a.app->saveState() == AppController::SaveState::Saved; }));
	CHECK(readText(path) == QStringLiteral("Hello \\*world\\*\n"));
}

TEST_CASE("External changes reload a clean note", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString path = a.app->createNote();
	writeText(path, QStringLiteral("# Changed elsewhere\n"));
	REQUIRE(waitFor([&] { return a.doc.toPlainText() == QStringLiteral("Changed elsewhere"); }));
	CHECK(a.app->externalState() == AppController::ExternalState::NoExternalChange);
}

TEST_CASE("Conflicting external changes are detected", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString path = a.app->createNote();
	a.app->setAutosaveDelay(100000); // keep the edit unsaved
	a.type(QStringLiteral("mine"));
	writeText(path, QStringLiteral("theirs\n"));
	REQUIRE(waitFor([&] { return a.app->externalState() == AppController::ExternalState::ExternalConflict; }));

	SECTION("keep mine")
	{
		a.app->keepMine();
		CHECK(readText(path) == QStringLiteral("mine\n"));
		CHECK(a.app->externalState() == AppController::ExternalState::NoExternalChange);
	}
	SECTION("load theirs")
	{
		a.app->loadTheirs();
		CHECK(a.doc.toPlainText() == QStringLiteral("theirs"));
		CHECK(readText(path) == QStringLiteral("theirs\n"));
	}
	SECTION("switching notes keeps both versions")
	{
		const QString other = a.app->createNote();
		CHECK(a.app->currentNotePath() == other);
		CHECK(readText(path) == QStringLiteral("theirs\n"));
		CHECK(readText(a.notes + QStringLiteral("/Untitled (conflicted copy).md")) == QStringLiteral("mine\n"));
	}
}

TEST_CASE("Renaming and deleting the open note", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString path = a.app->createNote();
	a.type(QStringLiteral("content"));
	REQUIRE(a.app->rename(path, QStringLiteral("Ideas")));
	CHECK(a.app->currentNoteName() == QStringLiteral("Ideas"));
	CHECK(readText(a.notes + QStringLiteral("/Ideas.md")) == QStringLiteral("content\n"));
	CHECK_FALSE(QFile::exists(path));
	CHECK_FALSE(a.app->rename(a.app->currentNotePath(), QStringLiteral("Welcome")));
	REQUIRE(a.app->remove(a.app->currentNotePath()));
	CHECK_FALSE(QFile::exists(a.notes + QStringLiteral("/Ideas.md")));
	CHECK(a.app->currentNoteName() == QStringLiteral("Welcome"));
}

TEST_CASE("Search filters notes by file name", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString folder = a.app->createFolder();
	a.app->rename(folder, QStringLiteral("Projects"));
	a.app->createNote(a.notes + QStringLiteral("/Projects"));
	a.app->rename(a.app->currentNotePath(), QStringLiteral("Simple Note plan"));
	NoteTreeModel *model = a.app->notes();
	model->setFilter(QStringLiteral("plan"));
	REQUIRE(model->rowCount() == 1);
	CHECK(model->data(model->index(0), NoteTreeModel::kNameRole).toString() == QStringLiteral("Simple Note plan"));
	CHECK(model->data(model->index(0), NoteTreeModel::kSubtitleRole).toString() == QStringLiteral("Projects"));
	model->setFilter(QString());
	CHECK(model->rowCount() >= 2);
}

TEST_CASE("A file from elsewhere is edited in place", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString outside = a.dir.filePath(QStringLiteral("elsewhere"));
	REQUIRE(QDir().mkpath(outside));
	const QString file = outside + QStringLiteral("/Readme.md");
	writeText(file, QStringLiteral("# Readme\n"));
	REQUIRE(a.app->importNote(QUrl::fromLocalFile(file).toString()));
	CHECK(a.app->currentNotePath() == file);
	CHECK(a.app->currentNoteExternal());
	CHECK(a.settings.externalNotes() == QStringList{file});
	CHECK_FALSE(QFile::exists(a.notes + QStringLiteral("/Readme.md")));
	NoteTreeModel *model = a.app->notes();
	const int row = model->rowOf(file);
	REQUIRE(row == model->rowCount() - 1);
	CHECK(model->rowOf(a.notes + QStringLiteral("/Welcome.md")) < row);
	CHECK(model->data(model->index(row), NoteTreeModel::kExternalRole).toBool());
	CHECK(model->data(model->index(row), NoteTreeModel::kSectionRole).toString() == QStringLiteral("external"));
	CHECK(model->hasSections());
	a.type(QStringLiteral(" text"));
	REQUIRE(waitFor([&] { return a.app->saveState() == AppController::SaveState::Saved; }));
	CHECK(readText(file) == QStringLiteral("# Readme text\n"));

	SECTION("renaming keeps it in its folder")
	{
		REQUIRE(a.app->rename(file, QStringLiteral("Guide")));
		const QString renamed = outside + QStringLiteral("/Guide.md");
		CHECK(a.app->currentNotePath() == renamed);
		CHECK(QFile::exists(renamed));
		CHECK(a.settings.externalNotes() == QStringList{renamed});
		CHECK_FALSE(a.app->move(renamed, a.notes));
	}
	SECTION("removing it from the list keeps the file")
	{
		REQUIRE(a.app->remove(file));
		CHECK(QFile::exists(file));
		CHECK(model->rowOf(file) == -1);
		CHECK(a.settings.externalNotes().isEmpty());
		CHECK(a.app->currentNoteName() == QStringLiteral("Welcome"));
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
	const QString path = a.app->createNote();
	a.app->openNote(a.notes + QStringLiteral("/Welcome.md"));
	REQUIRE(a.app->importNote(path));
	CHECK(a.app->currentNotePath() == path);
	CHECK_FALSE(a.app->currentNoteExternal());
	CHECK(a.settings.externalNotes().isEmpty());
	CHECK_FALSE(a.app->importNote(a.dir.filePath(QStringLiteral("missing.md"))));
	const QString other = a.dir.filePath(QStringLiteral("image.png"));
	writeText(other, QStringLiteral("x"));
	CHECK_FALSE(a.app->importNote(other));
}

TEST_CASE("Pinned notes are listed first", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	const QString folder = a.app->createFolder();
	REQUIRE(a.app->rename(folder, QStringLiteral("Projects")));
	const QString projects = a.notes + QStringLiteral("/Projects");
	a.app->createNote(projects);
	const QString note = a.app->currentNotePath();
	a.app->setPinned(projects, true);
	CHECK_FALSE(a.app->isPinned(projects));
	NoteTreeModel *model = a.app->notes();
	model->setExpanded(projects, false);
	CHECK(model->rowOf(note) == -1);
	a.app->togglePinned(note);
	CHECK(a.app->currentNotePinned());
	CHECK(a.settings.pinnedNotes() == QStringList{note});
	REQUIRE(model->rowOf(note) == 0);
	CHECK(model->data(model->index(0), NoteTreeModel::kPinnedRole).toBool());
	CHECK(model->data(model->index(0), NoteTreeModel::kSectionRole).toString() == QStringLiteral("pinned"));
	CHECK(model->data(model->index(0), NoteTreeModel::kSubtitleRole).toString() == QStringLiteral("Projects"));
	CHECK(model->firstNote() == note);

	// listed once, not again in the expanded folder
	model->setExpanded(projects, true);
	int count = 0;
	for (int i = 0; i < model->rowCount(); ++i)
	{
		count += model->data(model->index(i), NoteTreeModel::kPathRole).toString() == note ? 1 : 0;
	}
	CHECK(count == 1);

	SECTION("renaming the folder keeps the pin")
	{
		REQUIRE(a.app->rename(projects, QStringLiteral("Work")));
		const QString moved = a.notes + QStringLiteral("/Work/Untitled.md");
		CHECK(a.app->isPinned(moved));
		CHECK(model->rowOf(moved) == 0);
	}
	SECTION("unpinning puts it back into the tree")
	{
		a.app->togglePinned(note);
		CHECK_FALSE(a.app->currentNotePinned());
		CHECK(a.settings.pinnedNotes().isEmpty());
		CHECK(model->rowOf(note) > model->rowOf(projects));
		CHECK_FALSE(model->hasSections());
	}
	SECTION("deleting drops the pin")
	{
		REQUIRE(a.app->remove(note));
		CHECK(a.settings.pinnedNotes().isEmpty());
	}
}

TEST_CASE("Pinned notes keep a custom order", "[app]")
{
	App a;
	a.app->chooseNotesDirectory(a.notes);
	QStringList paths;
	for (int i = 0; i < 3; ++i)
	{
		paths << a.app->createNote();
		a.app->togglePinned(paths.last());
	}
	NoteTreeModel *model = a.app->notes();
	CHECK(model->pinnedCount() == 3);
	a.app->movePinned(paths[0], 2);
	CHECK(model->visiblePinned() == QStringList{paths[1], paths[2], paths[0]});
	CHECK(model->rowOf(paths[0]) == 2);
	CHECK(a.settings.pinnedNotes() == QStringList{paths[1], paths[2], paths[0]});
	a.app->movePinned(paths[0], 5); // out of range, nothing happens
	a.app->movePinned(a.notes + QStringLiteral("/Welcome.md"), 0); // not pinned
	CHECK(model->visiblePinned() == QStringList{paths[1], paths[2], paths[0]});
	model->setFilter(QStringLiteral("Untitled"));
	CHECK(model->pinnedCount() == 0);
}

TEST_CASE("The interface scale is stored and kept in range", "[app]")
{
	QTemporaryDir dir;
	const QString ini = dir.filePath(QStringLiteral("settings.ini"));
	{
		Settings settings(ini, nullptr);
		CHECK(settings.uiScale() == 1.0);
		settings.setUiScale(1.25);
	}
	Settings settings(ini, nullptr);
	CHECK(settings.uiScale() == 1.25);
	settings.setUiScale(5.0);
	CHECK(settings.uiScale() == 2.0);
	settings.setUiScale(0.1);
	CHECK(settings.uiScale() == 0.8);
	CHECK(Settings::clampUiScale(0.0) == 1.0);
}
