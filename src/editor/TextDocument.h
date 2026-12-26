#pragma once
#include "markdown/MarkdownDocument.h"
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace sn::editor
{
	// semantics of a single block
	struct BlockInfo
	{
		markdown::BlockKind kind = markdown::BlockKind::Paragraph;
		int headingLevel = 0;
		markdown::ListKind list = markdown::ListKind::None;
		markdown::TaskState task = markdown::TaskState::None;
		int listLevel = 0; // list items: 1-based level
		int indent = 0; // other blocks inside list items
		int listStart = 1;
		int quoteDepth = 0;
		std::string codeInfo;
		bool operator==(const BlockInfo &) const = default;
		bool isListItem() const { return list != markdown::ListKind::None; }
		bool isText() const { return kind == markdown::BlockKind::Paragraph || kind == markdown::BlockKind::Heading; }
		bool isCode() const { return kind == markdown::BlockKind::CodeBlock || kind == markdown::BlockKind::Raw; }
		int depth() const { return isListItem() ? listLevel : indent; }
	};

	struct CharFormat
	{
		std::uint32_t style = markdown::style::kNone;
		int link = 0; // number of a link in the document, 0 without a link
		bool operator==(const CharFormat &) const = default;
	};

	struct TextBlock
	{
		BlockInfo info;
		std::u32string text; // line breaks inside the block are \n
		std::vector<CharFormat> formats; // one for every character
		std::uint64_t id = 0; // changes with the content
		int length() const { return static_cast<int>(text.size()); }
		bool sameContent(const TextBlock &other) const { return info == other.info && text == other.text && formats == other.formats; }
	};

	struct Selection
	{
		int cursor = 0;
		int anchor = 0;
		bool operator==(const Selection &) const = default;
	};

	/**
	  blocks of formatted text with undo history
	  a position counts characters from the start, every block end counts as one
	 */
	class TextDocument
	{
		public:
			using Blocks = std::vector<TextBlock>;
			TextDocument();
			const Blocks &blocks() const { return m_blocks; }
			const TextBlock &block(int index) const { return m_blocks[static_cast<std::size_t>(index)]; }
			int blockCount() const { return static_cast<int>(m_blocks.size()); }
			int length() const;
			int blockIndex(int position) const;
			int blockStart(int index) const;
			int blockEnd(int index) const { return blockStart(index) + block(index).length(); }
			std::u32string text(int from, int to) const;
			int internLink(const std::string &href);
			const std::string &href(int link) const { return m_links[static_cast<std::size_t>(link)]; }
			// replaces everything and forgets the history
			void reset(Blocks blocks);

			// all changes happen between begin and end, one pair is one undo step
			void begin(const Selection &before);
			// returns true when something changed, typing goes on in the previous step unless a new one is wanted
			bool end(const Selection &after, bool typing = false, bool newStep = false);
			void replaceBlocks(int first, int count, Blocks blocks);
			void setInfo(int index, const BlockInfo &info);
			void insert(int position, std::u32string_view text, const CharFormat &format);
			void remove(int from, int to);
			void split(int position, const BlockInfo &second);
			void changeFormat(int from, int to, const std::function<void(const BlockInfo &, CharFormat &)> &change);
			bool canUndo() const { return !m_undo.empty(); }
			bool canRedo() const { return !m_redo.empty(); }
			bool undo(Selection *selection);
			bool redo(Selection *selection);

		private:
			struct Change
			{
				int first = 0;
				Blocks before;
				Blocks after;
			};

			struct Step
			{
				std::vector<Change> changes;
				Selection before;
				Selection after;
				bool typing = false;
			};

			void swapBlocks(int first, std::size_t count, const Blocks &blocks);
			const std::vector<int> &starts() const;
			Blocks m_blocks;
			std::vector<std::string> m_links{std::string()};
			mutable std::vector<int> m_starts;
			std::vector<Step> m_undo;
			std::vector<Step> m_redo;
			Step m_current;
			int m_depth = 0;
	};

	// drops formats the block kind cannot have
	void normalizeFormats(TextBlock &block);
	TextDocument::Blocks blocksFromMarkdown(TextDocument &document, const markdown::Document &markdown);
	markdown::Document markdownFromBlocks(const TextDocument &document, const TextDocument::Blocks &blocks);
	TextDocument::Blocks blocksFromPlainText(std::u32string_view text);

	// position of the neighbouring visible character inside a text
	int nextCharacter(std::u32string_view text, int offset);
	int previousCharacter(std::u32string_view text, int offset);
	int nextWord(std::u32string_view text, int offset);
	int previousWord(std::u32string_view text, int offset);
}
