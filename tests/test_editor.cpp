// editor controller: formatting commands, key handling and markdown round trips
#include "QtStringMaker.h"
#include "editor/EditorController.h"
#include "editor/TextDocumentBridge.h"
#include "markdown/MarkdownParser.h"
#include "markdown/MarkdownSerializer.h"
#include <QCoreApplication>
#include <QTextCursor>
#include <QTextDocument>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <functional>

using namespace sn;
using editor::EditorController;

namespace
{
	std::string throughDocument(const std::string &md)
	{
		QTextDocument doc;
		editor::loadDocument(&doc, markdown::parse(md), editor::EditorTheme{});
		return markdown::serialize(editor::readDocument(&doc));
	}

	struct Fixture
	{
		QTextDocument doc;
		EditorController editor;

		explicit Fixture(const QString &md)
		{
			editor.setDocument(&doc);
			editor.loadMarkdown(md);
		}

		std::string markdown() const
		{
			return editor.toMarkdown().toStdString();
		}

		void select(int from, int to)
		{
			editor.setSelection(to, from, to);
		}

		void cursorAt(int pos)
		{
			editor.setSelection(pos, pos, pos);
		}

		// types at the cursor the way the TextEdit would
		void type(const QString &text)
		{
			QTextCursor c(&doc);
			c.setPosition(cursorPos);
			for (const QChar ch : text)
			{
				c.insertText(QString(ch));
				cursorPos = c.position();
				editor.setSelection(cursorPos, cursorPos, cursorPos);
				QCoreApplication::processEvents();
			}
		}

		int cursorPos = 0;
	};
}

TEST_CASE("Markdown survives loading into the editor and reading back", "[editor]")
{
	const std::string input = GENERATE(as<std::string>{}, "# My Project\n\nThis is an example of a formatted note.\n\n- First item\n- Second item\n- Third item\n", "**bold** *italic* ~~strike~~ <u>underline</u> `code`\n",
		"A [link](https://example.com) and ***both***.\n", "- a\n  - b\n    - c\n- d\n", "1. one\n2. two\n   1. nested\n3. three\n", "7. seven\n8. eight\n", "- [ ] todo\n- [x] done\n", "> quote\n> continues\n\nafter\n", "> outer\n>\n> > inner\n",
		"```python\nprint(\"hi\")\n\nx = 1\n```\n", "before\n\n---\n\nafter\n", "| a | b |\n|---|---|\n| 1 | 2 |\n", "line one\nline two\n", "hard\\\nbreak\n", "## Heading with `code`\n", "- item\n\n  continuation paragraph\n\n- next\n",
		"![image](pic.png) and <kbd>x</kbd>\n", "> - list in quote\n> - second\n");
	CAPTURE(input);
	CHECK(throughDocument(input) == input);
}

TEST_CASE("Loading does not mark the document modified", "[editor]")
{
	Fixture const f("# Title\n\ntext\n");
	CHECK_FALSE(f.doc.isModified());
	CHECK_FALSE(f.doc.isUndoAvailable());
}

TEST_CASE("Toggling inline styles on a selection", "[editor]")
{
	Fixture f("hello world\n");
	f.select(0, 5);
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Bold));
	CHECK(f.markdown() == "**hello** world\n");
	CHECK(f.editor.bold());
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Bold));
	CHECK(f.markdown() == "hello world\n");

	f.select(6, 11);
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Italic));
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Underline));
	CHECK(f.markdown() == "hello <u>*world*</u>\n");
	f.editor.clearFormatting();
	CHECK(f.markdown() == "hello world\n");

	f.select(0, 5);
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Code));
	CHECK(f.markdown() == "`hello` world\n");
}

TEST_CASE("A style toggled without selection applies to typed text", "[editor]")
{
	Fixture f("abc\n");
	f.cursorPos = 3;
	f.cursorAt(3);
	f.editor.toggleStyle(static_cast<int>(EditorController::InlineStyle::Bold));
	CHECK(f.editor.bold());
	f.type(QStringLiteral(" def"));
	CHECK(f.markdown() == "abc **def**\n");
}

