// markdown parser: blocks, inline styles and raw constructs
#include "markdown/MarkdownParser.h"
#include <catch2/catch_test_macros.hpp>

using namespace sn::markdown;

TEST_CASE("Paragraphs and headings", "[parser]")
{
	const Document doc = parse("# Title\n\nSome text.\n\n### Small\n");
	REQUIRE(doc.blocks.size() == 3);
	CHECK(doc.blocks[0].kind == BlockKind::Heading);
	CHECK(doc.blocks[0].headingLevel == 1);
	CHECK(plainText(doc.blocks[0]) == "Title");
	CHECK(doc.blocks[1].kind == BlockKind::Paragraph);
	CHECK(plainText(doc.blocks[1]) == "Some text.");
	CHECK(doc.blocks[2].headingLevel == 3);
}

TEST_CASE("Setext headings become headings", "[parser]")
{
	const Document doc = parse("Title\n=====\n\nSub\n---\n");
	REQUIRE(doc.blocks.size() == 2);
	CHECK(doc.blocks[0].headingLevel == 1);
	CHECK(doc.blocks[1].headingLevel == 2);
}

TEST_CASE("Inline styles", "[parser]")
{
	const Document doc = parse("a **b** *c* ~~d~~ <u>e</u> `f` [g](http://x.y)\n");
	REQUIRE(doc.blocks.size() == 1);
	const auto &spans = doc.blocks[0].spans;
	auto find = [&](const std::string &text) -> const Span *
	{
		for (const auto &s : spans)
		{
			if (s.text == text)
			{
				return &s;
			}
		}
		return nullptr;
	};
	REQUIRE(find("b"));
	CHECK(find("b")->style == style::kBold);
	CHECK(find("c")->style == style::kItalic);
	CHECK(find("d")->style == style::kStrike);
	CHECK(find("e")->style == style::kUnderline);
	CHECK(find("f")->style == style::kCode);
	REQUIRE(find("g"));
	CHECK(find("g")->href == "http://x.y");
}

TEST_CASE("Nested emphasis combines flags", "[parser]")
{
	const Document doc = parse("***both*** and **bold *and italic***\n");
	const auto &spans = doc.blocks.at(0).spans;
	CHECK(spans.at(0).text == "both");
	CHECK(spans.at(0).style == (style::kBold | style::kItalic));
	bool found = false;
	for (const auto &s : spans)
	{
		if (s.text == "and italic")
		{
			found = s.style == (style::kBold | style::kItalic);
		}
	}
	CHECK(found);
}

TEST_CASE("Lists, nesting and tasks", "[parser]")
{
	const Document doc = parse("- one\n  - nested\n- [x] done\n- [ ] todo\n\n3. three\n4. four\n");
	REQUIRE(doc.blocks.size() == 6);
	CHECK(doc.blocks[0].list == ListKind::Bullet);
	CHECK(doc.blocks[0].indent == 1);
	CHECK(doc.blocks[1].indent == 2);
	CHECK(doc.blocks[2].task == TaskState::Checked);
	CHECK(doc.blocks[3].task == TaskState::Unchecked);
	CHECK(doc.blocks[4].list == ListKind::Ordered);
	CHECK(doc.blocks[4].listStart == 3);
}

TEST_CASE("Block quotes and code blocks", "[parser]")
{
	const Document doc = parse("> quoted\n> > deeper\n\n```cpp\nint x;\n\nint y;\n```\n\n---\n");
	REQUIRE(doc.blocks.size() == 4);
	CHECK(doc.blocks[0].quoteDepth == 1);
	CHECK(doc.blocks[1].quoteDepth == 2);
	CHECK(doc.blocks[2].kind == BlockKind::CodeBlock);
	CHECK(doc.blocks[2].info == "cpp");
	CHECK(doc.blocks[2].text == "int x;\n\nint y;");
	CHECK(doc.blocks[3].kind == BlockKind::Rule);
}

TEST_CASE("Unsupported constructs are kept verbatim", "[parser]")
{
	const std::string table = "| a | b |\n|---|:-:|\n| 1 | 2 |";
	const Document doc = parse("Intro\n\n" + table + "\n\n<div>\nhtml\n</div>\n\n[ref]: https://example.com\n");
	REQUIRE(doc.blocks.size() == 4);
	CHECK(doc.blocks[1].kind == BlockKind::Raw);
	CHECK(doc.blocks[1].text == table);
	CHECK(doc.blocks[2].kind == BlockKind::Raw);
	CHECK(doc.blocks[2].text == "<div>\nhtml\n</div>");
	CHECK(doc.blocks[3].kind == BlockKind::Raw);
	CHECK(doc.blocks[3].text == "[ref]: https://example.com");
}

TEST_CASE("Images and unknown inline HTML are raw spans", "[parser]")
{
	const Document doc = parse("see ![alt](img.png) and <kbd>x</kbd>\n");
	bool image = false;
	bool kbd = false;
	for (const auto &s : doc.blocks.at(0).spans)
	{
		if (s.style == style::kRaw && s.text == "![alt](img.png)")
		{
			image = true;
		}
		if (s.style == style::kRaw && s.text == "<kbd>")
		{
			kbd = true;
		}
	}
	CHECK(image);
	CHECK(kbd);
}

TEST_CASE("Soft and hard line breaks", "[parser]")
{
	const Document doc = parse("one\ntwo\\\nthree\n");
	const auto &spans = doc.blocks.at(0).spans;
	REQUIRE(spans.size() == 3);
	CHECK(spans[0].text == "one\ntwo");
	CHECK(spans[1].style == style::kHardBreak);
	CHECK(spans[2].text == "three");
}

TEST_CASE("Empty input and BOM", "[parser]")
{
	CHECK(parse("").blocks.empty());
	CHECK(parse("\xEF\xBB\xBF# Hi\n").blocks.at(0).headingLevel == 1);
}
