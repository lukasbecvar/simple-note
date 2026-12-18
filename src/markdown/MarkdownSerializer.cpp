#include "markdown/MarkdownSerializer.h"
#include <algorithm>
#include <cctype>
#include <string_view>

namespace sn::markdown
{
	namespace
	{
		bool isWhitespaceOnly(std::string_view s)
		{
			return s.find_first_not_of(" \t\n") == std::string_view::npos;
		}

		bool isAsciiAlnum(char c)
		{
			return std::isalnum(static_cast<unsigned char>(c)) != 0;
		}

		bool isWordByte(char c)
		{
			return isAsciiAlnum(c) || (static_cast<unsigned char>(c) & 0x80) != 0;
		}

		bool atomic(const Span &s)
		{
			return (s.style & (style::kCode | style::kRaw | style::kHardBreak)) != 0;
		}

		std::vector<Span> normalize(const std::vector<Span> &input)
		{
			std::vector<Span> spans;
			for (const auto &span : input)
			{
				if (span.text.empty())
				{
					continue;
				}
				if (atomic(span) || !(span.style & style::kEmphasisMask) || isWhitespaceOnly(span.text))
				{
					spans.push_back(span);
					continue;
				}
				const std::size_t first = span.text.find_first_not_of(" \t\n");
				const std::size_t last = span.text.find_last_not_of(" \t\n");
				if (first > 0)
				{
					spans.push_back(Span{span.text.substr(0, first), span.style, span.href});
				}
				spans.push_back(Span{span.text.substr(first, last - first + 1), span.style, span.href});
				if (last + 1 < span.text.size())
				{
					spans.push_back(Span{span.text.substr(last + 1), span.style, span.href});
				}
			}
			auto isSpacer = [](const Span &s) { return (s.style & style::kHardBreak) || (!(s.style & (style::kCode | style::kRaw)) && isWhitespaceOnly(s.text)); };
			for (std::size_t i = 0; i < spans.size(); ++i)
			{
				if (!isSpacer(spans[i]))
				{
					continue;
				}
				std::uint32_t before = 0;
				std::uint32_t after = 0;
				for (std::size_t j = i; j-- > 0;)
				{
					if (!isSpacer(spans[j]))
					{
						before = spans[j].style & style::kEmphasisMask;
						break;
					}
				}
				for (std::size_t j = i + 1; j < spans.size(); ++j)
				{
					if (!isSpacer(spans[j]))
					{
						after = spans[j].style & style::kEmphasisMask;
						break;
					}
				}
				const std::uint32_t keep = before & after;
				spans[i].style = (spans[i].style & ~style::kEmphasisMask) | keep;
			}
			std::vector<Span> merged;
			for (auto &span : spans)
			{
				if (!merged.empty() && !atomic(span) && !atomic(merged.back()) && merged.back().style == span.style && merged.back().href == span.href)
				{
					merged.back().text += span.text;
				}
				else
				{
					merged.push_back(std::move(span));
				}
			}
			return merged;
		}

		bool looksLikeEntity(std::string_view text, std::size_t amp)
		{
			std::size_t i = amp + 1;
			std::size_t n = 0;
			while (i < text.size() && (isAsciiAlnum(text[i]) || text[i] == '#'))
			{
				++i;
				++n;
			}
			return n > 0 && i < text.size() && text[i] == ';';
		}

		bool atLineStart(const std::string &out)
		{
			return out.empty() || out.back() == '\n';
		}

		void appendEscapedText(std::string &out, std::string_view text)
		{
			for (std::size_t i = 0; i < text.size(); ++i)
			{
				const char c = text[i];
				if (c == '\n')
				{
					while (!out.empty() && (out.back() == ' ' || out.back() == '\t'))
					{
						out.pop_back();
					}
					out += '\n';
					continue;
				}
				if (atLineStart(out))
				{
					if (c == ' ' || c == '\t')
					{
						continue;
					}
					switch (c)
					{
						case '#':
						case '>':
						case '-':
						case '=':
							out += '\\';
							out += c;
							continue;
						case '+':
							if (i + 1 >= text.size() || text[i + 1] == ' ' || text[i + 1] == '\t')
							{
								out += "\\+";
								continue;
							}
							break;
						default:
							if (std::isdigit(static_cast<unsigned char>(c)))
							{
								std::size_t j = i;
								while (j < text.size() && j - i < 9 && std::isdigit(static_cast<unsigned char>(text[j])))
								{
									++j;
								}
								if (j < text.size() && (text[j] == '.' || text[j] == ')'))
								{
									out.append(text.substr(i, j - i));
									out += '\\';
									out += text[j];
									i = j;
									continue;
								}
							}
							break;
					}
				}

				switch (c)
				{
					case '\\':
					case '*':
					case '`':
					case '[':
					case ']':
					case '~':
						out += '\\';
						out += c;
						break;
					case '_':
					{
						const char prev = i > 0 ? text[i - 1] : (out.empty() ? ' ' : out.back());
						const char next = i + 1 < text.size() ? text[i + 1] : ' ';
						if (isWordByte(prev) && isWordByte(next))
						{
							out += '_';
						}
						else
						{
							out += "\\_";
						}
					}
					break;
					case '<':
					{
						const char next = i + 1 < text.size() ? text[i + 1] : ' ';
						if (std::isalpha(static_cast<unsigned char>(next)) || next == '/' || next == '!' || next == '?')
						{
							out += "\\<";
						}
						else
						{
							out += '<';
						}
					}
					break;
					case '&':
						if (looksLikeEntity(text, i))
						{
							out += "\\&";
						}
						else
						{
							out += '&';
						}
						break;
					default:
						out += c;
						break;
				}
			}
		}