TEST_CASE("Headings, quotes and code blocks", "[editor]")
{
	Fixture f("title\n\nbody\n");
	f.cursorAt(1);
	f.editor.setHeading(1);
	CHECK(f.markdown() == "# title\n\nbody\n");
	CHECK(f.editor.headingLevel() == 1);
	f.editor.setHeading(2);
	CHECK(f.markdown() == "## title\n\nbody\n");
	f.editor.setHeading(2); // toggles off
	CHECK(f.markdown() == "title\n\nbody\n");

	f.cursorAt(7);
	f.editor.toggleQuote();
	CHECK(f.markdown() == "title\n\n> body\n");
	CHECK(f.editor.quote());
	f.editor.toggleQuote();

	f.select(0, 10);
	f.editor.toggleCodeBlock();
	CHECK(f.markdown() == "```\ntitle\nbody\n```\n");
	CHECK(f.editor.codeBlock());
}

TEST_CASE("Lists: toggle, indent, outdent", "[editor]")
{
	Fixture f("a\n\nb\n\nc\n");
	f.select(0, 5);
	f.editor.toggleList(static_cast<int>(EditorController::ListType::BulletList));
	CHECK(f.markdown() == "- a\n- b\n- c\n");

	f.cursorAt(2);
	f.editor.indent();
	CHECK(f.markdown() == "- a\n  - b\n- c\n");
	f.editor.outdent();
	CHECK(f.markdown() == "- a\n- b\n- c\n");

	f.select(0, 5);
	f.editor.toggleList(static_cast<int>(EditorController::ListType::NumberedList));
	CHECK(f.markdown() == "1. a\n2. b\n3. c\n");

	f.editor.toggleList(static_cast<int>(EditorController::ListType::CheckList));
	CHECK(f.markdown() == "- [ ] a\n- [ ] b\n- [ ] c\n");
	CHECK(f.editor.toggleTaskAt(2));
	CHECK(f.markdown() == "- [ ] a\n- [x] b\n- [ ] c\n");

	f.editor.toggleList(static_cast<int>(EditorController::ListType::CheckList));
	CHECK(f.markdown() == "a\n\nb\n\nc\n");
}

TEST_CASE("Return key behaviour", "[editor]")
{
	SECTION("Return at the end of a heading starts a paragraph")
	{
		Fixture f("# Title\n");
		f.cursorAt(5);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorPos = 6;
		f.type(QStringLiteral("text"));
		CHECK(f.markdown() == "# Title\n\ntext\n");
	}
	SECTION("Return in a checklist item creates an unchecked item")
	{
		Fixture f("- [x] done\n");
		f.cursorAt(4);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorPos = 5;
		f.type(QStringLiteral("next"));
		CHECK(f.markdown() == "- [x] done\n- [ ] next\n");
	}
	SECTION("Return on an empty list item ends the list")
	{
		Fixture f("- a\n-\n");
		f.cursorAt(2);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorPos = 2;
		f.type(QStringLiteral("para"));
		CHECK(f.markdown() == "- a\n\npara\n");
	}
	SECTION("``` and Return creates a code block, Return twice leaves it")
	{
		Fixture const f("```js\n");
		CHECK(f.markdown() == "```js\n```\n"); // empty code block from the file
	}
	SECTION("Typed fence")
	{
		Fixture f("");
		f.type(QStringLiteral("```js"));
		f.cursorAt(5);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorPos = 0;
		f.type(QStringLiteral("x"));
		f.cursorAt(1);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorAt(2);
		REQUIRE(f.editor.handleReturn(false));
		f.cursorPos = 2;
		f.type(QStringLiteral("after"));
		CHECK(f.markdown() == "```js\nx\n```\n\nafter\n");
	}
}

