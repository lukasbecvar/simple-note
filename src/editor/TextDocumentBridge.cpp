#include "editor/TextDocumentBridge.h"
#include <QFont>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QtGlobal>
#include <algorithm>
#include <vector>

namespace sn::editor
{
	using markdown::BlockKind;
	using markdown::ListKind;
	using markdown::TaskState;
	namespace md = markdown;

	namespace
	{
		QString toQString(const std::string &s)
		{
			return QString::fromStdString(s);
		}

		std::string toStd(const QString &s)
		{
			return s.toStdString();
		}

		QString withLineSeparators(const std::string &text)
		{
			QString s = toQString(text);
			s.replace(QLatin1Char('\n'), QChar(QChar::LineSeparator));
			return s;
		}

		QTextListFormat::Style bulletStyle(int level)
		{
			switch ((std::max(level, 1) - 1) % 3)
			{
				case 0:
					return QTextListFormat::ListDisc;
				case 1:
					return QTextListFormat::ListCircle;
				default:
					return QTextListFormat::ListSquare;
			}
		}

		QTextListFormat listFormatFor(const BlockInfo &info)
		{
			QTextListFormat format;
			format.setIndent(std::max(1, info.listLevel));
			if (info.task != TaskState::None)
			{
				// no marker, the editor draws its own checkbox
				format.setStyle(QTextListFormat::ListStyleUndefined);
			}
			else if (info.list == ListKind::Ordered)
			{
				format.setStyle(QTextListFormat::ListDecimal);
				format.setStart(info.listStart);
			}
			else
			{
				format.setStyle(bulletStyle(info.listLevel));
			}
			return format;
		}

		bool isOrderedStyle(QTextListFormat::Style style)
		{
			switch (style)
			{
				case QTextListFormat::ListDecimal:
				case QTextListFormat::ListLowerAlpha:
				case QTextListFormat::ListUpperAlpha:
				case QTextListFormat::ListLowerRoman:
				case QTextListFormat::ListUpperRoman:
					return true;
				default:
					return false;
			}
		}

		void removeFromList(const QTextBlock &block, int indent)
		{
			if (QTextList *list = block.textList())
			{
				list->remove(block);
			}
			QTextCursor cursor(block);
			QTextBlockFormat format = block.blockFormat();
			format.setIndent(indent);
			format.setObjectIndex(-1);
			cursor.setBlockFormat(format);
		}
	}

	BlockInfo blockInfo(const QTextBlock &block)
	{
		BlockInfo info;
		const QTextBlockFormat format = block.blockFormat();

		if (format.hasProperty(prop::kBlockKind))
		{
			info.kind = static_cast<BlockKind>(format.intProperty(prop::kBlockKind));
		}
		if (format.headingLevel() > 0)
		{
			info.kind = BlockKind::Heading;
			info.headingLevel = std::clamp(format.headingLevel(), 1, 6);
		}
		else if (info.kind == BlockKind::Heading)
		{
			info.kind = BlockKind::Paragraph;
		}
		if (info.kind == BlockKind::Paragraph && format.hasProperty(QTextFormat::BlockCodeFence))
		{
			info.kind = BlockKind::CodeBlock; // pasted code block
		}
		info.codeInfo = format.stringProperty(QTextFormat::BlockCodeLanguage);
		info.quoteDepth = std::max(0, format.intProperty(QTextFormat::BlockQuoteLevel));

		if (format.hasProperty(prop::kListKind))
		{
			info.list = static_cast<ListKind>(format.intProperty(prop::kListKind));
			info.listLevel = std::max(1, format.intProperty(prop::kListLevel));
			info.listStart = format.hasProperty(prop::kListStart) ? format.intProperty(prop::kListStart) : 1;
		}
		else if (const QTextList *list = block.textList())
		{
			// list from pasted rich text
			info.list = isOrderedStyle(list->format().style()) ? ListKind::Ordered : ListKind::Bullet;
			info.listLevel = std::max(1, list->format().indent());
		}
		if (info.isListItem() && format.hasProperty(prop::kTask))
		{
			info.task = static_cast<TaskState>(format.intProperty(prop::kTask));
		}
		else if (info.isListItem())
		{
			// pasted checklist
			switch (format.marker())
			{
				case QTextBlockFormat::MarkerType::Checked:
					info.task = TaskState::Checked;
					break;
				case QTextBlockFormat::MarkerType::Unchecked:
					info.task = TaskState::Unchecked;
					break;
				default:
					break;
			}
		}
		else
		{
			info.indent = std::max(0, format.indent());
		}
		return info;
	}

