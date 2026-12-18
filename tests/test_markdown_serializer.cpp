// markdown serializer: output format and parse round trips
#include "markdown/MarkdownParser.h"
#include "markdown/MarkdownSerializer.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace sn::markdown;

namespace
{
	std::string roundTrip(const std::string &md)
	{
		return serialize(parse(md));
	}
}

TEST_CASE("Canonical Markdown survives a round trip unchanged", "[serializer]")
{
	const std::string input = GENERATE(as<std::string>{}, "# My Project\n\nThis is an example of a formatted note.\n\n- First item\n- Second item\n- Third item\n", "Plain paragraph.\n", "**bold** *italic* ~~strike~~ <u>underline</u> `code`\n",
		"***bold italic*** text\n", "A [link](https://example.com) here.\n", "## Heading 2\n\n###### Heading 6\n", "- a\n  - b\n    - c\n- d\n", "1. one\n2. two\n   1. nested\n3. three\n", "5. five\n6. six\n", "- [ ] todo\n- [x] done\n",
		"> quote\n> continues\n\nafter\n", "> outer\n>\n> > inner\n", "```python\nprint(\"hi\")\n\nx = 1\n```\n", "````\n```\nnested fence\n```\n````\n", "before\n\n---\n\nafter\n", "| a | b |\n|---|---|\n| 1 | 2 |\n", "line one\nline two\n",
		"hard\\\nbreak\n", "Escaped \\*stars\\* and \\_under\\_ and \\[brackets\\]\n", "snake_case_name stays\n", "- item\n\n  continuation paragraph\n\n- next\n", "![image](pic.png) inline\n", "Text with <kbd>Ctrl</kbd> keys\n",
		"[ref]: https://example.com\n", "Use ``a`b`` for backticks\n", "> - list in quote\n> - second\n");
	CAPTURE(input);
	CHECK(roundTrip(input) == input);
}

TEST_CASE("Serialization is stable for arbitrary input", "[serializer]")
{
	const std::string input = GENERATE(as<std::string>{}, "Title\n=====\n\n* star list\n+ plus list\n", "1) paren\n2) list\n", "    indented code\n", "Text  \nwith trailing-space break\n", "<b>bold html</b> and <em>em</em>\n", "**bold **not**\n",
		"__underscore bold__ and _underscore italic_\n", "- [ ]\n- [x] \n", "# Heading with `code` and **bold**\n", "Line\n# not heading\n", "1986\\. A great year\n", "&amp; &copy; entities\n", "loose\n\n\n\nparagraphs\n", "- a\n\n- b\n",
		"Footnote[^1].\n\n[^1]: The note.\n", "<!-- comment -->\n", "- > quote in list\n", "[link](<url with spaces>) and [x](a(b)c)\n", "***\n___\n", "~single~ tilde\n");
	CAPTURE(input);
	const std::string once = roundTrip(input);
	CHECK(roundTrip(once) == once);
}

TEST_CASE("Special characters are escaped", "[serializer]")
{
	auto text = [](const std::string &s)
	{
		Document d;
		Block b;
		b.spans.push_back(Span{s, style::kNone, {}});
		d.blocks.push_back(b);
		return serialize(d);
	};
	CHECK(text("# not a heading") == "\\# not a heading\n");
	CHECK(text("- not a list") == "\\- not a list\n");
	CHECK(text("1. not a list") == "1\\. not a list\n");
	CHECK(text("a *b* c") == "a \\*b\\* c\n");
	CHECK(text("x <tag> y") == "x \\<tag> y\n");
	CHECK(text("2 < 3") == "2 < 3\n");
	CHECK(text("Tom & Jerry") == "Tom & Jerry\n");
	CHECK(text("file_name") == "file_name\n");
	CHECK(text("_private") == "\\_private\n");
	// escaped text parses back to the same text
	for (const std::string s : {"# a", "*b*", "[c](d)", "`e`", "~~f~~", "<u>g</u>", "h\\i", "1) j", "&amp;"})
	{
		CAPTURE(s);
		CHECK(plainText(parse(text(s)).blocks.at(0)) == s);
	}
}

TEST_CASE("Emphasis delimiters never touch whitespace", "[serializer]")
{
	Document d;
	Block b;
	b.spans = {Span{"a ", style::kNone, {}}, Span{" bold ", style::kBold, {}}, Span{"b", style::kNone, {}}};
	d.blocks.push_back(b);
	CHECK(serialize(d) == "a  **bold** b\n");

	Document mixed;
	Block m;
	m.spans = {Span{"bold ", style::kBold, {}}, Span{"both", style::kBold | style::kItalic, {}}, Span{" end", style::kBold, {}}};
	mixed.blocks.push_back(m);
	const std::string out = serialize(mixed);
	CHECK(out == "**bold *both* end**\n");
	CHECK(serialize(parse(out)) == out);
}

TEST_CASE("Empty paragraphs are dropped, empty list items kept", "[serializer]")
{
	Document d;
	Block const empty;
	Block text;
	text.spans = {Span{"x", style::kNone, {}}};
	Block item;
	item.list = ListKind::Bullet;
	item.indent = 1;
	d.blocks = {empty, text, empty, item};
	CHECK(serialize(d) == "x\n\n-\n");
}

TEST_CASE("CRLF output", "[serializer]")
{
	CHECK(serialize(parse("a\n\nb\n"), SerializeOptions{true}) == "a\r\n\r\nb\r\n");
}
