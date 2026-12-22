// real qml window driven by keyboard and mouse events, checks what ends up on disk
#include "QtStringMaker.h"
#include "core/AppController.h"
#include "core/Application.h"
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace sn;

namespace
{
	// SIMPLENOTE_UI_SCREENSHOTS=<dir> saves screenshots for visual review
	void screenshot(QQuickWindow *window, const char *name)
	{
		const QString dir = qEnvironmentVariable("SIMPLENOTE_UI_SCREENSHOTS");
		if (dir.isEmpty())
		{
			return;
		}
		QTest::qWait(250);
		window->grabWindow().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
	}

	QString readText(const QString &path)
	{
		QFile f(path);
		return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
	}

	// waits for the expected content, returns the last content seen
	QString waitForFile(const QString &path, const QString &expected, int timeoutMs = 2000)
	{
		QString text;
		for (int waited = 0; waited <= timeoutMs; waited += 20)
		{
			text = readText(path);
			if (text == expected)
			{
				break;
			}
			QTest::qWait(20);
		}
		return text;
	}
}

TEST_CASE("Typing in the editor produces the expected Markdown file", "[ui]")
{
	QTemporaryDir const dir;
	Settings settings(dir.filePath(QStringLiteral("s.ini")), nullptr);
	AppController app(&settings);
	app.setAutosaveDelay(20);
	REQUIRE(app.chooseNotesDirectory(dir.filePath(QStringLiteral("notes"))));

	Application::registerQmlTypes(&app, &settings);
	QQmlApplicationEngine engine;
	engine.loadFromModule("SimpleNote", "Main");
	REQUIRE_FALSE(engine.rootObjects().isEmpty());
	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
	REQUIRE(window);
	window->show();
	REQUIRE(QTest::qWaitForWindowExposed(window));

	// welcome note opened and shown without being modified
	auto *edit = window->findChild<QQuickItem *>(QStringLiteral("noteTextEdit"));
	REQUIRE(edit);
	CHECK(edit->property("text").toString().contains(QStringLiteral("Welcome to Simple Note")));
	CHECK(app.saveState() == AppController::SaveState::Saved);

	const QString path = app.createNote();
	REQUIRE_FALSE(path.isEmpty());
	QTest::qWait(50);
	edit->forceActiveFocus();
	REQUIRE(edit->hasActiveFocus());

	auto type = [&](const QString &text)
	{
		for (const QChar ch : text)
		{
			QTest::keyClick(window, ch.toLatin1());
		}
		QTest::qWait(10);
	};
	auto key = [&](Qt::Key k, Qt::KeyboardModifiers mods = Qt::NoModifier)
	{
		QTest::keyClick(window, k, mods);
		QTest::qWait(10);
	};

	type(QStringLiteral("# Shopping"));
	key(Qt::Key_Return);
	type(QStringLiteral("- [ ] milk"));
	key(Qt::Key_Return);
	type(QStringLiteral("bread"));
	key(Qt::Key_Return);
	key(Qt::Key_Return); // ends the list
	type(QStringLiteral("Buy "));
	key(Qt::Key_B, Qt::ControlModifier);
	type(QStringLiteral("today"));
	key(Qt::Key_B, Qt::ControlModifier);
	type(QStringLiteral("."));

	CHECK(waitForFile(path, QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\nBuy **today**.\n")) == QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\nBuy **today**.\n"));

	// ctrl+2 turns the paragraph into a heading
	key(Qt::Key_2, Qt::ControlModifier);
	CHECK(waitForFile(path, QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\n## Buy today.\n")) == QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\n## Buy today.\n"));

	// undo restores the paragraph
	key(Qt::Key_Z, Qt::ControlModifier);
	CHECK(waitForFile(path, QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\nBuy **today**.\n")) == QStringLiteral("# Shopping\n\n- [ ] milk\n- [ ] bread\n\nBuy **today**.\n"));

	// clicking a checkbox checks the item
	{
		auto *textEdit = edit;
		QRectF rect;
		QMetaObject::invokeMethod(textEdit, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, 9));
		const QPointF inWindow = textEdit->mapToScene(QPointF(rect.x() - 17, rect.center().y()));
		QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, inWindow.toPoint());
		CHECK(waitForFile(path, QStringLiteral("# Shopping\n\n- [x] milk\n- [ ] bread\n\nBuy **today**.\n")) == QStringLiteral("# Shopping\n\n- [x] milk\n- [ ] bread\n\nBuy **today**.\n"));
	}
	screenshot(window, "ui-editor");

	// ctrl+k opens the link popup
	key(Qt::Key_K, Qt::ControlModifier);
	screenshot(window, "ui-link");
	key(Qt::Key_Escape);

	// settings dialog
	QTest::qWait(300);
	QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
	QTest::qWait(300);
	auto *settingsDialog = window->findChild<QObject *>(QStringLiteral("settingsDialog"));
	REQUIRE(settingsDialog);
	CHECK(settingsDialog->property("visible").toBool());
	screenshot(window, "ui-settings");
	key(Qt::Key_Escape);

	// context menu on a sidebar row, drawn inside the main window
	QTest::qWait(300);
	QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, QPoint(90, 140));
	QTest::qWait(100);
	auto *rowMenu = window->findChild<QObject *>(QStringLiteral("rowMenu"));
	REQUIRE(rowMenu);
	CHECK(rowMenu->property("visible").toBool());
	screenshot(window, "ui-menu");
	key(Qt::Key_Escape);

	// folder picker (qt's own dialog, offscreen has no native one)
	if (!qEnvironmentVariable("SIMPLENOTE_UI_SCREENSHOTS").isEmpty())
	{
		QTest::qWait(200);
		auto *folderDialog = window->findChild<QObject *>(QStringLiteral("folderDialog"));
		REQUIRE(folderDialog);
		QMetaObject::invokeMethod(folderDialog, "open");
		QTest::qWait(500);
		// the dialog may be its own window
		QQuickWindow *shown = window;
		for (QWindow *w : QGuiApplication::topLevelWindows())
		{
			if (w != window && w->isVisible() && qobject_cast<QQuickWindow *>(w))
			{
				shown = qobject_cast<QQuickWindow *>(w);
			}
		}
		screenshot(shown, "ui-folder-dialog");
		QMetaObject::invokeMethod(folderDialog, "close");
	}
}

TEST_CASE("The mouse wheel scrolls the editor by a useful amount", "[ui]")
{
	QTemporaryDir const dir;
	Settings settings(dir.filePath(QStringLiteral("s.ini")), nullptr);
	AppController app(&settings);
	REQUIRE(app.chooseNotesDirectory(dir.filePath(QStringLiteral("notes"))));

	const QString path = app.createNote();
	REQUIRE_FALSE(path.isEmpty());
	{
		QFile f(path);
		REQUIRE(f.open(QIODevice::WriteOnly));
		for (int i = 0; i < 200; ++i)
		{
			f.write(QByteArrayLiteral("Line of text\n\n"));
		}
	}
	app.openNote(path);

	Application::registerQmlTypes(&app, &settings);
	QQmlApplicationEngine engine;
	engine.loadFromModule("SimpleNote", "Main");
	REQUIRE_FALSE(engine.rootObjects().isEmpty());
	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
	REQUIRE(window);
	window->show();
	REQUIRE(QTest::qWaitForWindowExposed(window));
	QTest::qWait(100);

	auto *flick = window->findChild<QQuickItem *>(QStringLiteral("editorFlick"));
	REQUIRE(flick);
	CHECK(flick->property("contentY").toReal() == 0);

	// three notches of a classic mouse wheel over the editor
	const QPointF pos = flick->mapToScene(QPointF(flick->width() / 2, flick->height() / 2));
	for (int i = 0; i < 3; ++i)
	{
		QWheelEvent wheel(pos, window->mapToGlobal(pos), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QGuiApplication::sendEvent(window, &wheel);
		QTest::qWait(30);
	}
	QTest::qWait(300);
	CHECK(flick->property("contentY").toReal() >= 300);
}

namespace
{
	// main window on a fresh notes folder
	struct UiFixture
	{
		QTemporaryDir dir;
		Settings settings{dir.filePath(QStringLiteral("s.ini")), nullptr};
		AppController app{&settings};
		QQmlApplicationEngine engine;
		QQuickWindow *window = nullptr;
		QString notes;

		UiFixture()
		{
			app.setAutosaveDelay(20);
			notes = dir.filePath(QStringLiteral("notes"));
			REQUIRE(app.chooseNotesDirectory(notes));
			Application::registerQmlTypes(&app, &settings);
			engine.loadFromModule("SimpleNote", "Main");
			REQUIRE_FALSE(engine.rootObjects().isEmpty());
			window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
			REQUIRE(window);
			window->show();
			REQUIRE(QTest::qWaitForWindowExposed(window));
			QTest::qWait(100);
		}

		void type(const QString &text)
		{
			for (const QChar ch : text)
			{
				QTest::keyClick(window, ch.toLatin1());
			}
			QTest::qWait(20);
		}

		// all items of the window, delegates and popups are not QObject children
		QList<QQuickItem *> allItems() const
		{
			QQuickItem *root = window->contentItem();
			while (root->parentItem())
			{
				root = root->parentItem();
			}
			QList<QQuickItem *> items{root};
			for (qsizetype i = 0; i < items.size(); ++i)
			{
				items += items[i]->childItems();
			}
			return items;
		}

		QQuickItem *focusedRenameField() const
		{
			for (QQuickItem *item : allItems())
			{
				if (item->objectName() == QLatin1String("renameField") && item->isVisible() && item->hasActiveFocus())
				{
					return item;
				}
			}
			return nullptr;
		}

		QPoint emptySidebarPoint() const
		{
			auto *area = window->findChild<QQuickItem *>(QStringLiteral("sidebarEmptyArea"));
			REQUIRE(area);
			return area->mapToScene(QPointF(area->width() / 2, area->height() - 20)).toPoint();
		}
	};
}

TEST_CASE("A new folder can be named right away", "[ui]")
{
	UiFixture ui;
	QTest::keyClick(ui.window, Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
	// longer than the folder watcher's delay, which rescans the tree
	QTest::qWait(700);
	screenshot(ui.window, "ui-new-folder");
	REQUIRE(ui.focusedRenameField());
	ui.type(QStringLiteral("Projects"));
	QTest::keyClick(ui.window, Qt::Key_Return);
	QTest::qWait(100);
	CHECK(QDir(ui.notes + QStringLiteral("/Projects")).exists());
	CHECK_FALSE(QDir(ui.notes + QStringLiteral("/New folder")).exists());
}

TEST_CASE("A new folder from the context menu can be named right away", "[ui]")
{
	UiFixture ui;
	const QPoint p = ui.emptySidebarPoint();
	QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, p);
	QTest::qWait(200);
	QQuickItem *item = nullptr;
	for (QQuickItem *candidate : ui.allItems())
	{
		if (candidate->isVisible() && candidate->property("text").toString() == QStringLiteral("New folder") && candidate->inherits("QQuickMenuItem"))
		{
			item = candidate;
		}
	}
	REQUIRE(item);
	QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
	QTest::qWait(700);
	REQUIRE(ui.focusedRenameField());
	ui.type(QStringLiteral("Archive"));
	QTest::keyClick(ui.window, Qt::Key_Return);
	QTest::qWait(100);
	CHECK(QDir(ui.notes + QStringLiteral("/Archive")).exists());
}

TEST_CASE("Double click on the empty sidebar area creates a note", "[ui]")
{
	UiFixture const ui;
	const int before = QDir(ui.notes).entryList({QStringLiteral("*.md")}, QDir::Files).size();
	QTest::mouseDClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.emptySidebarPoint());
	QTest::qWait(100);
	CHECK(QDir(ui.notes).entryList({QStringLiteral("*.md")}, QDir::Files).size() == before + 1);
	CHECK(QFileInfo(ui.app.currentNotePath()).fileName() == QStringLiteral("Untitled.md"));
}

TEST_CASE("The title follows the open note", "[ui]")
{
	UiFixture ui;
	const QString welcome = ui.notes + QStringLiteral("/Welcome.md");
	auto *title = ui.window->findChild<QQuickItem *>(QStringLiteral("noteTitle"));
	auto *edit = ui.window->findChild<QQuickItem *>(QStringLiteral("noteTextEdit"));
	REQUIRE(title);
	REQUIRE(edit);

	auto clickRow = [&](const QString &path)
	{
		for (QQuickItem *item : ui.allItems())
		{
			if (item->isVisible() && item->property("path").toString() == path && item->property("isFolder").isValid())
			{
				QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(item->width() / 3, item->height() / 2)).toPoint());
				QTest::qWait(100);
				return;
			}
		}
		FAIL("row not found");
	};

	QTest::keyClick(ui.window, Qt::Key_N, Qt::ControlModifier);
	QTest::qWait(100);
	REQUIRE(title->hasActiveFocus());

	SECTION("after leaving the title unchanged")
	{
		edit->forceActiveFocus();
		clickRow(welcome);
		CHECK(title->property("text").toString() == QStringLiteral("Welcome"));
	}

	SECTION("after confirming a new name")
	{
		ui.type(QStringLiteral("Groceries"));
		QTest::keyClick(ui.window, Qt::Key_Return);
		clickRow(welcome);
		CHECK(title->property("text").toString() == QStringLiteral("Welcome"));
		CHECK(QFileInfo::exists(ui.notes + QStringLiteral("/Groceries.md")));
	}

	SECTION("a name still being typed goes to the note it was typed for")
	{
		ui.type(QStringLiteral("Groceries"));
		clickRow(welcome);
		CHECK(ui.app.currentNotePath() == welcome);
		CHECK(title->property("text").toString() == QStringLiteral("Welcome"));
		CHECK_FALSE(title->hasActiveFocus());
		CHECK(QFileInfo::exists(ui.notes + QStringLiteral("/Groceries.md")));
		CHECK_FALSE(QFileInfo::exists(ui.notes + QStringLiteral("/Untitled.md")));
	}

	// the other note keeps its own name
	edit->forceActiveFocus();
	QTest::qWait(50);
	CHECK(QFileInfo::exists(welcome));
}

