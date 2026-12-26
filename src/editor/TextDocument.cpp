#include "editor/TextDocument.h"
#include "base/Text.h"
#include <algorithm>
#include <iterator>

namespace sn::editor
{
	using markdown::BlockKind;
	namespace md = markdown;

	namespace
	{
		constexpr std::size_t kMaxUndoSteps = 1000;

		std::uint64_t nextId()
		{
			static std::uint64_t id = 0;
			return ++id;
		}

		void appendText(TextBlock &block, std::u32string_view text, const CharFormat &format)
		{
			block.text += text;
			block.formats.insert(block.formats.end(), text.size(), format);
		}

		// the part of a block between two offsets
		TextBlock slice(const TextBlock &block, int from, int to)
		{
			TextBlock result;
			result.info = block.info;
			result.text = block.text.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
			result.formats.assign(block.formats.begin() + from, block.formats.begin() + to);
			return result;
		}
	}

	TextDocument::TextDocument()
	{
		reset({});
	}

	void TextDocument::reset(Blocks blocks)
	{
		if (blocks.empty())
		{
			blocks.emplace_back();
		}
		for (TextBlock &block : blocks)
		{
			block.id = nextId();
		}
		m_blocks = std::move(blocks);
		m_starts.clear();
		m_undo.clear();
		m_redo.clear();
		m_current = {};
	}

	const std::vector<int> &TextDocument::starts() const
	{
		if (m_starts.empty())
		{
			int position = 0;
			for (const TextBlock &block : m_blocks)
			{
				m_starts.push_back(position);
				position += block.length() + 1;
			}
		}
		return m_starts;
	}

	int TextDocument::length() const
	{
		return starts().back() + m_blocks.back().length();
	}

	int TextDocument::blockIndex(int position) const
	{
		const std::vector<int> &all = starts();
		const auto after = std::upper_bound(all.begin(), all.end(), std::max(0, position));
		return static_cast<int>(std::distance(all.begin(), after)) - 1;
	}

	int TextDocument::blockStart(int index) const
	{
		return starts()[static_cast<std::size_t>(index)];
	}

	std::u32string TextDocument::text(int from, int to) const
	{
		std::u32string result;
		for (int index = blockIndex(from); index < blockCount() && blockStart(index) <= to; ++index)
		{
			const int start = blockStart(index);
			const int begin = std::max(from - start, 0);
			const int end = std::min(to - start, block(index).length());
			if (start > from)
			{
				result += U'\n';
			}
			result += block(index).text.substr(static_cast<std::size_t>(begin), static_cast<std::size_t>(end - begin));
		}
		return result;
	}

	int TextDocument::internLink(const std::string &href)
	{
		if (href.empty())
		{
			return 0;
		}
		const auto known = std::find(m_links.begin(), m_links.end(), href);
		if (known == m_links.end())
		{
			m_links.push_back(href);
			return static_cast<int>(m_links.size()) - 1;
		}
		return static_cast<int>(std::distance(m_links.begin(), known));
	}

	void TextDocument::begin(const Selection &before)
	{
		if (m_depth++ == 0)
		{
			m_current = {};
			m_current.before = before;
		}
	}

	bool TextDocument::end(const Selection &after, bool typing, bool newStep)
	{
		if (--m_depth > 0 || m_current.changes.empty())
		{
			return false;
		}
		m_current.after = after;
		m_current.typing = typing && m_current.changes.size() == 1 && m_current.changes[0].before.size() == 1 && m_current.changes[0].after.size() == 1;
		m_redo.clear();
		const bool joined = m_current.typing && !newStep && !m_undo.empty() && m_undo.back().typing && m_undo.back().after == m_current.before && m_undo.back().changes[0].first == m_current.changes[0].first;
		if (joined)
		{
			m_undo.back().changes[0].after = std::move(m_current.changes[0].after);
			m_undo.back().after = after;
		}
		else
		{
			m_undo.push_back(std::move(m_current));
			if (m_undo.size() > kMaxUndoSteps)
			{
				m_undo.erase(m_undo.begin());
			}
		}
		m_current = {};
		return true;
	}

	void TextDocument::swapBlocks(int first, std::size_t count, const Blocks &blocks)
	{
		const auto from = m_blocks.begin() + first;
		if (count == blocks.size())
		{
			std::copy(blocks.begin(), blocks.end(), from);
		}
		else
		{
			const auto at = m_blocks.erase(from, from + static_cast<std::ptrdiff_t>(count));
			m_blocks.insert(at, blocks.begin(), blocks.end());
		}
		m_starts.clear();
	}