	QTextBlockFormat blockFormatFor(const BlockInfo &info, const EditorTheme &theme)
	{
		QTextBlockFormat f;
		f.setProperty(prop::kBlockKind, static_cast<int>(info.kind));
		if (info.kind == BlockKind::Heading)
		{
			f.setHeadingLevel(std::clamp(info.headingLevel, 1, 6));
		}
		if (info.isListItem())
		{
			f.setProperty(prop::kListKind, static_cast<int>(info.list));
			f.setProperty(prop::kListLevel, std::max(1, info.listLevel));
			if (info.list == ListKind::Ordered && info.listStart != 1)
			{
				f.setProperty(prop::kListStart, info.listStart);
			}
			if (info.task != TaskState::None)
			{
				f.setProperty(prop::kTask, static_cast<int>(info.task));
			}
			f.setIndent(0);
		}
		else
		{
			f.setIndent(std::max(0, info.indent));
		}
		if (info.quoteDepth > 0)
		{
			f.setProperty(QTextFormat::BlockQuoteLevel, info.quoteDepth);
		}

		int left = info.quoteDepth * theme.quoteIndent;
		int top = 0;
		int bottom = theme.paragraphSpacing;
		qreal lineHeight = 118;

		switch (info.kind)
		{
			case BlockKind::Heading:
				top = info.headingLevel <= 2 ? 16 : 10;
				bottom = info.headingLevel <= 2 ? 8 : 6;
				lineHeight = 120;
				break;
			case BlockKind::CodeBlock:
			case BlockKind::Raw:
				// background drawn by the editor (rounded, with padding)
				f.setProperty(QTextFormat::BlockCodeFence, QVariant::fromValue(QChar(u'`')));
				if (!info.codeInfo.isEmpty())
				{
					f.setProperty(QTextFormat::BlockCodeLanguage, info.codeInfo);
				}
				left += 2;
				f.setRightMargin(2);
				top = 14;
				bottom = 22;
				lineHeight = 135;
				break;
			case BlockKind::Rule:
				// line drawn by the editor
				top = 4;
				bottom = 14;
				lineHeight = 100;
				break;
			case BlockKind::Paragraph:
				break;
		}
		if (info.isListItem())
		{
			bottom = theme.listItemSpacing;
			if (info.kind == BlockKind::Paragraph)
			{
				lineHeight = 118;
			}
		}

		f.setLeftMargin(left);
		f.setTopMargin(top);
		f.setBottomMargin(bottom);
		f.setLineHeight(lineHeight, QTextBlockFormat::ProportionalHeight);
		return f;
	}

	void applyBlockInfo(QTextCursor &cursor, const BlockInfo &info, const EditorTheme &theme)
	{
		cursor.setBlockFormat(blockFormatFor(info, theme));
	}

	std::uint32_t styleOf(const QTextCharFormat &format, const BlockInfo &block)
	{
		if (block.kind == BlockKind::CodeBlock || block.kind == BlockKind::Raw)
		{
			return md::style::kNone;
		}

		std::uint32_t style = md::style::kNone;
		if (format.boolProperty(prop::kRawInline))
		{
			style |= md::style::kRaw;
		}
		if (format.boolProperty(prop::kInlineCode) || format.fontFixedPitch())
		{
			style |= md::style::kCode;
		}
		if (block.kind != BlockKind::Heading && format.hasProperty(QTextFormat::FontWeight) && format.fontWeight() >= QFont::DemiBold)
		{
			style |= md::style::kBold;
		}
		if (format.fontItalic())
		{
			style |= md::style::kItalic;
		}
		if (format.fontStrikeOut())
		{
			style |= md::style::kStrike;
		}
		if (format.fontUnderline() && !format.isAnchor())
		{
			style |= md::style::kUnderline;
		}
		if (format.boolProperty(prop::kHardBreak))
		{
			style |= md::style::kHardBreak;
		}
		return style;
	}

