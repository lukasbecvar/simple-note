#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sn::markdown
{
	namespace style
	{
		constexpr std::uint32_t kNone = 0;
		constexpr std::uint32_t kBold = 1u << 0;
		constexpr std::uint32_t kItalic = 1u << 1;
		constexpr std::uint32_t kStrike = 1u << 2;
		constexpr std::uint32_t kUnderline = 1u << 3;
		constexpr std::uint32_t kCode = 1u << 4;
		constexpr std::uint32_t kRaw = 1u << 5;
		constexpr std::uint32_t kHardBreak = 1u << 6;
		constexpr std::uint32_t kEmphasisMask = kBold | kItalic | kStrike | kUnderline;
	}

	struct Span
	{
		std::string text;
		std::uint32_t style = style::kNone;
		std::string href;
		bool operator==(const Span &) const = default;
	};

	enum class BlockKind
	{
		Paragraph,
		Heading,
		CodeBlock,
		Rule,
		Raw
	};

	enum class ListKind
	{
		None,
		Bullet,
		Ordered
	};
	enum class TaskState
	{
		None,
		Unchecked,
		Checked
	};

	struct Block
	{
		BlockKind kind = BlockKind::Paragraph;
		int headingLevel = 0;
		ListKind list = ListKind::None;
		TaskState task = TaskState::None;
		int listStart = 1;
		int indent = 0;
		int quoteDepth = 0;
		std::string info;
		std::string text;
		std::vector<Span> spans;
		bool isListItem() const { return list != ListKind::None; }
		bool operator==(const Block &) const = default;
	};

	struct Document
	{
		std::vector<Block> blocks;
		bool operator==(const Document &) const = default;
	};

	std::string plainText(const Block &block);
}