TEST_CASE("Plain text notes are edited and saved verbatim", "[ui]")
{
	UiFixture ui;
	QTest::keyClick(ui.window, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
	QTest::qWait(100);
	const QString path = ui.app.currentNotePath();
	REQUIRE(path.endsWith(QStringLiteral("/Untitled.txt")));

	auto *label = ui.window->findChild<QQuickItem *>(QStringLiteral("plainTextLabel"));
	REQUIRE(label);
	CHECK(label->isVisible());

	auto *edit = ui.window->findChild<QQuickItem *>(QStringLiteral("noteTextEdit"));
	REQUIRE(edit);
	edit->forceActiveFocus();
	// markdown shortcuts and formatting do nothing in plain text
	ui.type(QStringLiteral("# not a heading"));
	QTest::keyClick(ui.window, Qt::Key_Return);
	ui.type(QStringLiteral("- [ ] x"));
	QTest::keyClick(ui.window, Qt::Key_B, Qt::ControlModifier);
	ui.type(QStringLiteral(" **y**"));
	const QString expected = QStringLiteral("# not a heading\n- [ ] x **y**");
	CHECK(waitForFile(path, expected) == expected);
	screenshot(ui.window, "ui-plain-text");
}

TEST_CASE("Pinned notes can be reordered by dragging", "[ui]")
{
	UiFixture ui;
	QStringList paths;
	for (int i = 0; i < 3; ++i)
	{
		paths << ui.app.createNote();
		ui.app.togglePinned(paths.last());
	}
	QTest::qWait(100);
	REQUIRE(ui.app.notes()->visiblePinned() == paths);

	auto rowCenter = [&](const QString &path)
	{
		for (QQuickItem *item : ui.allItems())
		{
			if (item->isVisible() && item->property("path").toString() == path && item->property("isFolder").isValid())
			{
				return item->mapToScene(QPointF(item->width() / 3, item->height() / 2)).toPoint();
			}
		}
		FAIL("row not found");
		return QPoint();
	};

	// drag the last pinned note above the first
	const QPoint from = rowCenter(paths[2]);
	const QPoint to = rowCenter(paths[0]) - QPoint(0, 8);
	QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
	QTest::qWait(600);
	for (int step = 1; step <= 10; ++step)
	{
		QTest::mouseMove(ui.window, from + (to - from) * step / 10);
		QTest::qWait(15);
	}
	screenshot(ui.window, "ui-pinned-drag");
	QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, to);
	QTest::qWait(100);
	CHECK(ui.app.notes()->visiblePinned() == QStringList{paths[2], paths[0], paths[1]});
	CHECK(ui.settings.pinnedNotes() == QStringList{paths[2], paths[0], paths[1]});

	// a slow click on a row that cannot be dragged still opens the note
	const QString welcome = ui.notes + QStringLiteral("/Welcome.md");
	const QPoint welcomeRow = rowCenter(welcome);
	QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, welcomeRow);
	QTest::qWait(600);
	QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, welcomeRow);
	QTest::qWait(100);
	CHECK(ui.app.currentNotePath() == welcome);
}

