#include "markdown/MarkdownParser.h"
#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm-extension_api.h>
#include <cmark-gfm.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace sn::markdown
{
	std::string plainText(const Block &block)
	{
		std::string out;
		for (const auto &span : block.spans)
		{
			out += span.text;
		}
		return out;
	}

	namespace
	{
		struct ParserDeleter
		{
			void operator()(cmark_parser *p) const { cmark_parser_free(p); }
		};

		struct NodeDeleter
		{
			void operator()(cmark_node *n) const { cmark_node_free(n); }
		};

		std::string_view typeName(cmark_node *node)
		{
			const char *name = cmark_node_get_type_string(node);
			return name ? std::string_view(name) : std::string_view();
		}

		std::string literal(cmark_node *node)
		{
			const char *text = cmark_node_get_literal(node);
			return text ? std::string(text) : std::string();
		}

		std::string trimTrailingNewlines(std::string text)
		{
			while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
			{
				text.pop_back();
			}
			return text;
		}

		std::string renderCommonmark(cmark_node *node)
		{
			char *rendered = cmark_render_commonmark(node, CMARK_OPT_DEFAULT, 0);
			std::string const out = rendered ? rendered : "";
			std::free(rendered);
			return trimTrailingNewlines(out);
		}

		std::string lowercase(std::string_view s)
		{
			std::string out(s);
			std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return out;
		}

		std::uint32_t styleForHtmlTag(std::string_view tag, bool &closing)
		{
			std::string t = lowercase(tag);
			t.erase(std::remove_if(t.begin(), t.end(), [](unsigned char c) { return std::isspace(c); }), t.end());
			if (t.size() < 3 || t.front() != '<' || t.back() != '>')
			{
				return style::kNone;
			}
			std::string name = t.substr(1, t.size() - 2);
			closing = !name.empty() && name.front() == '/';
			if (closing)
			{
				name.erase(0, 1);
			}
			if (name == "u" || name == "ins")
			{
				return style::kUnderline;
			}
			if (name == "b" || name == "strong")
			{
				return style::kBold;
			}
			if (name == "i" || name == "em")
			{
				return style::kItalic;
			}
			if (name == "s" || name == "del" || name == "strike")
			{
				return style::kStrike;
			}
			return style::kNone;
		}

		class Converter
		{
			public:
				explicit Converter(std::string_view source)
				{
					std::size_t start = 0;
					while (start <= source.size())
					{
						std::size_t const end = source.find('\n', start);
						if (end == std::string_view::npos)
						{
							if (start < source.size())
							{
								m_lines.emplace_back(source.substr(start));
							}
							break;
						}
						std::string_view line = source.substr(start, end - start);
						if (!line.empty() && line.back() == '\r')
						{
							line.remove_suffix(1);
						}
						m_lines.emplace_back(line);
						start = end + 1;
					}
				}

				Document convert(cmark_node *root)
				{
					struct TopLevel
					{
						cmark_node *node = nullptr;
						int start = 0;
						int end = 0;
					};
					std::vector<TopLevel> top;
					for (cmark_node *child = cmark_node_first_child(root); child; child = cmark_node_next(child))
					{
						const int start = cmark_node_get_start_line(child);
						int end = cmark_node_get_end_line(child);
						if (cmark_node_get_type(child) == CMARK_NODE_HTML_BLOCK)
						{
							const std::string text = trimTrailingNewlines(literal(child));
							end = std::max(end, start + static_cast<int>(std::count(text.begin(), text.end(), '\n')));
						}
						top.push_back({child, start, std::max(end, start)});
					}
					std::stable_sort(top.begin(), top.end(), [](const TopLevel &a, const TopLevel &b) { return a.start < b.start; });
					int nextLine = 1;
					for (const auto &item : top)
					{
						if (item.start > 0)
						{
							emitGap(nextLine, item.start - 1);
							nextLine = std::max(nextLine, item.end + 1);
						}
						convertBlock(item.node, Context{}, true);
					}
					emitGap(nextLine, static_cast<int>(m_lines.size()));
					return std::move(m_doc);
				}

			private:
				struct Context
				{
					int indent = 0;
					int quoteDepth = 0;
				};
				struct PendingItem
				{
					bool active = false;
					ListKind kind = ListKind::None;
					TaskState task = TaskState::None;
					int start = 1;
				};

				void emitGap(int from, int to)
				{
					std::string chunk;
					auto flush = [&]
					{
						if (!chunk.empty())
						{
							Block b;
							b.kind = BlockKind::Raw;
							b.text = trimTrailingNewlines(chunk);
							m_doc.blocks.push_back(std::move(b));
							chunk.clear();
						}
					};
					for (int line = from; line <= to && line <= static_cast<int>(m_lines.size()); ++line)
					{
						const std::string &text = m_lines[static_cast<std::size_t>(line - 1)];
						bool const blank = text.find_first_not_of(" \t") == std::string::npos;
						if (blank)
						{
							flush();
							continue;
						}
						chunk += text;
						chunk += '\n';
					}
					flush();
				}

				std::string sourceLines(cmark_node *node)
				{
					int const start = cmark_node_get_start_line(node);
					int const end = cmark_node_get_end_line(node);
					if (start <= 0 || end < start || end > static_cast<int>(m_lines.size()))
					{
						return renderCommonmark(node);
					}
					std::string out;
					for (int line = start; line <= end; ++line)
					{
						out += m_lines[static_cast<std::size_t>(line - 1)];
						out += '\n';
					}
					return trimTrailingNewlines(out);
				}

				Block makeBlock(BlockKind kind, const Context &ctx)
				{
					Block b;
					b.kind = kind;
					b.indent = ctx.indent;
					b.quoteDepth = ctx.quoteDepth;
					if (m_pending.active)
					{
						b.list = m_pending.kind;
						b.task = m_pending.task;
						b.listStart = m_pending.start;
						m_pending.active = false;
					}
					return b;
				}

				void pushRaw(std::string text, const Context &ctx)
				{
					Block b = makeBlock(BlockKind::Raw, ctx);
					b.text = std::move(text);
					m_doc.blocks.push_back(std::move(b));
				}

				void convertBlock(cmark_node *node, const Context &ctx, bool topLevel)
				{
					switch (cmark_node_get_type(node))
					{
						case CMARK_NODE_PARAGRAPH:
						{
							Block b = makeBlock(BlockKind::Paragraph, ctx);
							convertInlines(node, b.spans);
							m_doc.blocks.push_back(std::move(b));
							return;
						}
						case CMARK_NODE_HEADING:
						{
							Block b = makeBlock(BlockKind::Heading, ctx);
							b.headingLevel = std::clamp(cmark_node_get_heading_level(node), 1, 6);
							convertInlines(node, b.spans);
							m_doc.blocks.push_back(std::move(b));
							return;
						}
						case CMARK_NODE_CODE_BLOCK:
						{
							if (m_pending.active)
							{
								emitEmptyItem(ctx);
							}
							Block b = makeBlock(BlockKind::CodeBlock, ctx);
							const char *info = cmark_node_get_fence_info(node);
							b.info = info ? info : "";
							b.text = trimTrailingNewlines(literal(node));
							m_doc.blocks.push_back(std::move(b));
							return;
						}
						case CMARK_NODE_THEMATIC_BREAK:
						{
							if (m_pending.active)
							{
								emitEmptyItem(ctx);
							}
							m_doc.blocks.push_back(makeBlock(BlockKind::Rule, ctx));
							return;
						}
						case CMARK_NODE_HTML_BLOCK:
						{
							if (m_pending.active)
							{
								emitEmptyItem(ctx);
							}
							pushRaw(trimTrailingNewlines(literal(node)), ctx);
							return;
						}
						case CMARK_NODE_BLOCK_QUOTE:
						{
							if (m_pending.active)
							{
								emitEmptyItem(ctx);
							}
							Context inner = ctx;
							inner.quoteDepth += 1;
							for (cmark_node *child = cmark_node_first_child(node); child; child = cmark_node_next(child))
							{
								convertBlock(child, inner, false);
							}
							return;
						}
						case CMARK_NODE_LIST:
						{
							if (m_pending.active)
							{
								emitEmptyItem(ctx);
							}
							const bool ordered = cmark_node_get_list_type(node) == CMARK_ORDERED_LIST;
							const int start = ordered ? cmark_node_get_list_start(node) : 1;
							Context inner = ctx;
							inner.indent += 1;
							for (cmark_node *item = cmark_node_first_child(node); item; item = cmark_node_next(item))
							{
								convertItem(item, ordered ? ListKind::Ordered : ListKind::Bullet, start, inner);
							}
							return;
						}
						default:
							break;
					}
					if (m_pending.active)
					{
						emitEmptyItem(ctx);
					}
					pushRaw(topLevel ? sourceLines(node) : renderCommonmark(node), ctx);
				}

				void emitEmptyItem(const Context &ctx)
				{
					Context const outer = ctx;
					m_doc.blocks.push_back(makeBlock(BlockKind::Paragraph, outer));
				}

				void convertItem(cmark_node *item, ListKind kind, int start, const Context &ctx)
				{
					m_pending.active = true;
					m_pending.kind = kind;
					m_pending.start = start;
					m_pending.task = TaskState::None;
					if (typeName(item) == "tasklist")
					{
						m_pending.task = cmark_gfm_extensions_get_tasklist_item_checked(item) ? TaskState::Checked : TaskState::Unchecked;
					}
					for (cmark_node *child = cmark_node_first_child(item); child; child = cmark_node_next(child))
					{
						convertBlock(child, ctx, false);
					}
					if (m_pending.active)
					{
						emitEmptyItem(ctx);
					}
				}

				void convertInlines(cmark_node *parent, std::vector<Span> &spans)
				{
					m_htmlStyles = style::kNone;
					for (cmark_node *child = cmark_node_first_child(parent); child; child = cmark_node_next(child))
					{
						convertInline(child, style::kNone, std::string(), spans);
					}
					std::vector<Span> merged;
					for (auto &span : spans)
					{
						if (!merged.empty() && merged.back().style == span.style && merged.back().href == span.href && !(span.style & (style::kHardBreak | style::kCode | style::kRaw)))
						{
							merged.back().text += span.text;
						}
						else
						{
							merged.push_back(std::move(span));
						}
					}
					spans = std::move(merged);
				}

				void add(std::vector<Span> &spans, std::string text, std::uint32_t style, const std::string &href)
				{
					if (text.empty())
					{
						return;
					}
					spans.push_back(Span{std::move(text), style | m_htmlStyles, href});
				}

				void convertInline(cmark_node *node, std::uint32_t style, const std::string &href, std::vector<Span> &spans)
				{
					auto children = [&](std::uint32_t extra, const std::string &link)
					{
						for (cmark_node *c = cmark_node_first_child(node); c; c = cmark_node_next(c))
						{
							convertInline(c, style | extra, link, spans);
						}
					};
					switch (cmark_node_get_type(node))
					{
						case CMARK_NODE_TEXT:
							add(spans, literal(node), style, href);
							return;
						case CMARK_NODE_SOFTBREAK:
							add(spans, "\n", style & ~style::kCode, href);
							return;
						case CMARK_NODE_LINEBREAK:
							spans.push_back(Span{"\n", style::kHardBreak, std::string()});
							return;
						case CMARK_NODE_CODE:
							add(spans, literal(node), style | style::kCode, href);
							return;
						case CMARK_NODE_EMPH:
							children(style::kItalic, href);
							return;
						case CMARK_NODE_STRONG:
							children(style::kBold, href);
							return;
						case CMARK_NODE_LINK:
						{
							const char *url = cmark_node_get_url(node);
							const char *title = cmark_node_get_title(node);
							if (title && *title)
							{
								spans.push_back(Span{renderCommonmark(node), style::kRaw, std::string()});
								return;
							}
							children(style::kNone, url ? url : "");
							return;
						}
						case CMARK_NODE_HTML_INLINE:
						{
							std::string const html = literal(node);
							bool closing = false;
							if (std::uint32_t const mapped = styleForHtmlTag(html, closing))
							{
								if (closing)
								{
									m_htmlStyles &= ~mapped;
								}
								else
								{
									m_htmlStyles |= mapped;
								}
								return;
							}
							spans.push_back(Span{html, style::kRaw, std::string()});
							return;
						}
						default:
							break;
					}
					if (typeName(node) == "strikethrough")
					{
						children(style::kStrike, href);
						return;
					}
					spans.push_back(Span{renderCommonmark(node), style::kRaw, std::string()});
				}
				std::vector<std::string> m_lines;
				Document m_doc;
				PendingItem m_pending;
				std::uint32_t m_htmlStyles = style::kNone;
		};
	}

	Document parse(std::string_view markdown)
	{
		cmark_gfm_core_extensions_ensure_registered();
		std::unique_ptr<cmark_parser, ParserDeleter> const parser(cmark_parser_new(CMARK_OPT_DEFAULT | CMARK_OPT_FOOTNOTES));
		for (const char *name : {"table", "strikethrough", "tasklist"})
		{
			if (cmark_syntax_extension *ext = cmark_find_syntax_extension(name))
			{
				cmark_parser_attach_syntax_extension(parser.get(), ext);
			}
		}
		if (markdown.size() >= 3 && std::memcmp(markdown.data(), "\xEF\xBB\xBF", 3) == 0)
		{
			markdown.remove_prefix(3);
		}
		cmark_parser_feed(parser.get(), markdown.data(), markdown.size());
		std::unique_ptr<cmark_node, NodeDeleter> const root(cmark_parser_finish(parser.get()));
		Converter converter(markdown);
		return converter.convert(root.get());
	}
}
