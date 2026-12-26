#include "editor/EditorController.h"
#include "base/Text.h"
#include "markdown/MarkdownParser.h"
#include "markdown/MarkdownSerializer.h"
#include <algorithm>
#include <cctype>
#include <iterator>

namespace sn::editor
{
	using markdown::BlockKind;
	using markdown::ListKind;
	using markdown::TaskState;
	namespace md = markdown;

	namespace
	{
		constexpr std::uint32_t kInlineStyles = md::style::kEmphasisMask | md::style::kCode;
		constexpr int kMaxListLevel = 8;

		BlockInfo paragraphLike(const BlockInfo &from)
		{
			BlockInfo info;
			info.quoteDepth = from.quoteDepth;
			info.indent = from.depth();
			return info;
		}

		void leaveList(BlockInfo &info, int indent)
		{
			info.list = ListKind::None;
			info.task = TaskState::None;
			info.listLevel = 0;
			info.listStart = 1;
			info.indent = indent;
		}

		bool isRuleText(std::u32string_view text)
		{
			return text.size() >= 3 && (text[0] == U'-' || text[0] == U'*' || text[0] == U'_') && text.find_first_not_of(text[0]) == std::u32string_view::npos;
		}

		// language of a typed code fence
		std::optional<std::string> fenceLanguage(std::u32string_view text)
		{
			if (!text.starts_with(U"```"))
			{
				return std::nullopt;
			}
			const std::string language = text::trimmed(text::toUtf8(text.substr(3)));
			if (language.find_first_of("` \t") != std::string::npos)
			{
				return std::nullopt;
			}
			return language;
		}

		bool hasScheme(std::string_view url)
		{
			const std::size_t colon = url.find(':');
			if (colon == std::string_view::npos || colon == 0 || !std::isalpha(static_cast<unsigned char>(url[0])))
			{
				return false;
			}
			return std::all_of(url.begin(), url.begin() + static_cast<std::ptrdiff_t>(colon), [](char ch) { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '+' || ch == '.' || ch == '-'; });
		}

		std::string completeUrl(std::string url)
		{
			const bool relative = url.starts_with('#') || url.starts_with('/') || url.starts_with('.') || text::toLower(url).ends_with(".md");
			if (hasScheme(url) || relative)
			{
				return url;
			}
			const bool mail = url.find('@') != std::string::npos && url.find('/') == std::string::npos;
			return (mail ? "mailto:" : "https://") + url;
		}

		std::u32string withoutCarriageReturns(std::string_view utf8)
		{
			std::u32string result = text::toUtf32(utf8);
			std::size_t kept = 0;
			for (std::size_t i = 0; i < result.size(); ++i)
			{
				if (result[i] == U'\r' && i + 1 < result.size() && result[i + 1] == U'\n')
				{
					continue;
				}
				const char32_t ch = result[i];
				result[kept++] = ch == U'\r' || ch == 0x2028 || ch == 0x2029 ? U'\n' : ch;
			}
			result.resize(kept);
			return result;
		}
	}

	// one undo step, reports the change when it ends
	class EditorController::Edit
	{
		public:
			explicit Edit(EditorController &editor, bool typing = false, bool newStep = false): m_editor(editor), m_typing(typing), m_newStep(newStep) { m_editor.m_document.begin(m_editor.m_selection); }

			~Edit()
			{
				const bool changed = m_editor.m_document.end(m_editor.m_selection, m_typing, m_newStep);
				m_editor.m_wordCount.reset();
				m_editor.updateState();
				if (changed)
				{
					m_editor.contentModified.emit();
				}
				m_editor.selectionChanged.emit();
			}

			Edit(const Edit &) = delete;
			Edit &operator=(const Edit &) = delete;

		private:
			EditorController &m_editor;
			bool m_typing = false;
			bool m_newStep = false;
	};

	void EditorController::load(TextDocument::Blocks blocks, bool plainText)
	{
		m_plainText = plainText;
		m_document.reset(std::move(blocks));
		m_selection = {};
		m_pendingStyle.reset();
		m_wordCount.reset();
		updateState();
		loaded.emit();
		selectionChanged.emit();
	}

	void EditorController::loadMarkdown(std::string_view markdown)
	{
		load(blocksFromMarkdown(m_document, md::parse(markdown)), false);
	}