TEST_CASE("Sidebar sections fold away and stay folded", "[ui]")
{
	UiFixture ui;
	const QString pinned = ui.app.createNote();
	ui.app.togglePinned(pinned);
	QTest::qWait(100);

	auto find = [&](auto pred) -> QQuickItem *
	{
		for (QQuickItem *item : ui.allItems())
		{
			if (pred(item))
			{
				return item;
			}
		}
		return nullptr;
	};
	auto row = [&](const QString &path) { return find([&](QQuickItem *item) { return item->property("path").toString() == path && item->property("isFolder").isValid(); }); };
	auto header = [&] { return find([](QQuickItem *item) { return item->objectName() == QLatin1String("sectionHeader_pinned"); }); };

	REQUIRE(header());
	REQUIRE(row(pinned));
	CHECK(row(pinned)->height() > 0);

	QQuickItem *h = header();
	QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, h->mapToScene(QPointF(40, h->height() - 10)).toPoint());
	QTest::qWait(100);
	CHECK(row(pinned)->height() == 0);
	CHECK(ui.settings.value(QStringLiteral("collapsedSections")).toString() == QStringLiteral("pinned"));
	// the other sections stay open
	CHECK(row(ui.notes + QStringLiteral("/Welcome.md"))->height() > 0);
	screenshot(ui.window, "ui-sections-folded");

	h = header();
	QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, h->mapToScene(QPointF(40, h->height() - 10)).toPoint());
	QTest::qWait(100);
	CHECK(row(pinned)->height() > 0);
	CHECK(ui.settings.value(QStringLiteral("collapsedSections")).toString().isEmpty());
}