TEST_CASE("Markdown shortcuts while typing", "[editor]")
{
	const auto [typed, expected] = GENERATE(table<QString, std::string>({
		{QStringLiteral("# Title"), "# Title\n"},
		{QStringLiteral("### Small"), "### Small\n"},
		{QStringLiteral("- item"), "- item\n"},
		{QStringLiteral("1. first"), "1. first\n"},
		{QStringLiteral("[ ] task"), "- [ ] task\n"},
		{QStringLiteral("> quote"), "> quote\n"},
		{QStringLiteral("#hashtag"), "\\#hashtag\n"},
	}));
	Fixture f("");
	f.type(typed);
	CAPTURE(typed);
	CHECK(f.markdown() == expected);
}

TEST_CASE("Backspace at the start of a block removes its formatting", "[editor]")
{
	Fixture f("# Title\n\n- item\n");
	f.cursorAt(0);
	REQUIRE(f.editor.handleBackspace());
	CHECK(f.markdown() == "Title\n\n- item\n");
	f.cursorAt(6);
	REQUIRE(f.editor.handleBackspace());
	CHECK(f.markdown() == "Title\n\nitem\n");
	f.cursorAt(7);
	CHECK_FALSE(f.editor.handleBackspace());
}

TEST_CASE("Links", "[editor]")
{
	Fixture f("see docs\n");
	f.select(4, 8);
	f.editor.setLink(QStringLiteral("example.com/docs"));
	CHECK(f.markdown() == "see [docs](https://example.com/docs)\n");
	f.cursorAt(6);
	CHECK(f.editor.link() == QStringLiteral("https://example.com/docs"));
	f.editor.setLink(QStringLiteral("Other note.md"));
	CHECK(f.markdown() == "see [docs](<Other note.md>)\n");
	f.editor.removeLink();
	CHECK(f.markdown() == "see docs\n");

	f.cursorPos = 8;
	f.type(QStringLiteral(" "));
	f.cursorAt(9);
	f.editor.setLink(QStringLiteral("https://qt.io"), QStringLiteral("Qt"));
	CHECK(f.markdown() == "see docs [Qt](https://qt.io)\n");
}

TEST_CASE("Separators", "[editor]")
{
	Fixture f("a\n");
	f.cursorAt(1);
	f.editor.insertRule();
	CHECK(f.markdown() == "a\n\n---\n");
	f.cursorAt(3);
	REQUIRE(f.editor.handleBackspace());
	CHECK(f.markdown() == "a\n");
}

TEST_CASE("Pasted rich text is normalised", "[editor]")
{
	Fixture f("start\n");
	QTextCursor c(&f.doc);
	c.movePosition(QTextCursor::End);
	c.insertHtml(QStringLiteral("<p style='font-size:30px;color:red'>big <b>bold</b> " "<a href='https://x.org'>link</a></p><ul><li>one</li><li>two</li></ul>"));
	f.editor.normalizeRange(0, f.doc.characterCount());
	CHECK(f.markdown() == "startbig **bold** [link](https://x.org)\n\n- one\n- two\n");
}

TEST_CASE("Decorations and word count", "[editor]")
{
	Fixture const f("> a b\n\n---\n\n```\nx\n```\n\n- [ ] t\n");
	QCoreApplication::processEvents();
	QStringList types;
	for (const QVariant &v : f.editor.decorations())
	{
		types << v.toMap().value(QStringLiteral("type")).toString();
	}
	CHECK(types.contains(QStringLiteral("quote")));
	CHECK(types.contains(QStringLiteral("rule")));
	CHECK(types.contains(QStringLiteral("code")));
	CHECK(types.contains(QStringLiteral("task")));
	CHECK(f.editor.wordCount() == 4);
}

