#include "editor/Html.h"
#include "base/Text.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <iterator>
#include <map>
#include <optional>
#include <vector>

namespace sn::editor
{
	namespace md = markdown;

	namespace
	{
		std::string escaped(std::string_view text)
		{
			std::string result;
			for (const char ch : text)
			{
				switch (ch)
				{
					case '&':
						result += "&amp;";
						break;
					case '<':
						result += "&lt;";
						break;
					case '>':
						result += "&gt;";
						break;
					case '"':
						result += "&quot;";
						break;
					case '\n':
						result += "<br>";
						break;
					default:
						result += ch;
						break;
				}
			}
			return result;
		}

		std::string spansToHtml(const std::vector<md::Span> &spans)
		{
			constexpr std::pair<std::uint32_t, const char *> kTags[] = {{md::style::kBold, "strong"}, {md::style::kItalic, "em"}, {md::style::kStrike, "s"}, {md::style::kUnderline, "u"}, {md::style::kCode, "code"}};
			std::string result;
			for (const md::Span &span : spans)
			{
				std::string open;
				std::string close;
				if (!span.href.empty())
				{
					open = "<a href=\"" + escaped(span.href) + "\">";
					close = "</a>";
				}
				for (const auto &[style, tag] : kTags)
				{
					if (span.style & style)
					{
						open.append("<").append(tag).append(">");
						close = std::string("</") + tag + ">" + close;
					}
				}
				result += open + escaped(span.text) + close;
			}
			return result;
		}

		std::string decodeEntities(std::string_view text)
		{
			static const std::map<std::string_view, std::string_view> kNames{{"amp", "&"}, {"lt", "<"}, {"gt", ">"}, {"quot", "\""}, {"apos", "'"}, {"nbsp", " "}, {"ndash", "–"}, {"mdash", "—"}, {"hellip", "…"},
				{"bull", "•"}, {"copy", "©"}, {"euro", "€"}, {"laquo", "«"}, {"raquo", "»"}, {"bdquo", "„"}, {"ldquo", "“"}, {"rdquo", "”"}, {"lsquo", "‘"}, {"rsquo", "’"}};
			std::string result;
			for (std::size_t i = 0; i < text.size(); ++i)
			{
				const std::size_t end = text[i] == '&' ? text.find(';', i) : std::string_view::npos;
				if (end == std::string_view::npos || end - i > 10)
				{
					result += text[i];
					continue;
				}
				const std::string_view name = text.substr(i + 1, end - i - 1);
				if (const auto known = kNames.find(name); known != kNames.end())
				{
					result += known->second;
					i = end;
				}
				else if (name.starts_with('#'))
				{
					const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
					std::uint32_t code = 0;
					const std::string_view digits = name.substr(hex ? 2 : 1);
					std::from_chars(digits.data(), digits.data() + digits.size(), code, hex ? 16 : 10);
					const bool valid = code > 0 && code <= 0x10FFFF && (code < 0xD800 || code > 0xDFFF);
					text::append(result, code == 0xA0 ? U' ' : valid ? static_cast<char32_t>(code) : text::kReplacement);
					i = end;
				}
				else
				{
					result += '&';
				}
			}
			return result;
		}

		struct Tag
		{
			std::string name;
			std::map<std::string, std::string> attributes;
			bool closing = false;
		};

		// reads a tag, the position is behind the opening bracket
		Tag readTag(std::string_view html, std::size_t &at)
		{
			Tag tag;
			const auto skipSpaces = [&]
			{
				while (at < html.size() && std::isspace(static_cast<unsigned char>(html[at])))
				{
					++at;
				}
			};
			if (at < html.size() && html[at] == '/')
			{
				tag.closing = true;
				++at;
			}
			while (at < html.size() && std::isalnum(static_cast<unsigned char>(html[at])))
			{
				tag.name += static_cast<char>(std::tolower(static_cast<unsigned char>(html[at++])));
			}
			while (true)
			{
				skipSpaces();
				if (at >= html.size() || html[at] == '>')
				{
					++at;
					return tag;
				}
				std::string name;
				while (at < html.size() && !std::isspace(static_cast<unsigned char>(html[at])) && html[at] != '=' && html[at] != '>')
				{
					name += static_cast<char>(std::tolower(static_cast<unsigned char>(html[at++])));
				}
				skipSpaces();
				std::string value;
				if (at < html.size() && html[at] == '=')
				{
					++at;
					skipSpaces();
					const char quote = at < html.size() && (html[at] == '"' || html[at] == '\'') ? html[at++] : '\0';
					while (at < html.size() && (quote ? html[at] != quote : !std::isspace(static_cast<unsigned char>(html[at])) && html[at] != '>'))
					{
						value += html[at++];
					}
					at += quote ? 1 : 0;
				}
				tag.attributes[name] = decodeEntities(value);
			}
		}