TEST_CASE("Every sidebar section has a single header", "[ui]")
{
	QTemporaryDir const dir;
	const QString notes = dir.filePath(QStringLiteral("notes"));
	const QString plans = notes + QStringLiteral("/plans");
	REQUIRE(QDir().mkpath(plans));
	const QString first = plans + QStringLiteral("/first.md");
	const QString outside = dir.filePath(QStringLiteral("outside.md"));
	for (const QString &path : {first, plans + QStringLiteral("/second.md"), plans + QStringLiteral("/third.md"), notes + QStringLiteral("/alpha.md"), notes + QStringLiteral("/beta.md"), outside})
	{
		QFile f(path);
		REQUIRE(f.open(QIODevice::WriteOnly));
		f.write("text\n");
	}
	const QString ini = dir.filePath(QStringLiteral("s.ini"));
	const bool external = GENERATE(true, false);
	{
		// the previous run of the app
		Settings settings(ini, nullptr);
		AppController app(&settings);
		REQUIRE(app.chooseNotesDirectory(notes));
		if (external)
		{
			app.importNote(outside);
		}
		else
		{
			app.togglePinned(notes + QStringLiteral("/beta.md"));
		}
		app.openNote(first);
		app.shutdown();
	}

	Settings settings(ini, nullptr);
	AppController app(&settings);
	Application::registerQmlTypes(&app, &settings);
	QQmlApplicationEngine engine;
	engine.loadFromModule("SimpleNote", "Main");
	REQUIRE_FALSE(engine.rootObjects().isEmpty());
	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
	REQUIRE(window);
	window->show();
	REQUIRE(QTest::qWaitForWindowExposed(window));

	auto headers = [&]
	{
		QTest::qWait(150);
		int count = 0;
		QList<QQuickItem *> items{window->contentItem()};
		for (qsizetype i = 0; i < items.size(); ++i)
		{
			items += items[i]->childItems();
			count += items[i]->isVisible() && items[i]->objectName() == QLatin1String("sectionHeader_notes") ? 1 : 0;
		}
		return count;
	};
	const auto folderRow = [&] { return app.notes()->rowOf(plans); };

	CAPTURE(external);
	REQUIRE(app.currentNotePath() == first);
	CHECK(headers() == 1);
	screenshot(window, external ? "ui-sections-external" : "ui-sections-pinned");
	app.notes()->toggleExpanded(folderRow());
	CHECK(headers() == 1);
	app.notes()->toggleExpanded(folderRow());
	CHECK(headers() == 1);
	app.notes()->toggleExpanded(folderRow());
	app.openNote(notes + QStringLiteral("/alpha.md"));
	CHECK(headers() == 1);
	app.openNote(first);
	CHECK(headers() == 1);

	// a new file resets the list
	auto addNote = [&](const QString &path)
	{
		QFile f(path);
		REQUIRE(f.open(QIODevice::WriteOnly));
	};
	addNote(notes + QStringLiteral("/gamma.md"));
	app.refresh();
	CHECK(headers() == 1);

	// the open note is below the visible part of the list
	for (int i = 0; i < 60; ++i)
	{
		addNote(plans + QStringLiteral("/many %1.md").arg(i, 2, 10, QLatin1Char('0')));
	}
	app.refresh();
	app.openNote(notes + QStringLiteral("/gamma.md"));
	app.refresh();
	CHECK(headers() == 1);
	QQuickItem *list = nullptr;
	QList<QQuickItem *> items{window->contentItem()};
	for (qsizetype i = 0; i < items.size() && !list; ++i)
	{
		items += items[i]->childItems();
		list = items[i]->inherits("QQuickListView") ? items[i] : nullptr;
	}
	REQUIRE(list);
	for (const int row : {20, 40, app.notes()->rowCount() - 1, 30, 0})
	{
		QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, row), Q_ARG(int, 0));
		CAPTURE(row);
		CHECK(headers() == (row == 0 ? 1 : 0));
	}
}
