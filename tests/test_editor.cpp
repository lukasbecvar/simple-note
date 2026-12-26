// editor controller: formatting commands, key handling and markdown round trips
#include "base/Text.h"
#include "editor/EditorController.h"
#include "editor/Html.h"
#include "markdown/MarkdownParser.h"
#include "markdown/MarkdownSerializer.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <functional>

using namespace sn;
using editor::EditorController;

namespace style = markdown::style;

namespace
{
	std::string throughDocument(const std::string &md)
	{
		EditorController editor;
		editor.loadMarkdown(md);
		return editor.toMarkdown();
	}

	struct Fixture
	{
		EditorController editor;

		explicit Fixture(const std::string &md)
		{
			editor.loadMarkdown(md);
		}

		std::string markdown() const
		{
			return editor.toMarkdown();
		}

		void select(int from, int to)
		{
			editor.select(from, to);
		}

		void cursorAt(int position)
		{
			editor.setCursor(position);
		}

		// position of a text, every character counts as one
		int find(const std::string &text) const
		{
			const std::u32string all = editor.document().text(0, editor.document().length());
			const std::size_t at = all.find(text::toUtf32(text));
			REQUIRE(at != std::u32string::npos);
			return static_cast<int>(at);
		}

		void type(const std::string &text)
		{
			for (const char ch : text)
			{
				editor.typeText(std::string(1, ch));
			}
		}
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

TEST_CASE("Loading cannot be undone", "[editor]")
{
	Fixture const f("# Title\n\ntext\n");
	CHECK_FALSE(f.editor.canUndo());
}

TEST_CASE("Toggling inline styles on a selection", "[editor]")
{
	Fixture f("hello world\n");
	f.select(0, 5);
	f.editor.toggleStyle(style::kBold);
	CHECK(f.markdown() == "**hello** world\n");
	CHECK(f.editor.hasStyle(style::kBold));
	f.editor.toggleStyle(style::kBold);
	CHECK(f.markdown() == "hello world\n");

	f.select(6, 11);
	f.editor.toggleStyle(style::kItalic);
	f.editor.toggleStyle(style::kUnderline);
	CHECK(f.markdown() == "hello <u>*world*</u>\n");
	f.editor.clearFormatting();
	CHECK(f.markdown() == "hello world\n");

	f.select(0, 5);
	f.editor.toggleStyle(style::kCode);
	CHECK(f.markdown() == "`hello` world\n");
}

TEST_CASE("A style toggled without selection applies to typed text", "[editor]")
{
	Fixture f("abc\n");
	f.cursorAt(3);
	f.editor.toggleStyle(style::kBold);
	CHECK(f.editor.hasStyle(style::kBold));
	f.type(" def");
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
	f.editor.toggleList(EditorController::ListType::BulletList);
	CHECK(f.markdown() == "- a\n- b\n- c\n");

	f.cursorAt(2);
	f.editor.indent();
	CHECK(f.markdown() == "- a\n  - b\n- c\n");
	f.editor.outdent();
	CHECK(f.markdown() == "- a\n- b\n- c\n");

	f.select(0, 5);
	f.editor.toggleList(EditorController::ListType::NumberedList);
	CHECK(f.markdown() == "1. a\n2. b\n3. c\n");

	f.editor.toggleList(EditorController::ListType::CheckList);
	CHECK(f.markdown() == "- [ ] a\n- [ ] b\n- [ ] c\n");
	CHECK(f.editor.toggleTaskAt(2));
	CHECK(f.markdown() == "- [ ] a\n- [x] b\n- [ ] c\n");

	f.editor.toggleList(EditorController::ListType::CheckList);
	CHECK(f.markdown() == "a\n\nb\n\nc\n");
}

TEST_CASE("Return key behaviour", "[editor]")
{
	SECTION("Return at the end of a heading starts a paragraph")
	{
		Fixture f("# Title\n");
		f.cursorAt(5);
		f.editor.insertReturn(false);
		f.type("text");
		CHECK(f.markdown() == "# Title\n\ntext\n");
	}
	SECTION("Return in a checklist item creates an unchecked item")
	{
		Fixture f("- [x] done\n");
		f.cursorAt(4);
		f.editor.insertReturn(false);
		f.type("next");
		CHECK(f.markdown() == "- [x] done\n- [ ] next\n");
	}
	SECTION("Return on an empty list item ends the list")
	{
		Fixture f("- a\n-\n");
		f.cursorAt(2);
		f.editor.insertReturn(false);
		f.type("para");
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
		f.type("```js");
		f.cursorAt(5);
		f.editor.insertReturn(false);
		f.type("x");
		f.cursorAt(1);
		f.editor.insertReturn(false);
		f.cursorAt(2);
		f.editor.insertReturn(false);
		f.type("after");
		CHECK(f.markdown() == "```js\nx\n```\n\nafter\n");
	}
}

TEST_CASE("Markdown shortcuts while typing", "[editor]")
{
	const auto [typed, expected] = GENERATE(table<std::string, std::string>({
		{"# Title", "# Title\n"},
		{"### Small", "### Small\n"},
		{"- item", "- item\n"},
		{"1. first", "1. first\n"},
		{"[ ] task", "- [ ] task\n"},
		{"> quote", "> quote\n"},
		{"#hashtag", "\\#hashtag\n"},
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
	f.editor.backspace();
	CHECK(f.markdown() == "Title\n\n- item\n");
	f.cursorAt(6);
	f.editor.backspace();
	CHECK(f.markdown() == "Title\n\nitem\n");
	f.cursorAt(6);
	f.editor.backspace(); // nothing left but the text
	CHECK(f.markdown() == "Titleitem\n");
}

TEST_CASE("Links", "[editor]")
{
	Fixture f("see docs\n");
	f.select(4, 8);
	f.editor.setLink("example.com/docs");
	CHECK(f.markdown() == "see [docs](https://example.com/docs)\n");
	f.cursorAt(6);
	CHECK(f.editor.link() == "https://example.com/docs");
	f.editor.setLink("Other note.md");
	CHECK(f.markdown() == "see [docs](<Other note.md>)\n");
	f.editor.removeLink();
	CHECK(f.markdown() == "see docs\n");

	f.cursorAt(8);
	f.type(" ");
	f.cursorAt(9);
	f.editor.setLink("https://qt.io", "Qt");
	CHECK(f.markdown() == "see docs [Qt](https://qt.io)\n");
}

TEST_CASE("Separators", "[editor]")
{
	Fixture f("a\n");
	f.cursorAt(1);
	f.editor.insertRule();
	CHECK(f.markdown() == "a\n\n---\n");
	f.cursorAt(3);
	f.editor.backspace();
	CHECK(f.markdown() == "a\n");
}

TEST_CASE("Pasted content joins the text around it", "[editor]")
{
	Fixture f("start end\n");
	f.cursorAt(5);
	f.editor.pasteContent(markdown::parse("big **bold** [link](https://x.org)\n\n- one\n- two\n"));
	CHECK(f.markdown() == "startbig **bold** [link](https://x.org)\n\n- one\n- two end\n");
	f.editor.undo();
	CHECK(f.markdown() == "start end\n");
	CHECK(f.editor.cursor() == 5);
}

TEST_CASE("Pasted plain text", "[editor]")
{
	Fixture f("- item\n\n```\ncode\n```\n");
	f.cursorAt(4);
	f.editor.pasteText(" a\r\nb");
	CHECK(f.markdown() == "- item a\n- b\n\n```\ncode\n```\n");
	f.cursorAt(f.find("code"));
	f.editor.pasteText("1\n2\n");
	CHECK(f.markdown() == "- item a\n- b\n\n```\n1\n2\ncode\n```\n");
}

TEST_CASE("Copied content keeps its formatting", "[editor]")
{
	Fixture f("# Title\n\nsome **bold** text\n");
	f.select(f.find("bold"), f.find(" text"));
	CHECK(f.editor.selectedText() == "bold");
	CHECK(markdown::serialize(f.editor.selectedContent()) == "**bold**\n");
	f.editor.selectAll();
	CHECK(markdown::serialize(f.editor.selectedContent()) == f.markdown());
}

TEST_CASE("Moving and deleting works on visible characters and words", "[editor]")
{
	// a letter with a combining accent, a family emoji and a flag
	Fixture f("e\u0301x \U0001F468\u200D\U0001F469\u200D\U0001F467 \U0001F1E8\U0001F1FF\n");
	CHECK(f.editor.characterRight(0) == 2);
	CHECK(f.editor.characterRight(4) == 9);
	CHECK(f.editor.characterRight(10) == 12);
	f.cursorAt(9);
	f.editor.backspace();
	CHECK(f.editor.toPlainText() == "e\u0301x  \U0001F1E8\U0001F1FF");

	Fixture words("jedna, dvě tři\n");
	CHECK(words.editor.wordRight(0) == 5);
	CHECK(words.editor.wordLeft(10) == 7);
	words.cursorAt(10);
	words.editor.backspace(true);
	CHECK(words.markdown() == "jedna,  tři\n");
}

TEST_CASE("Deleting across blocks joins them", "[editor]")
{
	Fixture f("# Title\n\nbody\n\n> quote\n");
	f.select(3, f.find("quote") + 2);
	f.editor.removeSelection();
	CHECK(f.markdown() == "# Titote\n");
	f.editor.undo();
	CHECK(f.markdown() == "# Title\n\nbody\n\n> quote\n");
}

TEST_CASE("Word count and list state", "[editor]")
{
	Fixture const f("> a b\n\n---\n\n```\nx\n```\n\n- [ ] t\n");
	CHECK(f.editor.wordCount() == 4);
	CHECK(f.editor.isTaskItemAt(f.find("t")));
	CHECK_FALSE(f.editor.isTaskItemAt(0));
}

TEST_CASE("Typing is undone by words", "[editor]")
{
	Fixture f("");
	f.type("one two");
	f.editor.undo();
	CHECK(f.editor.toPlainText() == "one ");
	f.editor.undo();
	CHECK(f.editor.toPlainText().empty());
	f.editor.redo();
	f.editor.redo();
	CHECK(f.markdown() == "one two\n");
	CHECK(f.editor.cursor() == 7);
}

TEST_CASE("Undo and redo keep the cursor where the edit was made", "[editor]")
{
	struct Step
	{
		const char *name;
		const char *block;
		std::function<void(Fixture &)> run;
	};

	using List = EditorController::ListType;
	// the caret is at the end of the selection
	auto selectThree = [](Fixture &f)
	{
		const int start = f.editor.document().blockStart(f.editor.document().blockIndex(f.editor.cursor()));
		const int to = f.editor.cursor() == start ? start + 3 : f.editor.cursor();
		f.select(to - 3, to);
	};
	const std::vector<Step> steps{
		{"heading", "target text", [](Fixture &f) { f.editor.setHeading(2); }},
		{"bullet list", "target text", [](Fixture &f) { f.editor.toggleList(List::BulletList); }},
		{"quote", "target text", [](Fixture &f) { f.editor.toggleQuote(); }},
		{"code block", "target text", [](Fixture &f) { f.editor.toggleCodeBlock(); }},
		{"separator", "target text", [](Fixture &f) { f.editor.insertRule(); }},
		{"link", "target text", [](Fixture &f) { f.editor.setLink("example.com", "x"); }},
		{"bold", "target text", [&](Fixture &f) { selectThree(f); f.editor.toggleStyle(style::kBold); }},
		{"clear formatting", "strong", [&](Fixture &f) { selectThree(f); f.editor.clearFormatting(); }},
		{"indent", "middle two", [](Fixture &f) { f.editor.indent(); }},
		{"outdent", "middle two", [](Fixture &f) { f.editor.outdent(); }},
		{"return in a list", "middle two", [](Fixture &f) { f.editor.insertReturn(false); }},
		{"backspace in a list", "middle two", [](Fixture &f) { f.cursorAt(f.editor.document().blockStart(f.editor.document().blockIndex(f.editor.cursor()))); f.editor.backspace(); }},
		{"paste", "strong", [](Fixture &f) { f.editor.pasteText("x"); }},
		{"check a task", "task", [](Fixture &f) { REQUIRE(f.editor.toggleTaskAt(f.editor.cursor())); }},
	};
	const bool atStart = GENERATE(false, true);
	for (const Step &step : steps)
	{
		CAPTURE(step.name, atStart);
		Fixture f("start\n\n- first one\n- first two\n\ntarget text\n\n**strong**\n\n- [ ] task\n\nbetween\n\n- middle one\n- middle two\n\nmore\n\n1. last one\n2. last two\n\nend\n");
		const std::string before = f.markdown();
		const int found = f.find(step.block);
		f.cursorAt(atStart ? found : found + static_cast<int>(std::string(step.block).size()));
		int cursor = f.editor.cursor();
		const Connection moved = f.editor.selectionChanged.connect(
			[&]
			{
				if (f.markdown() == before)
				{
					cursor = f.editor.cursor(); // where the step really started
				}
			}
		);
		step.run(f);
		const std::string after = f.markdown();
		const int cursorAfter = f.editor.cursor();
		if (!f.editor.canUndo())
		{
			continue; // nothing changed, nothing to undo
		}
		f.editor.undo();
		CHECK(f.markdown() == before);
		CHECK(f.editor.cursor() == cursor);
		f.editor.redo();
		CHECK(f.markdown() == after);
		CHECK(f.editor.cursor() == cursorAfter);
	}
}

TEST_CASE("Undoing a markdown shortcut keeps the cursor in its line", "[editor]")
{
	Fixture f("- first\n\ntarget\n\n- last\n\nend\n");
	const int start = f.find("target");
	f.cursorAt(start);
	f.type("# ");
	CHECK(f.markdown() == "- first\n\n# target\n\n- last\n\nend\n");
	f.editor.undo();
	CHECK(f.editor.cursor() == start + 2);
}

TEST_CASE("Undoing return on an empty list item keeps the cursor there", "[editor]")
{
	Fixture f("- one\n- two\n\nafter\n\n- last\n");
	f.cursorAt(f.find("two") + 3);
	f.editor.insertReturn(false);
	const int empty = f.editor.cursor();
	f.editor.insertReturn(false);
	f.editor.undo();
	CHECK(f.editor.cursor() == empty);
}

TEST_CASE("Pasted rich text becomes clean Markdown", "[editor]")
{
	const auto pasted = [](const std::string &html)
	{
		EditorController editor;
		editor.loadMarkdown("");
		editor.pasteContent(editor::fromHtml(html));
		return editor.toMarkdown();
	};
	CHECK(pasted("<h2>Title</h2><p>Some <b>bold</b> and\n <i>italic</i> &amp; <a href=\"https://example.com\">link</a></p>") == "## Title\n\nSome **bold** and *italic* & [link](https://example.com)\n");
	CHECK(pasted("<ul><li>one<ul><li>nested</li></ul></li><li>two</li></ul>") == "- one\n  - nested\n- two\n");
	CHECK(pasted("<ol><li><p>one</p></li><li><p>two</p></li></ol>") == "1. one\n2. two\n");
	CHECK(pasted("<pre><code>a &lt; b\n  c</code></pre>") == "```\na < b\n  c\n```\n");
	CHECK(pasted("<blockquote><p>quoted</p></blockquote><hr><p>end</p>") == "> quoted\n\n---\n\nend\n");
	CHECK(pasted("<html><head><style>p { color: red }</style></head><body><!--StartFragment--><span style=\"font-weight:700\">x</span><script>bad()</script><!--EndFragment--></body></html>") == "**x**\n");
	CHECK(editor::fromHtml("<div> </div>").blocks.empty());
	// broken input must not crash or hang
	for (const char *broken : {"<", "<a", "<a href=", "<a href=\"x", "&#", "&#x110000;", "<!--", "<li>x</ul></ul>", "</b>"})
	{
		CHECK_NOTHROW(editor::fromHtml(broken));
	}
}

TEST_CASE("Copied formatting survives the way through HTML", "[editor]")
{
	const std::string markdown = "# Title\n\nSome **bold** `code` [link](https://example.com)\n\n- a\n  - b\n- c\n\n1. one\n2. two\n\n- [x] done\n- [ ] open\n\n> quoted\n\n```\nx < y\n\nz\n```\n\nend\n";
	EditorController source;
	source.loadMarkdown(markdown);
	source.selectAll();
	EditorController target;
	target.loadMarkdown("");
	target.pasteContent(editor::fromHtml(editor::toHtml(source.selectedContent())));
	CHECK(target.toMarkdown() == source.toMarkdown());
}