	std::string EditorController::toMarkdown() const
	{
		return md::serialize(markdownFromBlocks(m_document, m_document.blocks()));
	}

	void EditorController::loadPlainText(std::string_view text)
	{
		load(blocksFromPlainText(text::toUtf32(text)), true);
	}

	std::string EditorController::toPlainText() const
	{
		return text::toUtf8(m_document.text(0, m_document.length()));
	}

	std::string EditorController::text() const
	{
		return m_plainText ? toPlainText() : toMarkdown();
	}

	int EditorController::selectionStart() const
	{
		return std::min(m_selection.cursor, m_selection.anchor);
	}

	int EditorController::selectionEnd() const
	{
		return std::max(m_selection.cursor, m_selection.anchor);
	}

	std::string EditorController::selectedText() const
	{
		return text::toUtf8(m_document.text(selectionStart(), selectionEnd()));
	}

	md::Document EditorController::selectedContent() const
	{
		const int from = selectionStart();
		const int to = selectionEnd();
		TextDocument::Blocks blocks;
		const auto [first, last] = selectedBlocks();
		for (int index = first; index <= last; ++index)
		{
			const int start = m_document.blockStart(index);
			const int begin = std::max(0, from - start);
			const int end = std::min(to - start, m_document.block(index).length());
			TextBlock block = m_document.block(index);
			block.text = block.text.substr(static_cast<std::size_t>(begin), static_cast<std::size_t>(end - begin));
			block.formats = std::vector<CharFormat>(block.formats.begin() + begin, block.formats.begin() + end);
			blocks.push_back(std::move(block));
		}
		if (blocks.size() == 1 && blocks[0].length() < m_document.block(first).length())
		{
			// a part of a line is only text
			blocks[0].info = {};
		}
		return markdownFromBlocks(m_document, blocks);
	}

	void EditorController::select(int anchor, int cursor)
	{
		const Selection next{std::clamp(cursor, 0, m_document.length()), std::clamp(anchor, 0, m_document.length())};
		if (next == m_selection)
		{
			return;
		}
		m_selection = next;
		m_pendingStyle.reset();
		updateState();
		selectionChanged.emit();
	}

	void EditorController::setCursor(int position, bool keepAnchor)
	{
		select(keepAnchor ? m_selection.anchor : position, position);
	}

	void EditorController::selectAll()
	{
		select(0, m_document.length());
	}