	QTextCharFormat charFormatFor(std::uint32_t style, const QString &href, const BlockInfo &block, const EditorTheme &theme)
	{
		QTextCharFormat f;
		if (block.kind == BlockKind::CodeBlock || block.kind == BlockKind::Raw)
		{
			f.setFontFamilies({theme.monoFamily});
			f.setFontFixedPitch(true);
			f.setFontStyleHint(QFont::Monospace);
			f.setProperty(QTextFormat::FontPixelSize, theme.codePixelSize);
			f.setForeground(block.kind == BlockKind::Raw ? theme.secondary : theme.codeText);
			return f;
		}

		if (block.kind == BlockKind::Heading)
		{
			f.setProperty(QTextFormat::FontPixelSize, theme.headingPixelSize[std::clamp(block.headingLevel, 1, 6) - 1]);
			f.setFontWeight(QFont::DemiBold);
		}
		if (block.quoteDepth > 0)
		{
			f.setForeground(theme.secondary);
		}
		if (block.task == TaskState::Checked)
		{
			f.setForeground(theme.muted);
		}

		if (style & md::style::kBold)
		{
			f.setFontWeight(QFont::Bold);
		}
		if (style & md::style::kItalic)
		{
			f.setFontItalic(true);
		}
		if (style & md::style::kStrike)
		{
			f.setFontStrikeOut(true);
		}
		if (style & md::style::kUnderline)
		{
			f.setFontUnderline(true);
		}
		if (style & md::style::kCode)
		{
			f.setProperty(prop::kInlineCode, true);
			f.setFontFamilies({theme.monoFamily});
			f.setFontFixedPitch(true);
			f.setFontStyleHint(QFont::Monospace);
			if (block.kind != BlockKind::Heading)
			{
				f.setProperty(QTextFormat::FontPixelSize, theme.codePixelSize);
			}
			f.setForeground(theme.codeText);
			f.setBackground(theme.codeBackground);
		}
		if (style & md::style::kRaw)
		{
			f.setProperty(prop::kRawInline, true);
			f.setForeground(theme.secondary);
		}
		if (style & md::style::kHardBreak)
		{
			f.setProperty(prop::kHardBreak, true);
		}
		if (!href.isEmpty())
		{
			f.setAnchor(true);
			f.setAnchorHref(href);
			f.setForeground(theme.accent);
		}
		return f;
	}

	void normalizeBlock(const QTextBlock &block, const EditorTheme &theme, const BlockInfo *previous)
	{
		const BlockInfo info = blockInfo(block);
		const BlockInfo &readAs = previous ? *previous : info;
		QTextCursor cursor(block);

		const QTextCharFormat blockChar = charFormatFor(md::style::kNone, QString(), info, theme);
		if (block.charFormat() != blockChar)
		{
			cursor.setBlockCharFormat(blockChar);
		}

		struct Range
		{
			int start = 0;
			int length = 0;
			QTextCharFormat format;
		};

		std::vector<Range> ranges;
		for (auto it = block.begin(); !it.atEnd(); ++it)
		{
			const QTextFragment fragment = it.fragment();
			if (!fragment.isValid())
			{
				continue;
			}
			const QTextCharFormat current = fragment.charFormat();
			const QString href = current.isAnchor() ? current.anchorHref() : QString();
			QTextCharFormat const wanted = charFormatFor(styleOf(current, readAs), href, info, theme);
			if (current.isImageFormat())
			{
				continue;
			}
			if (current != wanted)
			{
				ranges.push_back({fragment.position(), fragment.length(), wanted});
			}
		}
		for (const auto &range : ranges)
		{
			cursor.setPosition(range.start);
			cursor.setPosition(range.start + range.length, QTextCursor::KeepAnchor);
			cursor.setCharFormat(range.format);
		}
	}