		class Importer
		{
			public:
				md::Document run(std::string_view html)
				{
					// windows and some browsers mark the copied part
					if (const std::size_t start = html.find("<!--StartFragment-->"); start != std::string_view::npos)
					{
						html = html.substr(start, html.find("<!--EndFragment-->") - start);
					}
					for (std::size_t at = 0; at < html.size();)
					{
						if (html[at] != '<')
						{
							const std::size_t end = std::min(html.find('<', at), html.size());
							addText(decodeEntities(html.substr(at, end - at)));
							at = end;
							continue;
						}
						if (html.substr(at).starts_with("<!--"))
						{
							const std::size_t end = html.find("-->", at);
							at = end == std::string_view::npos ? html.size() : end + 3;
							continue;
						}
						const bool markup = at + 1 < html.size() && (std::isalpha(static_cast<unsigned char>(html[at + 1])) || html[at + 1] == '/');
						if (!markup)
						{
							const std::size_t end = html.find('>', at);
							at = end == std::string_view::npos ? html.size() : end + 1;
							continue;
						}
						++at;
						const Tag tag = readTag(html, at);
						if (!tag.closing && (tag.name == "script" || tag.name == "style" || tag.name == "title"))
						{
							const std::size_t end = html.find("</" + tag.name, at);
							at = end == std::string_view::npos ? html.size() : end;
							continue;
						}
						handle(tag);
					}
					finishBlock();
					return std::move(m_document);
				}

			private:
				struct List
				{
					md::ListKind kind = md::ListKind::Bullet;
				};

				struct Inline
				{
					std::string name;
					std::uint32_t style = 0;
					std::string href;
				};

				static std::uint32_t styleOf(const Tag &tag)
				{
					std::uint32_t style = 0;
					const std::string &name = tag.name;
					const auto css = tag.attributes.find("style");
					const std::string rules = css == tag.attributes.end() ? std::string() : text::toLower(css->second);
					const bool normal = rules.find("font-weight:normal") != std::string::npos || rules.find("font-weight: normal") != std::string::npos;
					if (((name == "b" || name == "strong") && !normal) || rules.find("font-weight:700") != std::string::npos || rules.find("font-weight: bold") != std::string::npos || rules.find("font-weight:600") != std::string::npos)
					{
						style |= md::style::kBold;
					}
					if (name == "i" || name == "em" || rules.find("font-style:italic") != std::string::npos)
					{
						style |= md::style::kItalic;
					}
					if (name == "s" || name == "del" || name == "strike" || rules.find("line-through") != std::string::npos)
					{
						style |= md::style::kStrike;
					}
					if (name == "u" || name == "ins")
					{
						style |= md::style::kUnderline;
					}
					if (name == "code" || name == "tt" || name == "kbd")
					{
						style |= md::style::kCode;
					}
					return style;
				}

				void handle(const Tag &tag)
				{
					const std::string &name = tag.name;
					const bool heading = name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6';
					if (name == "br")
					{
						m_pre ? addText("\n") : addBreak();
					}
					else if (name == "hr")
					{
						finishBlock();
						md::Block rule;
						rule.kind = md::BlockKind::Rule;
						rule.quoteDepth = m_quote;
						m_document.blocks.push_back(rule);
					}
					else if (name == "ul" || name == "ol")
					{
						finishBlock();
						if (!tag.closing)
						{
							m_lists.push_back({name == "ol" ? md::ListKind::Ordered : md::ListKind::Bullet});
						}
						else if (!m_lists.empty())
						{
							m_lists.pop_back();
						}
					}
					else if (name == "li")
					{
						finishBlock();
						m_item = !tag.closing;
						m_task = md::TaskState::None;
					}
					else if (name == "input" && m_item && tag.attributes.contains("type") && tag.attributes.at("type") == "checkbox")
					{
						m_task = tag.attributes.contains("checked") ? md::TaskState::Checked : md::TaskState::Unchecked;
					}
					else if (name == "blockquote")
					{
						finishBlock();
						m_quote = std::max(0, m_quote + (tag.closing ? -1 : 1));
					}
					else if (name == "pre")
					{
						finishBlock();
						m_pre = !tag.closing;
					}
					else if (heading)
					{
						finishBlock();
						m_heading = tag.closing ? 0 : name[1] - '0';
					}
					else if (name == "p" || name == "div" || name == "tr" || name == "table" || name == "section" || name == "article" || name == "header" || name == "footer")
					{
						finishBlock();
					}
					else if (name == "td" || name == "th")
					{
						addText(" ");
					}
					else
					{
						handleInline(tag);
					}
				}

				void handleInline(const Tag &tag)
				{
					if (tag.closing)
					{
						const auto open = std::find_if(m_inline.rbegin(), m_inline.rend(), [&](const Inline &known) { return known.name == tag.name; });
						if (open != m_inline.rend())
						{
							m_inline.erase(std::next(open).base());
						}
						return;
					}
					if (tag.name == "img" || tag.name == "meta" || tag.name == "link" || tag.name == "input" || tag.name == "wbr")
					{
						return;
					}
					const bool link = tag.name == "a" && tag.attributes.contains("href");
					m_inline.push_back({tag.name, styleOf(tag), link ? tag.attributes.at("href") : std::string()});
				}

				void addBreak()
				{
					trimEnd();
					if (!m_spans.empty())
					{
						m_spans.push_back({"\n", md::style::kNone, {}});
					}
				}