		void appendCodeSpan(std::string &out, std::string text)
		{
			std::replace(text.begin(), text.end(), '\n', ' ');
			if (text.empty())
			{
				return;
			}
			std::size_t longest = 0;
			std::size_t run = 0;
			for (char const c : text)
			{
				run = c == '`' ? run + 1 : 0;
				longest = std::max(longest, run);
			}
			const std::string fence(longest + 1, '`');
			const bool pad = text.front() == '`' || text.back() == '`' || (text.size() > 1 && text.front() == ' ' && text.back() == ' ' && !isWhitespaceOnly(text));
			out += fence;
			if (pad)
			{
				out += ' ';
			}
			out += text;
			if (pad)
			{
				out += ' ';
			}
			out += fence;
		}

		std::string linkDestination(const std::string &url)
		{
			const bool needsAngle = url.empty() || url.find_first_of(" \t\n<>") != std::string::npos;
			std::string out;
			if (needsAngle)
			{
				out += '<';
				for (char const c : url)
				{
					if (c == '<' || c == '>')
					{
						out += '\\';
					}
					if (c != '\n')
					{
						out += c;
					}
				}
				out += '>';
				return out;
			}
			for (char const c : url)
			{
				if (c == '(' || c == ')')
				{
					out += '\\';
				}
				out += c;
			}
			return out;
		}

		const char *openDelimiter(std::uint32_t flag)
		{
			switch (flag)
			{
				case style::kBold:
					return "**";
				case style::kItalic:
					return "*";
				case style::kStrike:
					return "~~";
				case style::kUnderline:
					return "<u>";
				default:
					return "";
			}
		}

		const char *closeDelimiter(std::uint32_t flag)
		{
			return flag == style::kUnderline ? "</u>" : openDelimiter(flag);
		}

		std::string repeat(std::string_view s, int n)
		{
			std::string out;
			for (int i = 0; i < n; ++i)
			{
				out += s;
			}
			return out;
		}

		std::string rtrim(std::string s)
		{
			while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
			{
				s.pop_back();
			}
			return s;
		}

		std::vector<std::string> splitLines(const std::string &text)
		{
			std::vector<std::string> lines;
			std::size_t start = 0;
			while (true)
			{
				const std::size_t end = text.find('\n', start);
				if (end == std::string::npos)
				{
					lines.push_back(text.substr(start));
					break;
				}
				lines.push_back(text.substr(start, end - start));
				start = end + 1;
			}
			return lines;
		}
	}

	std::string serializeInlines(const std::vector<Span> &input)
	{
		const std::vector<Span> spans = normalize(input);

		std::string out;
		std::vector<std::uint32_t> open;
		std::string href;

		auto closeTo = [&](std::size_t size)
		{
			while (open.size() > size)
			{
				out += closeDelimiter(open.back());
				open.pop_back();
			}
		};
		auto closeLink = [&]
		{
			if (!href.empty())
			{
				out += "](";
				out += linkDestination(href);
				out += ')';
				href.clear();
			}
		};

		for (const auto &span : spans)
		{
			if (span.href != href)
			{
				closeTo(0);
				closeLink();
				if (!span.href.empty())
				{
					out += '[';
					href = span.href;
				}
			}

			const std::uint32_t desired = span.style & style::kEmphasisMask;
			std::size_t keep = 0;
			while (keep < open.size() && (desired & open[keep]))
			{
				++keep;
			}
			closeTo(keep);
			for (std::uint32_t const flag : {style::kUnderline, style::kBold, style::kStrike, style::kItalic})
			{
				if ((desired & flag) && std::find(open.begin(), open.end(), flag) == open.end())
				{
					open.push_back(flag);
					out += openDelimiter(flag);
				}
			}

			if (span.style & style::kHardBreak)
			{
				out += "\\\n";
			}
			else if (span.style & style::kRaw)
			{
				out += span.text;
			}
			else if (span.style & style::kCode)
			{
				appendCodeSpan(out, span.text);
			}
			else
			{
				appendEscapedText(out, span.text);
			}
		}
		closeTo(0);
		closeLink();

		return rtrim(out);
	}