	void syncLists(QTextDocument *document, const EditorTheme &theme)
	{
		struct Level
		{
			QTextList *list = nullptr;
			ListKind kind = ListKind::None;
			bool task = false;
		};

		std::vector<Level> levels;
		int previousQuote = -1;

		for (QTextBlock block = document->begin(); block.isValid(); block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			if (info.quoteDepth != previousQuote)
			{
				levels.clear();
			}
			previousQuote = info.quoteDepth;

			if (!info.isListItem())
			{
				if (block.textList())
				{
					removeFromList(block, info.indent);
				}
				levels.resize(std::min<std::size_t>(levels.size(), static_cast<std::size_t>(info.indent)));
				continue;
			}

			const int level = std::clamp(info.listLevel, 1, static_cast<int>(levels.size()) + 1);
			levels.resize(static_cast<std::size_t>(level));
			Level &slot = levels[static_cast<std::size_t>(level - 1)];
			BlockInfo effective = info;
			effective.listLevel = level;
			const QTextListFormat wantedFormat = listFormatFor(effective);

			const bool task = info.task != TaskState::None;
			if (slot.list && slot.kind == info.list && slot.task == task)
			{
				if (block.textList() != slot.list)
				{
					if (block.textList())
					{
						removeFromList(block, 0);
					}
					slot.list->add(block);
				}
			}
			else
			{
				QTextList *current = block.textList();
				const bool reusable = current && current->item(0) == block && current->format().style() == wantedFormat.style() && current->format().indent() == wantedFormat.indent();
				if (reusable)
				{
					// an unneeded change ends up in the undo history and drags the cursor to this list
					if (current->format() != wantedFormat)
					{
						current->setFormat(wantedFormat);
					}
					slot.list = current;
				}
				else
				{
					if (current)
					{
						removeFromList(block, 0);
					}
					QTextCursor cursor(block);
					slot.list = cursor.createList(wantedFormat);
				}
				slot.kind = info.list;
				slot.task = task;
			}
			// tight items, the last item of a list gets paragraph spacing
			const QTextBlock next = block.next();
			const bool lastItem = !next.isValid() || !blockInfo(next).isListItem() || blockInfo(next).quoteDepth != info.quoteDepth;
			const int bottom = lastItem ? theme.paragraphSpacing : theme.listItemSpacing;
			if (block.blockFormat().indent() != 0 || block.blockFormat().bottomMargin() != bottom)
			{
				QTextCursor cursor(block);
				QTextBlockFormat format = block.blockFormat();
				format.setIndent(0);
				format.setBottomMargin(bottom);
				cursor.setBlockFormat(format);
			}
		}
	}

	namespace
	{
		BlockInfo infoFromBlock(const md::Block &block)
		{
			BlockInfo info;
			info.kind = block.kind;
			info.headingLevel = block.headingLevel;
			info.list = block.list;
			info.task = block.task;
			info.listLevel = block.isListItem() ? std::max(1, block.indent) : 0;
			info.indent = block.isListItem() ? 0 : block.indent;
			info.listStart = block.listStart;
			info.quoteDepth = block.quoteDepth;
			info.codeInfo = toQString(block.info);
			return info;
		}
	}