				void addText(const std::string &raw)
				{
					md::Span span;
					for (const Inline &tag : m_inline)
					{
						span.style |= tag.style;
						span.href = tag.href.empty() ? span.href : tag.href;
					}
					if (m_heading > 0)
					{
						span.style &= ~md::style::kBold;
					}
					if (m_pre)
					{
						m_spans.push_back({raw, md::style::kNone, {}});
						return;
					}
					// spaces and line breaks of the source become one space
					bool space = m_spans.empty() || m_spans.back().text.empty() || m_spans.back().text.back() == ' ' || m_spans.back().text.back() == '\n';
					for (const char ch : raw)
					{
						const bool blank = ch == ' ' || ch == '\n' || ch == '\t' || ch == '\r';
						if (!blank || !space)
						{
							span.text += blank ? ' ' : ch;
						}
						space = blank;
					}
					if (span.text.empty())
					{
						return;
					}
					if (!m_spans.empty() && m_spans.back().style == span.style && m_spans.back().href == span.href)
					{
						m_spans.back().text += span.text;
					}
					else
					{
						m_spans.push_back(std::move(span));
					}
				}

				void trimEnd()
				{
					while (!m_spans.empty())
					{
						std::string &text = m_spans.back().text;
						while (!text.empty() && (text.back() == ' ' || text.back() == '\n'))
						{
							text.pop_back();
						}
						if (!text.empty())
						{
							return;
						}
						m_spans.pop_back();
					}
				}

				void finishBlock()
				{
					trimEnd();
					if (m_spans.empty())
					{
						return;
					}
					md::Block block;
					block.quoteDepth = m_quote;
					if (m_pre)
					{
						block.kind = md::BlockKind::CodeBlock;
						for (const md::Span &span : m_spans)
						{
							block.text += span.text;
						}
					}
					else
					{
						block.spans = std::move(m_spans);
						if (m_heading > 0)
						{
							block.kind = md::BlockKind::Heading;
							block.headingLevel = m_heading;
						}
					}
					if (m_item && !m_lists.empty() && !m_pre && m_heading == 0)
					{
						block.list = m_lists.back().kind;
						block.indent = static_cast<int>(m_lists.size());
						block.task = m_task;
						m_item = false; // more paragraphs of the item are not new items
					}
					else
					{
						block.indent = static_cast<int>(m_lists.size());
					}
					m_spans.clear();
					m_document.blocks.push_back(std::move(block));
				}

				md::Document m_document;
				std::vector<md::Span> m_spans;
				std::vector<Inline> m_inline;
				std::vector<List> m_lists;
				md::TaskState m_task = md::TaskState::None;
				bool m_item = false;
				bool m_pre = false;
				int m_heading = 0;
				int m_quote = 0;
		};
	}

	std::string toHtml(const md::Document &document)
	{
		std::string html = "<meta charset=\"utf-8\">";
		std::vector<md::ListKind> lists;
		int quote = 0;
		const auto closeLists = [&](std::size_t keep)
		{
			while (lists.size() > keep)
			{
				html += lists.back() == md::ListKind::Ordered ? "</ol>" : "</ul>";
				lists.pop_back();
			}
		};
		for (const md::Block &block : document.blocks)
		{
			if (block.quoteDepth != quote)
			{
				closeLists(0);
			}
			for (; quote < block.quoteDepth; ++quote)
			{
				html += "<blockquote>";
			}
			for (; quote > block.quoteDepth; --quote)
			{
				html += "</blockquote>";
			}
			const auto depth = static_cast<std::size_t>(std::max(0, block.indent));
			closeLists(depth);
			if (block.isListItem())
			{
				if (lists.size() == depth && !lists.empty() && lists.back() != block.list)
				{
					closeLists(depth - 1);
				}
				while (lists.size() < std::max<std::size_t>(1, depth))
				{
					html += block.list == md::ListKind::Ordered ? "<ol>" : "<ul>";
					lists.push_back(block.list);
				}
				const std::string box = block.task == md::TaskState::None ? "" : block.task == md::TaskState::Checked ? "<input type=\"checkbox\" checked>" : "<input type=\"checkbox\">";
				html += "<li>" + box + spansToHtml(block.spans) + "</li>";
				continue;
			}
			switch (block.kind)
			{
				case md::BlockKind::Heading:
				{
					const std::string tag = "h" + std::to_string(std::clamp(block.headingLevel, 1, 6)) + ">";
					html += "<" + tag + spansToHtml(block.spans) + "</" + tag;
				}
				break;
				case md::BlockKind::CodeBlock:
				case md::BlockKind::Raw:
					html += "<pre>" + text::replaceAll(escaped(block.text), "<br>", "\n") + "</pre>";
					break;
				case md::BlockKind::Rule:
					html += "<hr>";
					break;
				case md::BlockKind::Paragraph:
					html += "<p>" + spansToHtml(block.spans) + "</p>";
					break;
			}
		}
		closeLists(0);
		for (; quote > 0; --quote)
		{
			html += "</blockquote>";
		}
		return html;
	}

	md::Document fromHtml(std::string_view html)
	{
		return Importer().run(html);
	}
}