	void TextDocument::replaceBlocks(int first, int count, Blocks blocks)
	{
		for (TextBlock &block : blocks)
		{
			normalizeFormats(block);
			block.id = nextId();
		}
		const auto from = m_blocks.begin() + first;
		const bool same = static_cast<std::size_t>(count) == blocks.size() && std::equal(blocks.begin(), blocks.end(), from, [](const TextBlock &a, const TextBlock &b) { return a.sameContent(b); });
		if (same)
		{
			return;
		}
		Change change;
		change.first = first;
		change.before.assign(from, from + count);
		change.after = blocks;
		swapBlocks(first, static_cast<std::size_t>(count), blocks);
		m_current.changes.push_back(std::move(change));
	}

	void TextDocument::setInfo(int index, const BlockInfo &info)
	{
		TextBlock changed = block(index);
		changed.info = info;
		replaceBlocks(index, 1, {std::move(changed)});
	}

	void TextDocument::insert(int position, std::u32string_view text, const CharFormat &format)
	{
		const int index = blockIndex(position);
		const int offset = position - blockStart(index);
		TextBlock changed = block(index);
		changed.text.insert(static_cast<std::size_t>(offset), text);
		changed.formats.insert(changed.formats.begin() + offset, text.size(), format);
		replaceBlocks(index, 1, {std::move(changed)});
	}

	void TextDocument::remove(int from, int to)
	{
		if (from >= to)
		{
			return;
		}
		const int first = blockIndex(from);
		const int last = blockIndex(to);
		TextBlock merged = slice(block(first), 0, from - blockStart(first));
		const TextBlock tail = slice(block(last), to - blockStart(last), block(last).length());
		const bool plainStart = merged.info.kind == BlockKind::Paragraph && !merged.info.isListItem() && merged.info.quoteDepth == 0;
		if (first != last && merged.text.empty() && (plainStart || merged.info.kind == BlockKind::Rule))
		{
			// an empty line gives way to the block behind it
			merged.info = tail.info;
		}
		merged.text += tail.text;
		merged.formats.insert(merged.formats.end(), tail.formats.begin(), tail.formats.end());
		replaceBlocks(first, last - first + 1, {std::move(merged)});
	}

	void TextDocument::split(int position, const BlockInfo &second)
	{
		const int index = blockIndex(position);
		const int offset = position - blockStart(index);
		TextBlock head = slice(block(index), 0, offset);
		TextBlock tail = slice(block(index), offset, block(index).length());
		tail.info = second;
		replaceBlocks(index, 1, {std::move(head), std::move(tail)});
	}

	void TextDocument::changeFormat(int from, int to, const std::function<void(const BlockInfo &, CharFormat &)> &change)
	{
		const int first = blockIndex(from);
		const int last = blockIndex(to);
		for (int index = first; index <= last; ++index)
		{
			const int start = blockStart(index);
			TextBlock changed = block(index);
			const int end = std::min(to - start, changed.length());
			for (int offset = std::max(0, from - start); offset < end; ++offset)
			{
				change(changed.info, changed.formats[static_cast<std::size_t>(offset)]);
			}
			replaceBlocks(index, 1, {std::move(changed)});
		}
	}

	bool TextDocument::undo(Selection *selection)
	{
		if (m_undo.empty())
		{
			return false;
		}
		Step step = std::move(m_undo.back());
		m_undo.pop_back();
		for (auto change = step.changes.rbegin(); change != step.changes.rend(); ++change)
		{
			swapBlocks(change->first, change->after.size(), change->before);
		}
		*selection = step.before;
		step.typing = false;
		m_redo.push_back(std::move(step));
		return true;
	}

	bool TextDocument::redo(Selection *selection)
	{
		if (m_redo.empty())
		{
			return false;
		}
		Step step = std::move(m_redo.back());
		m_redo.pop_back();
		for (const Change &change : step.changes)
		{
			swapBlocks(change.first, change.before.size(), change.after);
		}
		*selection = step.after;
		m_undo.push_back(std::move(step));
		return true;
	}

	void normalizeFormats(TextBlock &block)
	{
		if (block.info.isCode())
		{
			block.formats.assign(block.text.size(), {});
			return;
		}
		if (block.info.kind == BlockKind::Heading)
		{
			for (CharFormat &format : block.formats)
			{
				format.style &= ~md::style::kBold; // headings are bold already
			}
		}
	}

	TextDocument::Blocks blocksFromMarkdown(TextDocument &document, const md::Document &markdown)
	{
		TextDocument::Blocks blocks;
		for (const md::Block &source : markdown.blocks)
		{
			TextBlock block;
			block.info.kind = source.kind;
			block.info.headingLevel = source.headingLevel;
			block.info.list = source.list;
			block.info.task = source.task;
			block.info.listLevel = source.isListItem() ? std::max(1, source.indent) : 0;
			block.info.indent = source.isListItem() ? 0 : source.indent;
			block.info.listStart = source.listStart;
			block.info.quoteDepth = source.quoteDepth;
			block.info.codeInfo = source.info;
			if (block.info.isCode())
			{
				appendText(block, text::toUtf32(source.text), {});
			}
			else if (block.info.isText())
			{
				for (const md::Span &span : source.spans)
				{
					appendText(block, text::toUtf32(span.text), {span.style, document.internLink(span.href)});
				}
			}
			normalizeFormats(block);
			blocks.push_back(std::move(block));
		}
		return blocks;
	}