	void loadDocument(QTextDocument *document, const md::Document &markdown, const EditorTheme &theme)
	{
		const bool undo = document->isUndoRedoEnabled();
		document->setUndoRedoEnabled(false);
		document->clear();

		QTextCursor cursor(document);
		cursor.beginEditBlock();

		bool first = true;
		auto startBlock = [&](const BlockInfo &info)
		{
			const QTextBlockFormat blockFormat = blockFormatFor(info, theme);
			const QTextCharFormat charFormat = charFormatFor(md::style::kNone, QString(), info, theme);
			if (first)
			{
				cursor.setBlockFormat(blockFormat);
				cursor.setBlockCharFormat(charFormat);
				first = false;
			}
			else
			{
				cursor.insertBlock(blockFormat, charFormat);
			}
		};

		for (const md::Block &block : markdown.blocks)
		{
			const BlockInfo info = infoFromBlock(block);
			startBlock(info);
			switch (block.kind)
			{
				case BlockKind::CodeBlock:
				case BlockKind::Raw:
					cursor.insertText(withLineSeparators(block.text), charFormatFor(md::style::kNone, QString(), info, theme));
					break;
				case BlockKind::Rule:
					break;
				case BlockKind::Paragraph:
				case BlockKind::Heading:
					for (const md::Span &span : block.spans)
					{
						const QTextCharFormat format = charFormatFor(span.style, toQString(span.href), info, theme);
						cursor.insertText(withLineSeparators(span.text), format);
					}
					break;
			}
		}
		if (first)
		{
			BlockInfo const paragraph;
			startBlock(paragraph);
		}

		syncLists(document, theme);
		cursor.endEditBlock();
		document->setUndoRedoEnabled(undo);
		document->clearUndoRedoStacks();
		document->setModified(false);
	}

	md::Document readDocument(const QTextDocument *document)
	{
		md::Document result;
		for (QTextBlock block = document->begin(); block.isValid(); block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			md::Block out;
			out.kind = info.kind;
			out.headingLevel = info.headingLevel;
			out.list = info.list;
			out.task = info.task;
			out.listStart = info.listStart;
			out.indent = info.depth();
			out.quoteDepth = info.quoteDepth;
			out.info = toStd(info.codeInfo);

			if (info.kind == BlockKind::CodeBlock || info.kind == BlockKind::Raw)
			{
				QString text = block.text();
				text.replace(QChar(QChar::LineSeparator), QLatin1Char('\n'));
				text.remove(QChar(QChar::ObjectReplacementCharacter));
				out.text = toStd(text);
				result.blocks.push_back(std::move(out));
				continue;
			}

			if (info.kind == BlockKind::Rule)
			{
				result.blocks.push_back(out);
				if (block.text().trimmed().isEmpty())
				{
					continue;
				}
				// text typed into a separator becomes a paragraph after it
				out = md::Block{};
				out.quoteDepth = info.quoteDepth;
				out.indent = info.depth();
			}

			std::vector<md::Span> spans;
			auto push = [&](const QString &text, std::uint32_t style, const QString &href)
			{
				if (text.isEmpty())
				{
					return;
				}
				const std::string utf8 = toStd(text);
				const std::string link = toStd(href);
				if (!spans.empty() && spans.back().style == style && spans.back().href == link && !(style & (md::style::kHardBreak | md::style::kCode | md::style::kRaw)))
				{
					spans.back().text += utf8;
				}
				else
				{
					spans.push_back(md::Span{utf8, style, link});
				}
			};

			for (auto it = block.begin(); !it.atEnd(); ++it)
			{
				const QTextFragment fragment = it.fragment();
				if (!fragment.isValid())
				{
					continue;
				}
				const QTextCharFormat format = fragment.charFormat();
				const std::uint32_t style = styleOf(format, info) & ~md::style::kHardBreak;
				const QString href = format.isAnchor() ? format.anchorHref() : QString();
				const bool hard = format.boolProperty(prop::kHardBreak);

				QString chunk;
				for (const QChar ch : fragment.text())
				{
					if (ch == QChar::LineSeparator)
					{
						push(chunk, style, href);
						chunk.clear();
						if (hard)
						{
							spans.push_back(md::Span{"\n", md::style::kHardBreak, std::string()});
						}
						else
						{
							push(QStringLiteral("\n"), style & ~(md::style::kCode | md::style::kRaw), href);
						}
						continue;
					}
					if (ch == QChar::ObjectReplacementCharacter || ch == QChar::ParagraphSeparator)
					{
						continue;
					}
					chunk += ch;
				}
				push(chunk, style, href);
			}
			out.spans = std::move(spans);
			result.blocks.push_back(std::move(out));
		}
		return result;
	}
}