	void EditorController::selectWordAt(int position)
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		const std::u32string &line = m_document.block(index).text;
		int from = std::min(position - start, static_cast<int>(line.size()));
		int to = from;
		const auto inWord = [&](int offset) { return text::isLetterOrNumber(line[static_cast<std::size_t>(offset)]) || text::extendsCharacter(line[static_cast<std::size_t>(offset)]) || line[static_cast<std::size_t>(offset)] == U'_'; };
		while (from > 0 && inWord(from - 1))
		{
			--from;
		}
		while (to < static_cast<int>(line.size()) && inWord(to))
		{
			++to;
		}
		if (from == to)
		{
			to = nextCharacter(line, from);
		}
		select(start + from, start + to);
	}

	void EditorController::selectBlockAt(int position)
	{
		const int index = m_document.blockIndex(position);
		select(m_document.blockStart(index), m_document.blockEnd(index));
	}

	int EditorController::characterLeft(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		return position == start ? std::max(0, position - 1) : start + previousCharacter(m_document.block(index).text, position - start);
	}

	int EditorController::characterRight(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		return position == m_document.blockEnd(index) ? std::min(m_document.length(), position + 1) : start + nextCharacter(m_document.block(index).text, position - start);
	}

	int EditorController::wordLeft(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		return position == start ? std::max(0, position - 1) : start + previousWord(m_document.block(index).text, position - start);
	}

	int EditorController::wordRight(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		return position == m_document.blockEnd(index) ? std::min(m_document.length(), position + 1) : start + nextWord(m_document.block(index).text, position - start);
	}

	const BlockInfo &EditorController::currentInfo() const
	{
		return m_document.block(m_document.blockIndex(hasSelection() ? selectionStart() : m_selection.cursor)).info;
	}

	std::pair<int, int> EditorController::selectedBlocks() const
	{
		return {m_document.blockIndex(selectionStart()), m_document.blockIndex(selectionEnd())};
	}

	int EditorController::headingLevel() const
	{
		return currentInfo().kind == BlockKind::Heading ? currentInfo().headingLevel : 0;
	}

	EditorController::ListType EditorController::listType() const
	{
		switch (currentInfo().list)
		{
			case ListKind::Bullet:
				return currentInfo().task != TaskState::None ? ListType::CheckList : ListType::BulletList;
			case ListKind::Ordered:
				return ListType::NumberedList;
			default:
				return ListType::NoList;
		}
	}

	void EditorController::updateState()
	{
		const int position = hasSelection() ? selectionStart() + 1 : m_selection.cursor;
		const int index = m_document.blockIndex(position);
		const int offset = position - m_document.blockStart(index);
		const TextBlock &block = m_document.block(index);
		CharFormat format;
		if (!block.formats.empty())
		{
			format = block.formats[static_cast<std::size_t>(std::max(0, offset - 1))];
		}
		m_currentStyle = m_pendingStyle ? (format.style & ~kInlineStyles) | *m_pendingStyle : format.style;
		m_currentLink = m_document.href(format.link);
	}

	int EditorController::wordCount() const
	{
		if (!m_wordCount)
		{
			int words = 0;
			for (const TextBlock &block : m_document.blocks())
			{
				bool inWord = false;
				for (const char32_t ch : block.text)
				{
					const bool letter = text::isLetterOrNumber(ch);
					words += letter && !inWord ? 1 : 0;
					inWord = letter || (inWord && (ch == U'\'' || ch == 0x2019 || text::extendsCharacter(ch)));
				}
			}
			m_wordCount = words;
		}
		return *m_wordCount;
	}

	CharFormat EditorController::typingFormat() const
	{
		const int index = m_document.blockIndex(m_selection.cursor);
		const auto offset = static_cast<std::size_t>(m_selection.cursor - m_document.blockStart(index));
		const TextBlock &block = m_document.block(index);
		if (block.info.isCode() || m_plainText)
		{
			return {};
		}
		CharFormat format;
		if (!block.formats.empty())
		{
			format = block.formats[offset > 0 ? offset - 1 : 0];
		}
		// text typed next to a link does not belong to it
		if (offset == 0 || offset == block.formats.size() || block.formats[offset].link != format.link)
		{
			format.link = 0;
		}
		format.style &= ~md::style::kHardBreak;
		if (m_pendingStyle)
		{
			format.style = (format.style & ~kInlineStyles) | *m_pendingStyle;
		}
		return format;
	}

	void EditorController::setPending(std::uint32_t style)
	{
		m_pendingStyle = style;
		updateState();
		selectionChanged.emit();
	}

	void EditorController::insertText(std::u32string_view text, bool typing, bool newStep)
	{
		const Edit edit(*this, typing && !hasSelection(), newStep);
		const CharFormat format = typingFormat();
		if (hasSelection())
		{
			removeSelection();
		}
		const bool code = m_document.block(m_document.blockIndex(m_selection.cursor)).info.isCode();
		int position = m_selection.cursor;
		std::size_t from = 0;
		while (true)
		{
			const std::size_t to = code ? std::u32string_view::npos : text.find(U'\n', from);
			const std::u32string_view line = text.substr(from, to == std::u32string_view::npos ? to : to - from);
			m_document.insert(position, line, format);
			position += static_cast<int>(line.size());
			if (to == std::u32string_view::npos)
			{
				break;
			}
			BlockInfo info = m_document.block(m_document.blockIndex(position)).info;
			if (info.kind == BlockKind::Heading || info.kind == BlockKind::Rule)
			{
				info = paragraphLike(info);
			}
			m_document.split(position, info);
			++position;
			from = to + 1;
		}
		m_selection = {position, position};
		m_pendingStyle.reset();
	}

	void EditorController::typeText(std::string_view utf8)
	{
		const std::u32string text = withoutCarriageReturns(utf8);
		if (text.empty())
		{
			return;
		}
		// a new word starts a new undo step
		const int before = m_selection.cursor;
		const std::u32string previous = before > 0 ? m_document.text(before - 1, before) : std::u32string();
		const bool newWord = !previous.empty() && text::isSpace(previous[0]) && !text::isSpace(text[0]);
		insertText(text, true, newWord);
		if (text == U" ")
		{
			tryMarkdownShortcut();
		}
	}

	void EditorController::pasteText(std::string_view text)
	{
		if (!text.empty())
		{
			insertText(withoutCarriageReturns(text), false);
		}
	}

	void EditorController::pasteContent(const md::Document &content)
	{
		TextDocument::Blocks pasted = blocksFromMarkdown(m_document, content);
		if (pasted.empty())
		{
			return;
		}
		if (m_plainText || currentInfo().isCode())
		{
			TextDocument plain;
			plain.reset(std::move(pasted));
			pasteText(text::toUtf8(plain.text(0, plain.length())));
			return;
		}
		const Edit edit(*this);
		if (hasSelection())
		{
			removeSelection();
		}
		const int index = m_document.blockIndex(m_selection.cursor);
		const auto offset = static_cast<std::ptrdiff_t>(m_selection.cursor - m_document.blockStart(index));
		const TextBlock current = m_document.block(index);
		TextBlock tail = current;
		tail.text.erase(0, static_cast<std::size_t>(offset));
		tail.formats.erase(tail.formats.begin(), tail.formats.begin() + offset);

		TextDocument::Blocks blocks;
		const bool intoEmptyLine = current.text.empty() && current.info.kind == BlockKind::Paragraph && !current.info.isListItem();
		if (intoEmptyLine)
		{
			pasted.front().info.quoteDepth = std::max(pasted.front().info.quoteDepth, current.info.quoteDepth);
		}
		else
		{
			TextBlock head = current;
			head.text.resize(static_cast<std::size_t>(offset));
			head.formats.resize(static_cast<std::size_t>(offset));
			if (pasted.front().info.isText())
			{
				head.text += pasted.front().text;
				head.formats.insert(head.formats.end(), pasted.front().formats.begin(), pasted.front().formats.end());
				pasted.erase(pasted.begin());
			}
			blocks.push_back(std::move(head));
		}
		std::move(pasted.begin(), pasted.end(), std::back_inserter(blocks));
		if (!tail.text.empty() && !blocks.back().info.isText())
		{
			TextBlock rest;
			rest.info = paragraphLike(current.info);
			blocks.push_back(std::move(rest));
		}
		int position = m_document.blockStart(index);
		for (const TextBlock &block : blocks)
		{
			position += block.length() + 1;
		}
		blocks.back().text += tail.text;
		blocks.back().formats.insert(blocks.back().formats.end(), tail.formats.begin(), tail.formats.end());
		m_document.replaceBlocks(index, 1, std::move(blocks));
		m_selection = {position - 1, position - 1};
		m_pendingStyle.reset();
	}

	void EditorController::removeSelection()
	{
		if (!hasSelection())
		{
			return;
		}
		const Edit edit(*this);
		const int from = selectionStart();
		m_document.remove(from, selectionEnd());
		m_selection = {from, from};
		m_pendingStyle.reset();
	}

	void EditorController::undo()
	{
		if (m_document.undo(&m_selection))
		{
			m_pendingStyle.reset();
			m_wordCount.reset();
			updateState();
			contentModified.emit();
			selectionChanged.emit();
		}
	}

	void EditorController::redo()
	{
		if (m_document.redo(&m_selection))
		{
			m_pendingStyle.reset();
			m_wordCount.reset();
			updateState();
			contentModified.emit();
			selectionChanged.emit();
		}
	}

	void EditorController::modifyBlocks(const std::function<void(BlockInfo &)> &change)
	{
		const Edit edit(*this);
		const auto [first, last] = selectedBlocks();
		for (int index = first; index <= last; ++index)
		{
			BlockInfo info = m_document.block(index).info;
			change(info);
			m_document.setInfo(index, info);
		}
	}

	void EditorController::toggleStyle(std::uint32_t style)
	{
		if (m_plainText || currentInfo().isCode())
		{
			return;
		}
		if (!hasSelection())
		{
			setPending(m_pendingStyle.value_or(m_currentStyle & kInlineStyles) ^ style);
			return;
		}
		bool everywhere = true;
		const int from = selectionStart();
		const int to = selectionEnd();
		const auto applies = [&](const BlockInfo &info) { return info.isText() && !(style == md::style::kBold && info.kind == BlockKind::Heading); };
		const auto [first, last] = selectedBlocks();
		for (int index = first; index <= last; ++index)
		{
			const TextBlock &block = m_document.block(index);
			const int start = m_document.blockStart(index);
			for (int offset = std::max(0, from - start); applies(block.info) && offset < std::min(to - start, block.length()); ++offset)
			{
				everywhere = everywhere && (block.formats[static_cast<std::size_t>(offset)].style & style);
			}
		}
		const Edit edit(*this);
		m_document.changeFormat(from, to,
			[&](const BlockInfo &info, CharFormat &format)
			{
				if (applies(info))
				{
					format.style = everywhere ? format.style & ~style : format.style | style;
				}
			}
		);
	}

	void EditorController::clearFormatting()
	{
		if (m_plainText)
		{
			return;
		}
		if (!hasSelection())
		{
			setPending(md::style::kNone);
			return;
		}
		const Edit edit(*this);
		m_document.changeFormat(selectionStart(), selectionEnd(), [](const BlockInfo &, CharFormat &format) { format = {}; });
	}

	void EditorController::setHeading(int level)
	{
		if (m_plainText)
		{
			return;
		}
		const auto [first, last] = selectedBlocks();
		bool same = level > 0;
		for (int index = first; index <= last; ++index)
		{
			const BlockInfo &info = m_document.block(index).info;
			same = same && info.kind == BlockKind::Heading && info.headingLevel == level;
		}
		modifyBlocks(
			[&](BlockInfo &info)
			{
				if (!info.isText())
				{
					return;
				}
				const bool heading = level > 0 && !same;
				info.kind = heading ? BlockKind::Heading : BlockKind::Paragraph;
				info.headingLevel = heading ? std::clamp(level, 1, 6) : 0;
			}
		);
	}

	void EditorController::toggleList(ListType type)
	{
		if (m_plainText)
		{
			return;
		}
		const auto matches = [&](const BlockInfo &info)
		{
			switch (type)
			{
				case ListType::BulletList:
					return info.list == ListKind::Bullet && info.task == TaskState::None;
				case ListType::NumberedList:
					return info.list == ListKind::Ordered;
				case ListType::CheckList:
					return info.task != TaskState::None;
				default:
					return false;
			}
		};
		const auto [first, last] = selectedBlocks();
		bool same = true;
		for (int index = first; index <= last; ++index)
		{
			const BlockInfo &info = m_document.block(index).info;
			same = same && (matches(info) || !info.isText());
		}
		modifyBlocks(
			[&](BlockInfo &info)
			{
				if (!info.isText())
				{
					return;
				}
				if (type == ListType::NoList || same)
				{
					if (info.isListItem())
					{
						leaveList(info, info.listLevel - 1);
					}
					return;
				}
				if (!info.isListItem())
				{
					info.listLevel = info.indent + 1;
					info.indent = 0;
				}
				info.list = type == ListType::NumberedList ? ListKind::Ordered : ListKind::Bullet;
				if (type != ListType::CheckList)
				{
					info.task = TaskState::None;
				}
				else if (info.task == TaskState::None)
				{
					info.task = TaskState::Unchecked;
				}
				info.kind = BlockKind::Paragraph;
				info.headingLevel = 0;
			}
		);
	}

	void EditorController::toggleQuote()
	{
		if (m_plainText)
		{
			return;
		}
		const auto [first, last] = selectedBlocks();
		bool quoted = true;
		for (int index = first; index <= last; ++index)
		{
			quoted = quoted && m_document.block(index).info.quoteDepth > 0;
		}
		modifyBlocks([&](BlockInfo &info) { info.quoteDepth = quoted ? 0 : std::max(1, info.quoteDepth); });
	}

	void EditorController::toggleCodeBlock()
	{
		if (m_plainText)
		{
			return;
		}
		const auto [first, last] = selectedBlocks();
		const BlockInfo &firstInfo = m_document.block(first).info;
		if (firstInfo.kind == BlockKind::CodeBlock)
		{
			modifyBlocks(
				[](BlockInfo &info)
				{
					if (info.kind == BlockKind::CodeBlock)
					{
						info.kind = BlockKind::Paragraph;
						info.codeInfo.clear();
					}
				}
			);
			return;
		}
		// the selected blocks become one code block
		const Edit edit(*this);
		TextBlock code;
		code.info = paragraphLike(firstInfo);
		code.info.kind = BlockKind::CodeBlock;
		code.text = m_document.text(m_document.blockStart(first), m_document.blockEnd(last));
		code.formats.resize(code.text.size());
		m_document.replaceBlocks(first, last - first + 1, {std::move(code)});
	}

	void EditorController::insertRule()
	{
		if (m_plainText)
		{
			return;
		}
		const Edit edit(*this);
		const int index = m_document.blockIndex(selectionEnd());
		const TextBlock &current = m_document.block(index);
		TextBlock rule;
		rule.info.kind = BlockKind::Rule;
		rule.info.quoteDepth = current.info.quoteDepth;
		const bool replace = current.text.empty() && current.info.kind == BlockKind::Paragraph && !current.info.isListItem();
		m_document.replaceBlocks(replace ? index : index + 1, replace ? 1 : 0, {std::move(rule), TextBlock{}});
		const int position = m_document.blockStart(replace ? index + 1 : index + 2);
		m_selection = {position, position};
	}

	std::optional<std::pair<int, int>> EditorController::linkRange(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		const std::vector<CharFormat> &formats = m_document.block(index).formats;
		const auto linkOf = [&](int offset) { return offset >= 0 && offset < static_cast<int>(formats.size()) ? formats[static_cast<std::size_t>(offset)].link : 0; };
		int offset = position - start;
		if (linkOf(offset) == 0)
		{
			--offset; // right behind a link
		}
		const int link = linkOf(offset);
		if (link == 0)
		{
			return std::nullopt;
		}
		int from = offset;
		int to = offset + 1;
		while (linkOf(from - 1) == link)
		{
			--from;
		}
		while (linkOf(to) == link)
		{
			++to;
		}
		return std::pair(start + from, start + to);
	}

	std::string EditorController::linkAt(int position) const
	{
		const int index = m_document.blockIndex(position);
		const int offset = position - m_document.blockStart(index);
		const TextBlock &block = m_document.block(index);
		return offset < block.length() ? m_document.href(block.formats[static_cast<std::size_t>(offset)].link) : std::string();
	}

	void EditorController::setLink(std::string_view rawUrl, std::string_view text)
	{
		const std::string trimmed = text::trimmed(rawUrl);
		if (m_plainText || trimmed.empty())
		{
			removeLink();
			return;
		}
		const int link = m_document.internLink(completeUrl(trimmed));
		std::optional<std::pair<int, int>> range = linkRange(m_selection.cursor);
		if (hasSelection())
		{
			range = {selectionStart(), selectionEnd()};
		}
		if (!range && currentInfo().isCode())
		{
			return;
		}
		const Edit edit(*this);
		if (!range)
		{
			const std::u32string label = text::toUtf32(text.empty() ? std::string_view(trimmed) : text);
			m_document.insert(m_selection.cursor, label, {m_currentStyle & md::style::kEmphasisMask, link});
			const int position = m_selection.cursor + static_cast<int>(label.size());
			m_selection = {position, position};
			return;
		}
		m_document.changeFormat(range->first, range->second,
			[&](const BlockInfo &info, CharFormat &format)
			{
				if (info.isText())
				{
					format.link = link;
				}
			}
		);
	}

	void EditorController::removeLink()
	{
		std::optional<std::pair<int, int>> range = linkRange(m_selection.cursor);
		if (hasSelection())
		{
			range = {selectionStart(), selectionEnd()};
		}
		if (m_plainText || !range)
		{
			return;
		}
		const Edit edit(*this);
		m_document.changeFormat(range->first, range->second, [](const BlockInfo &, CharFormat &format) { format.link = 0; });
	}

	void EditorController::indent()
	{
		if (m_plainText)
		{
			return;
		}
		modifyBlocks(
			[](BlockInfo &info)
			{
				if (info.isListItem())
				{
					info.listLevel = std::min(info.listLevel + 1, kMaxListLevel);
				}
			}
		);
	}

	void EditorController::outdent()
	{
		if (m_plainText)
		{
			return;
		}
		modifyBlocks(
			[](BlockInfo &info)
			{
				if (info.isListItem() && info.listLevel > 1)
				{
					--info.listLevel;
				}
				else if (info.isListItem())
				{
					leaveList(info, 0);
				}
			}
		);
	}

	void EditorController::insertTab(bool shift)
	{
		const auto [first, last] = selectedBlocks();
		bool anyList = false;
		for (int index = first; index <= last && !m_plainText; ++index)
		{
			anyList = anyList || m_document.block(index).info.isListItem();
		}
		if (anyList)
		{
			shift ? outdent() : indent();
		}
		else if (!shift)
		{
			insertText(U"\t", true);
		}
	}

	void EditorController::insertReturn(bool shift)
	{
		const Edit edit(*this);
		if (hasSelection())
		{
			removeSelection();
		}
		const int position = m_selection.cursor;
		const int index = m_document.blockIndex(position);
		const int start = m_document.blockStart(index);
		const TextBlock block = m_document.block(index);
		const BlockInfo &info = block.info;
		const bool atStart = position == start;
		const bool atEnd = position == start + block.length();
		const std::uint32_t emphasis = m_currentStyle & md::style::kEmphasisMask;
		const auto moveTo = [&](int target) { m_selection = {target, target}; };
		const auto replaceWith = [&](const BlockInfo &changed)
		{
			TextBlock empty;
			empty.info = changed;
			m_document.replaceBlocks(index, 1, {std::move(empty)});
			moveTo(start);
		};
		m_pendingStyle.reset();

		if (m_plainText)
		{
			m_document.split(position, info);
			moveTo(position + 1);
			return;
		}
		if (info.isCode())
		{
			if (!shift && atEnd && block.text.ends_with(U'\n'))
			{
				// return on an empty last line leaves the code block
				m_document.remove(position - 1, position);
				m_document.split(position - 1, paragraphLike(info));
				moveTo(position);
				return;
			}
			m_document.insert(position, U"\n", {});
			moveTo(position + 1);
			return;
		}
		if (shift && info.isText())
		{
			m_document.insert(position, U"\n", {});
			moveTo(position + 1);
			return;
		}
		if (info.kind == BlockKind::Paragraph && !info.isListItem() && atEnd)
		{
			if (const std::optional<std::string> language = fenceLanguage(block.text))
			{
				BlockInfo code = paragraphLike(info);
				code.kind = BlockKind::CodeBlock;
				code.codeInfo = *language;
				replaceWith(code);
				return;
			}
			if (isRuleText(block.text))
			{
				BlockInfo rule;
				rule.kind = BlockKind::Rule;
				rule.quoteDepth = info.quoteDepth;
				replaceWith(rule);
				m_document.split(start, paragraphLike(info));
				moveTo(start + 1);
				return;
			}
		}
		if (block.text.empty() && info.isListItem())
		{
			BlockInfo changed = info;
			if (info.listLevel > 1)
			{
				--changed.listLevel;
			}
			else
			{
				leaveList(changed, 0);
			}
			m_document.setInfo(index, changed);
			return;
		}
		if (block.text.empty() && info.kind == BlockKind::Paragraph && info.quoteDepth > 0)
		{
			BlockInfo changed = info;
			--changed.quoteDepth;
			m_document.setInfo(index, changed);
			return;
		}
		if (info.kind == BlockKind::Rule)
		{
			m_document.split(start + block.length(), paragraphLike(info));
			moveTo(start + block.length() + 1);
			return;
		}

		BlockInfo next = info;
		if (info.kind == BlockKind::Heading && !block.text.empty() && atStart)
		{
			// the heading moves down, an empty paragraph stays above it
			m_document.split(position, info);
			m_document.setInfo(index, paragraphLike(info));
			moveTo(position + 1);
			return;
		}
		if (info.isListItem())
		{
			next.kind = BlockKind::Paragraph;
			next.headingLevel = 0;
			next.task = info.task == TaskState::None ? TaskState::None : TaskState::Unchecked;
		}
		else if (info.kind == BlockKind::Heading && atEnd)
		{
			next = paragraphLike(info);
		}
		m_document.split(position, next);
		moveTo(position + 1);
		if (atEnd && emphasis != 0 && info.kind != BlockKind::Heading)
		{
			m_pendingStyle = emphasis; // writing goes on in the same style
		}
	}

	void EditorController::backspace(bool word)
	{
		if (hasSelection())
		{
			removeSelection();
			return;
		}
		const int position = m_selection.cursor;
		const int index = m_document.blockIndex(position);
		const BlockInfo info = m_document.block(index).info;
		if (!m_plainText && position == m_document.blockStart(index))
		{
			// the formatting of a line goes first
			BlockInfo changed = info;
			if (info.isListItem())
			{
				leaveList(changed, info.listLevel - 1);
			}
			else if (info.kind != BlockKind::Paragraph)
			{
				changed.kind = BlockKind::Paragraph;
				changed.headingLevel = 0;
				changed.codeInfo.clear();
			}
			else if (info.quoteDepth > 0)
			{
				--changed.quoteDepth;
			}
			else if (info.indent > 0)
			{
				--changed.indent;
			}
			const Edit edit(*this);
			if (changed != info)
			{
				m_document.setInfo(index, changed);
				return;
			}
			if (index > 0 && m_document.block(index - 1).info.kind == BlockKind::Rule && m_document.block(index - 1).text.empty())
			{
				// an empty line behind a separator goes with it
				const bool dropLine = m_document.block(index).text.empty() && index > 1 && index + 1 == m_document.blockCount();
				m_document.replaceBlocks(index - 1, dropLine ? 2 : 1, {});
				const int target = dropLine ? m_document.blockEnd(index - 2) : m_document.blockStart(index - 1);
				m_selection = {target, target};
				return;
			}
		}
		const int from = word ? wordLeft(position) : characterLeft(position);
		if (from == position)
		{
			return;
		}
		const std::optional<std::uint32_t> style = m_currentStyle & kInlineStyles;
		{
			const Edit edit(*this, !word);
			m_document.remove(from, position);
			m_selection = {from, from};
			m_pendingStyle.reset();
		}
		if (m_document.block(m_document.blockIndex(from)).text.empty() && *style != 0)
		{
			m_pendingStyle = style;
			updateState();
		}
	}

	void EditorController::deleteForward(bool word)
	{
		if (hasSelection())
		{
			removeSelection();
			return;
		}
		const int position = m_selection.cursor;
		const int to = word ? wordRight(position) : characterRight(position);
		if (to == position)
		{
			return;
		}
		const Edit edit(*this);
		m_document.remove(position, to);
	}

	bool EditorController::isTaskItemAt(int position) const
	{
		return !m_plainText && m_document.block(m_document.blockIndex(position)).info.task != TaskState::None;
	}

	bool EditorController::toggleTaskAt(int position)
	{
		if (!isTaskItemAt(position))
		{
			return false;
		}
		const Edit edit(*this);
		const int index = m_document.blockIndex(position);
		BlockInfo info = m_document.block(index).info;
		info.task = info.task == TaskState::Checked ? TaskState::Unchecked : TaskState::Checked;
		m_document.setInfo(index, info);
		return true;
	}

	bool EditorController::tryMarkdownShortcut()
	{
		const int index = m_document.blockIndex(m_selection.cursor);
		const int start = m_document.blockStart(index);
		const TextBlock &block = m_document.block(index);
		const int length = m_selection.cursor - start - 1;
		if (m_plainText || block.info.kind != BlockKind::Paragraph || length < 1 || length > 6)
		{
			return false;
		}
		const std::string prefix = text::toUtf8(block.text.substr(0, static_cast<std::size_t>(length)));
		const bool plain = !block.info.isListItem();
		BlockInfo changed = block.info;
		const auto startList = [&](ListKind kind)
		{
			if (plain)
			{
				changed.listLevel = block.info.indent + 1;
				changed.indent = 0;
			}
			changed.list = kind;
		};
		const std::string digits = prefix.substr(0, prefix.size() - 1);
		const bool number = !digits.empty() && digits.size() <= 4 && digits.find_first_not_of("0123456789") == std::string::npos && (prefix.back() == '.' || prefix.back() == ')');
		if (plain && prefix.find_first_not_of('#') == std::string::npos)
		{
			changed.kind = BlockKind::Heading;
			changed.headingLevel = length;
		}
		else if (plain && (prefix == "-" || prefix == "*" || prefix == "+"))
		{
			startList(ListKind::Bullet);
		}
		else if (plain && number)
		{
			startList(ListKind::Ordered);
			changed.listStart = std::stoi(digits);
		}
		else if (prefix == "[]" || prefix == "[ ]" || prefix == "[x]" || prefix == "[X]")
		{
			startList(ListKind::Bullet);
			changed.task = prefix == "[x]" || prefix == "[X]" ? TaskState::Checked : TaskState::Unchecked;
		}
		else if (prefix == ">")
		{
			++changed.quoteDepth;
		}
		else
		{
			return false;
		}
		const Edit edit(*this);
		m_document.remove(start, m_selection.cursor);
		m_document.setInfo(index, changed);
		m_selection = {start, start};
		return true;
	}
}