TEST_CASE("Undo and redo keep the cursor where the edit was made", "[editor]")
{
	struct Step
	{
		const char *name;
		const char *block;
		std::function<void(Fixture &)> run;
	};

	using Style = EditorController::InlineStyle;
	using List = EditorController::ListType;
	// the caret is at the end of the selection
	auto selectThree = [](Fixture &f)
	{
		if (f.editor.blockStartAt(f.cursorPos) == f.cursorPos)
		{
			f.cursorPos += 3;
		}
		f.select(f.cursorPos - 3, f.cursorPos);
	};
	const std::vector<Step> steps{
		{"heading", "target text", [](Fixture &f) { f.editor.setHeading(2); }},
		{"bullet list", "target text", [](Fixture &f) { f.editor.toggleList(static_cast<int>(List::BulletList)); }},
		{"quote", "target text", [](Fixture &f) { f.editor.toggleQuote(); }},
		{"code block", "target text", [](Fixture &f) { f.editor.toggleCodeBlock(); }},
		{"separator", "target text", [](Fixture &f) { f.editor.insertRule(); }},
		{"link", "target text", [](Fixture &f) { f.editor.setLink(QStringLiteral("example.com"), QStringLiteral("x")); }},
		{"bold", "target text", [&](Fixture &f) { selectThree(f); f.editor.toggleStyle(static_cast<int>(Style::Bold)); }},
		{"clear formatting", "strong", [&](Fixture &f) { selectThree(f); f.editor.clearFormatting(); }},
		{"indent", "middle two", [](Fixture &f) { f.editor.indent(); }},
		{"outdent", "middle two", [](Fixture &f) { f.editor.outdent(); }},
		{"return in a list", "middle two", [](Fixture &f) { REQUIRE(f.editor.handleReturn(false)); }},
		{"backspace in a list", "middle two", [](Fixture &f) { f.cursorPos = f.editor.blockStartAt(f.cursorPos); f.cursorAt(f.cursorPos); REQUIRE(f.editor.handleBackspace()); }},
		{"normalize after paste", "strong", [](Fixture &f) { f.editor.normalizeRange(f.cursorPos, f.cursorPos); }},
		{"check a task", "task", [](Fixture &f) { REQUIRE(f.editor.toggleTaskAt(f.cursorPos)); }},
	};
	const bool atStart = GENERATE(false, true);
	for (const Step &step : steps)
	{
		CAPTURE(step.name, atStart);
		Fixture f("start\n\n- first one\n- first two\n\ntarget text\n\n**strong**\n\n- [ ] task\n\nbetween\n\n- middle one\n- middle two\n\nmore\n\n1. last one\n2. last two\n\nend\n");
		const std::string before = f.markdown();
		QTextCursor const found = f.doc.find(QString::fromLatin1(step.block));
		REQUIRE_FALSE(found.isNull());
		f.cursorPos = atStart ? found.selectionStart() : found.position();
		f.cursorAt(f.cursorPos);
		step.run(f);
		const std::string after = f.markdown();
		if (!f.doc.isUndoAvailable())
		{
			continue; // nothing changed, nothing to undo
		}
		QTextCursor cursor(&f.doc);
		f.doc.undo(&cursor);
		CHECK(f.markdown() == before);
		CHECK(cursor.position() == f.cursorPos);
		f.doc.redo(&cursor);
		CHECK(f.markdown() == after);
		// a new separator puts the caret after it, at most the line and two separators away
		CHECK(std::abs(cursor.position() - f.cursorPos) <= 13);
	}
}

TEST_CASE("Undoing a markdown shortcut keeps the cursor in its line", "[editor]")
{
	Fixture f("- first\n\ntarget\n\n- last\n\nend\n");
	f.cursorPos = f.doc.find(QStringLiteral("target")).selectionStart();
	const int start = f.cursorPos;
	f.type(QStringLiteral("# "));
	CHECK(f.markdown() == "- first\n\n# target\n\n- last\n\nend\n");
	QTextCursor cursor(&f.doc);
	f.doc.undo(&cursor);
	CHECK(cursor.position() == start + 2);
}

TEST_CASE("Undoing return on an empty list item keeps the cursor there", "[editor]")
{
	Fixture f("- one\n- two\n\nafter\n\n- last\n");
	f.cursorPos = f.doc.find(QStringLiteral("two")).position();
	f.cursorAt(f.cursorPos);
	REQUIRE(f.editor.handleReturn(false));
	const int empty = ++f.cursorPos;
	f.cursorAt(empty);
	REQUIRE(f.editor.handleReturn(false));
	QTextCursor cursor(&f.doc);
	f.doc.undo(&cursor);
	CHECK(cursor.position() == empty);
}