	md::Document markdownFromBlocks(const TextDocument &document, const TextDocument::Blocks &blocks)
	{
		md::Document result;
		for (const TextBlock &block : blocks)
		{
			md::Block out;
			out.kind = block.info.kind;
			out.headingLevel = block.info.headingLevel;
			out.list = block.info.list;
			out.task = block.info.task;
			out.listStart = block.info.listStart;
			out.indent = block.info.depth();
			out.quoteDepth = block.info.quoteDepth;
			out.info = block.info.codeInfo;
			if (block.info.isCode())
			{
				out.text = text::toUtf8(block.text);
				result.blocks.push_back(std::move(out));
				continue;
			}
			if (block.info.kind == BlockKind::Rule)
			{
				result.blocks.push_back(out);
				if (std::all_of(block.text.begin(), block.text.end(), text::isSpace))
				{
					continue;
				}
				// text typed into a separator becomes a paragraph after it
				out = md::Block{};
				out.quoteDepth = block.info.quoteDepth;
				out.indent = block.info.depth();
			}
			CharFormat previous;
			for (std::size_t i = 0; i < block.text.size(); ++i)
			{
				CharFormat format = block.formats[i];
				const char32_t ch = block.text[i];
				const bool hard = format.style & md::style::kHardBreak;
				if (ch == U'\n' && hard)
				{
					out.spans.push_back({"\n", md::style::kHardBreak, {}});
					previous = {md::style::kHardBreak, 0};
					continue;
				}
				format.style &= ~(ch == U'\n' ? md::style::kHardBreak | md::style::kCode | md::style::kRaw : md::style::kHardBreak);
				if (out.spans.empty() || format != previous)
				{
					out.spans.push_back({{}, format.style, document.href(format.link)});
				}
				text::append(out.spans.back().text, ch);
				previous = format;
			}
			result.blocks.push_back(std::move(out));
		}
		return result;
	}

	TextDocument::Blocks blocksFromPlainText(std::u32string_view text)
	{
		TextDocument::Blocks blocks(1);
		std::size_t from = 0;
		while (true)
		{
			const std::size_t to = text.find(U'\n', from);
			appendText(blocks.back(), text.substr(from, to == std::u32string_view::npos ? to : to - from), {});
			if (to == std::u32string_view::npos)
			{
				return blocks;
			}
			blocks.emplace_back();
			from = to + 1;
		}
	}

	namespace
	{
		bool isFlag(char32_t ch)
		{
			return ch >= 0x1F1E6 && ch <= 0x1F1FF;
		}

		bool isBoundary(std::u32string_view text, std::size_t offset)
		{
			if (offset == 0 || offset >= text.size())
			{
				return true;
			}
			if (text::extendsCharacter(text[offset]) || text[offset - 1] == 0x200D)
			{
				return false;
			}
			if (isFlag(text[offset]) && isFlag(text[offset - 1]))
			{
				// flags are pairs of letters
				std::size_t letters = 0;
				while (letters < offset && isFlag(text[offset - 1 - letters]))
				{
					++letters;
				}
				return letters % 2 == 0;
			}
			return true;
		}

		bool isWordCharacter(char32_t ch)
		{
			return text::isLetterOrNumber(ch) || ch == U'_' || text::extendsCharacter(ch);
		}
	}

	int nextCharacter(std::u32string_view text, int offset)
	{
		auto at = static_cast<std::size_t>(offset);
		while (at < text.size())
		{
			++at;
			if (isBoundary(text, at))
			{
				break;
			}
		}
		return static_cast<int>(at);
	}

	int previousCharacter(std::u32string_view text, int offset)
	{
		auto at = static_cast<std::size_t>(offset);
		while (at > 0)
		{
			--at;
			if (isBoundary(text, at))
			{
				break;
			}
		}
		return static_cast<int>(at);
	}

	int nextWord(std::u32string_view text, int offset)
	{
		auto at = static_cast<std::size_t>(offset);
		const bool word = at < text.size() && isWordCharacter(text[at]);
		while (at < text.size() && !text::isSpace(text[at]) && isWordCharacter(text[at]) == word)
		{
			++at;
		}
		while (at < text.size() && text::isSpace(text[at]))
		{
			++at;
		}
		return static_cast<int>(at);
	}

	int previousWord(std::u32string_view text, int offset)
	{
		auto at = static_cast<std::size_t>(offset);
		while (at > 0 && text::isSpace(text[at - 1]))
		{
			--at;
		}
		const bool word = at > 0 && isWordCharacter(text[at - 1]);
		while (at > 0 && !text::isSpace(text[at - 1]) && isWordCharacter(text[at - 1]) == word)
		{
			--at;
		}
		return static_cast<int>(at);
	}
}