	std::string serialize(const Document &document, const SerializeOptions &options)
	{
		struct Level
		{
			ListKind kind = ListKind::None;
			int number = 1;
			int offset = 0;
		};

		std::vector<Level> levels;
		std::string out;
		const Block *prev = nullptr;

		for (const Block &block : document.blocks)
		{
			std::string content;
			switch (block.kind)
			{
				case BlockKind::Paragraph:
					content = serializeInlines(block.spans);
					break;
				case BlockKind::Heading:
				{
					std::vector<Span> spans = block.spans;
					for (auto &span : spans)
					{
						if (span.style & style::kHardBreak)
						{
							span = Span{" ", span.style & ~style::kHardBreak, span.href};
						}
						else if (!(span.style & style::kRaw))
						{
							std::replace(span.text.begin(), span.text.end(), '\n', ' ');
						}
					}
					std::string text = serializeInlines(spans);
					if (!text.empty() && text.back() == '#')
					{
						text.insert(text.size() - 1, "\\");
					}
					content = repeat("#", std::clamp(block.headingLevel, 1, 6)) + (text.empty() ? "" : " " + text);
				}
				break;
				case BlockKind::CodeBlock:
				{
					std::size_t longest = 0;
					std::size_t run = 0;
					for (char const c : block.text)
					{
						run = c == '`' ? run + 1 : 0;
						longest = std::max(longest, run);
					}
					const std::string fence(std::max<std::size_t>(3, longest + 1), '`');
					content = fence + block.info + "\n";
					if (!block.text.empty())
					{
						content += block.text + "\n";
					}
					content += fence;
				}
				break;
				case BlockKind::Rule:
					content = "---";
					break;
				case BlockKind::Raw:
					content = block.text;
					break;
			}

			if (block.kind == BlockKind::Paragraph && !block.isListItem() && content.empty())
			{
				continue;
			}
			if (prev && prev->quoteDepth != block.quoteDepth)
			{
				levels.clear();
			}
			std::string marker;
			int level = 0;
			if (block.isListItem())
			{
				level = std::clamp(block.indent, 1, static_cast<int>(levels.size()) + 1);
				levels.resize(static_cast<std::size_t>(level));
				Level &current = levels[static_cast<std::size_t>(level - 1)];
				if (current.kind == block.list)
				{
					++current.number;
				}
				else
				{
					current.kind = block.list;
					current.number = block.list == ListKind::Ordered ? std::max(0, block.listStart) : 1;
				}
				marker = block.list == ListKind::Ordered ? std::to_string(current.number) + ". " : "- ";
				current.offset = static_cast<int>(marker.size());
			}
			else
			{
				level = std::clamp(block.indent, 0, static_cast<int>(levels.size()));
				levels.resize(static_cast<std::size_t>(level));
			}

			int indentWidth = 0;
			const int parents = block.isListItem() ? level - 1 : level;
			for (int i = 0; i < parents; ++i)
			{
				indentWidth += levels[static_cast<std::size_t>(i)].offset;
			}

			const std::string quotePrefix = repeat("> ", block.quoteDepth);
			const std::string indent(static_cast<std::size_t>(indentWidth), ' ');
			std::string firstPrefix = quotePrefix + indent + marker;
			const std::string contPrefix = quotePrefix + indent + std::string(marker.size(), ' ');
			if (block.task == TaskState::Checked && block.isListItem())
			{
				firstPrefix += "[x] ";
			}
			else if (block.task == TaskState::Unchecked && block.isListItem())
			{
				firstPrefix += "[ ] ";
			}
			if (prev)
			{
				const bool tight = block.isListItem() && prev->isListItem() && prev->quoteDepth == block.quoteDepth;
				out += '\n';
				if (!tight)
				{
					out += rtrim(repeat("> ", std::min(prev->quoteDepth, block.quoteDepth)));
					out += '\n';
				}
			}

			const std::vector<std::string> lines = splitLines(content);
			for (std::size_t i = 0; i < lines.size(); ++i)
			{
				if (i > 0)
				{
					out += '\n';
				}
				const std::string &prefix = i == 0 ? firstPrefix : contPrefix;
				if (lines[i].empty() && !(i == 0 && block.task != TaskState::None))
				{
					out += rtrim(prefix);
				}
				else
				{
					out += prefix + lines[i];
				}
			}
			prev = &block;
		}

		if (!out.empty())
		{
			out += '\n';
		}

		if (options.crlf)
		{
			std::string converted;
			converted.reserve(out.size() + out.size() / 16);
			for (char const c : out)
			{
				if (c == '\n')
				{
					converted += '\r';
				}
				converted += c;
			}
			return converted;
		}
		return out;
	}
}
