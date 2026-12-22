#include "editor/EditorController.h"
#include "markdown/MarkdownParser.h"
#include "markdown/MarkdownSerializer.h"
#include <QFontDatabase>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVariantMap>
#include <functional>

namespace sn::editor
{
	using markdown::BlockKind;
	using markdown::ListKind;
	using markdown::TaskState;
	namespace md = markdown;

	namespace
	{
		bool sameInfo(const BlockInfo &a, const BlockInfo &b)
		{
			return a.kind == b.kind && a.headingLevel == b.headingLevel && a.list == b.list && a.task == b.task && a.listLevel == b.listLevel && a.indent == b.indent && a.listStart == b.listStart && a.quoteDepth == b.quoteDepth && a.codeInfo == b.codeInfo;
		}

		bool isTextKind(BlockKind kind)
		{
			return kind == BlockKind::Paragraph || kind == BlockKind::Heading;
		}

		int blockEnd(const QTextBlock &block)
		{
			return block.position() + block.length() - 1;
		}

		BlockInfo paragraphLike(const BlockInfo &from)
		{
			BlockInfo info;
			info.quoteDepth = from.quoteDepth;
			info.indent = from.depth();
			return info;
		}

		// qt forgets a caret at the start of the changed line and undo lands on the next one, a text edit there is remembered
		void pinCaret(QTextCursor cursor)
		{
			if (!cursor.atBlockStart())
			{
				return;
			}
			cursor.insertText(QStringLiteral(" "));
			cursor.deletePreviousChar();
		}

		// marks changes as made by the controller itself
		class Applying
		{
			public:
				explicit Applying(bool &flag): m_flag(flag), m_previous(flag) { m_flag = true; }
				~Applying() { m_flag = m_previous; }
				Applying(const Applying &) = delete;
				Applying &operator=(const Applying &) = delete;

			private:
				bool &m_flag;
				bool m_previous = false;
		};
	}

	EditorController::EditorController(QObject *parent): QObject(parent)
	{
		const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		if (!fixed.family().isEmpty())
		{
			m_theme.monoFamily = fixed.family();
		}
	}

	void EditorController::attach(QQuickTextDocument *document)
	{
		setDocument(document ? document->textDocument() : nullptr);
	}

	void EditorController::setDocument(QTextDocument *document)
	{
		if (m_document == document)
		{
			return;
		}
		if (m_document)
		{
			disconnect(m_document, nullptr, this, nullptr);
		}
		m_document = document;
		if (m_document)
		{
			// contentsChange is only emitted once the document has a layout
			m_document->documentLayout();
			m_document->setIndentWidth(26);
			m_document->setDocumentMargin(0);
			connect(m_document, &QTextDocument::contentsChange, this, &EditorController::onContentsChange);
		}
		updateState();
		scheduleDecorations();
		emit documentChanged();
	}

	void EditorController::setPlainTextMode(bool plain)
	{
		if (m_plainText == plain)
		{
			return;
		}
		m_plainText = plain;
		emit plainTextChanged();
	}

	QTextBlockFormat EditorController::plainBlockFormat() const
	{
		QTextBlockFormat format;
		format.setLineHeight(118, QTextBlockFormat::ProportionalHeight);
		return format;
	}

	QTextCharFormat EditorController::plainCharFormat() const
	{
		// a markdown paragraph without inline style
		return charFormatFor(md::style::kNone, QString(), BlockInfo{}, m_theme);
	}

	void EditorController::loadPlainText(const QString &text)
	{
		if (!m_document)
		{
			return;
		}
		setPlainTextMode(true);
		m_pendingActive = false;
		m_decorations.clear();
		emit decorationsChanged();
		{
			Applying const guard(m_loading);
			m_document->setPlainText(text);
			QTextCursor cursor(m_document);
			cursor.select(QTextCursor::Document);
			cursor.setBlockFormat(plainBlockFormat());
			cursor.setCharFormat(plainCharFormat());
			m_document->clearUndoRedoStacks();
		}
		m_cursor = m_selectionStart = m_selectionEnd = 0;
		updateState();
		updateDecorations();
	}

	QString EditorController::toPlainText() const
	{
		return m_document ? m_document->toPlainText() : QString();
	}

	QString EditorController::text() const
	{
		return m_plainText ? toPlainText() : toMarkdown();
	}

	void EditorController::loadMarkdown(const QString &markdown)
	{
		if (!m_document)
		{
			return;
		}
		setPlainTextMode(false);
		m_pendingActive = false;
		// old decoration positions must not apply to the new text
		m_decorations.clear();
		emit decorationsChanged();
		{
			Applying const guard(m_loading);
			loadDocument(m_document, md::parse(markdown.toStdString()), m_theme);
		}
		m_cursor = m_selectionStart = m_selectionEnd = 0;
		updateState();
		updateDecorations();
	}

	QString EditorController::toMarkdown() const
	{
		if (!m_document)
		{
			return {};
		}
		return QString::fromStdString(md::serialize(readDocument(m_document)));
	}

	void EditorController::setSelection(int cursorPosition, int selectionStart, int selectionEnd)
	{
		m_cursor = cursorPosition;
		m_selectionStart = std::min(selectionStart, selectionEnd);
		m_selectionEnd = std::max(selectionStart, selectionEnd);
		if (m_pendingActive && (m_selectionStart != m_selectionEnd || m_cursor < m_pendingStart || m_cursor > m_pendingEnd + 1))
		{
			m_pendingActive = false;
		}
		updateState();
	}

	// edit blocks have to start here, undo puts the cursor back where the block was opened
	QTextCursor EditorController::caret() const
	{
		QTextCursor cursor(m_document);
		cursor.setPosition(std::clamp(m_cursor, 0, m_document->characterCount() - 1));
		return cursor;
	}

	QTextCursor EditorController::selectionCursor() const
	{
		QTextCursor cursor(m_document);
		const int max = m_document->characterCount() - 1;
		if (m_selectionStart != m_selectionEnd)
		{
			cursor.setPosition(std::clamp(m_selectionStart, 0, max));
			cursor.setPosition(std::clamp(m_selectionEnd, 0, max), QTextCursor::KeepAnchor);
		}
		else
		{
			cursor.setPosition(std::clamp(m_cursor, 0, max));
		}
		return cursor;
	}

	QList<QTextBlock> EditorController::selectedBlocks() const
	{
		QList<QTextBlock> blocks;
		if (!m_document)
		{
			return blocks;
		}
		const QTextCursor cursor = selectionCursor();
		QTextBlock block = m_document->findBlock(cursor.selectionStart());
		const QTextBlock last = m_document->findBlock(cursor.selectionEnd());
		while (block.isValid())
		{
			blocks << block;
			if (block == last)
			{
				break;
			}
			block = block.next();
		}
		return blocks;
	}

	int EditorController::listKind() const
	{
		switch (m_currentBlock.list)
		{
			case ListKind::Bullet:
				return static_cast<int>(m_currentBlock.task != TaskState::None ? ListType::CheckList : ListType::BulletList);
			case ListKind::Ordered:
				return static_cast<int>(ListType::NumberedList);
			default:
				return static_cast<int>(ListType::NoList);
		}
	}

	void EditorController::updateState()
	{
		std::uint32_t style = 0;
		QString href;
		BlockInfo info;
		if (m_document)
		{
			QTextCursor cursor(m_document);
			const int max = m_document->characterCount() - 1;
			const int position = m_selectionStart != m_selectionEnd ? m_selectionStart + 1 : m_cursor;
			cursor.setPosition(std::clamp(position, 0, max));
			info = blockInfo(cursor.block());
			const QTextCharFormat format = cursor.charFormat();
			style = styleOf(format, info);
			href = format.isAnchor() ? format.anchorHref() : QString();
		}
		if (m_pendingActive)
		{
			style = (style & ~(md::style::kEmphasisMask | md::style::kCode)) | m_pendingStyle;
		}

		m_currentStyle = style;
		m_currentLink = href;
		m_currentBlock = info;
		emit formatChanged();
	}

	void EditorController::finishStructuralChange()
	{
		updateState();
		scheduleDecorations();
	}

	void EditorController::modifyBlocks(const std::function<void(BlockInfo &)> &change)
	{
		if (!m_document)
		{
			return;
		}
		Applying const guard(m_applying);
		QTextCursor edit = caret();
		edit.beginEditBlock();
		bool changed = false;
		for (const QTextBlock &block : selectedBlocks())
		{
			BlockInfo info = blockInfo(block);
			const BlockInfo before = info;
			change(info);
			if (sameInfo(before, info))
			{
				continue;
			}
			if (!changed)
			{
				pinCaret(edit);
				changed = true;
			}
			QTextCursor cursor(block);
			cursor.setBlockFormat(blockFormatFor(info, m_theme));
			normalizeBlock(block, m_theme, &before);
		}
		syncLists(m_document, m_theme);
		edit.endEditBlock();
		finishStructuralChange();
	}

	void EditorController::toggleStyle(int style)
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		const auto flag = static_cast<std::uint32_t>(style);
		QTextCursor const selection = selectionCursor();

		if (!selection.hasSelection())
		{
			const std::uint32_t base = m_pendingActive ? m_pendingStyle : (m_currentStyle & (md::style::kEmphasisMask | md::style::kCode));
			m_pendingStyle = base ^ flag;
			m_pendingActive = true;
			m_pendingStart = m_pendingEnd = m_cursor;
			updateState();
			return;
		}

		struct Piece
		{
			int start = 0;
			int end = 0;
			std::uint32_t style = 0;
			QString href;
			BlockInfo info;
		};

		std::vector<Piece> pieces;
		const int from = selection.selectionStart();
		const int to = selection.selectionEnd();
		bool allHave = true;
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			if (!isTextKind(info.kind))
			{
				continue;
			}
			for (auto it = block.begin(); !it.atEnd(); ++it)
			{
				const QTextFragment fragment = it.fragment();
				const int start = std::max(from, fragment.position());
				const int end = std::min(to, fragment.position() + fragment.length());
				if (start >= end)
				{
					continue;
				}
				const QTextCharFormat format = fragment.charFormat();
				const std::uint32_t s = styleOf(format, info);
				if (!(s & flag) && !(flag == md::style::kBold && info.kind == BlockKind::Heading))
				{
					allHave = false;
				}
				pieces.push_back({start, end, s, format.isAnchor() ? format.anchorHref() : QString(), info});
			}
		}
		if (pieces.empty())
		{
			return;
		}

		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		for (const Piece &piece : pieces)
		{
			const std::uint32_t s = allHave ? (piece.style & ~flag) : (piece.style | flag);
			cursor.setPosition(piece.start);
			cursor.setPosition(piece.end, QTextCursor::KeepAnchor);
			cursor.setCharFormat(charFormatFor(s, piece.href, piece.info, m_theme));
		}
		cursor.endEditBlock();
		updateState();
	}

	void EditorController::clearFormatting()
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		QTextCursor const selection = selectionCursor();
		if (!selection.hasSelection())
		{
			m_pendingActive = true;
			m_pendingStyle = 0;
			m_pendingStart = m_pendingEnd = m_cursor;
			updateState();
			return;
		}
		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		const int from = selection.selectionStart();
		const int to = selection.selectionEnd();
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			const int start = std::max(from, block.position());
			const int end = std::min(to, blockEnd(block));
			if (start >= end)
			{
				continue;
			}
			cursor.setPosition(start);
			cursor.setPosition(end, QTextCursor::KeepAnchor);
			cursor.setCharFormat(charFormatFor(md::style::kNone, QString(), info, m_theme));
		}
		cursor.endEditBlock();
		updateState();
	}

	void EditorController::setHeading(int level)
	{
		if (m_plainText)
		{
			return;
		}
		const QList<QTextBlock> blocks = selectedBlocks();
		bool allSame = level > 0;
		for (const QTextBlock &block : blocks)
		{
			const BlockInfo info = blockInfo(block);
			if (info.kind != BlockKind::Heading || info.headingLevel != level)
			{
				allSame = false;
			}
		}
		modifyBlocks(
			[&](BlockInfo &info)
			{
				if (!isTextKind(info.kind))
				{
					return;
				}
				if (level <= 0 || allSame)
				{
					info.kind = BlockKind::Paragraph;
					info.headingLevel = 0;
				}
				else
				{
					info.kind = BlockKind::Heading;
					info.headingLevel = std::clamp(level, 1, 6);
				}
			}
		);
	}

	void EditorController::toggleList(int typeValue)
	{
		if (m_plainText)
		{
			return;
		}
		const auto type = static_cast<ListType>(typeValue);
		const QList<QTextBlock> blocks = selectedBlocks();
		bool allSame = true;
		for (const QTextBlock &block : blocks)
		{
			const BlockInfo info = blockInfo(block);
			const bool same =
				(type == ListType::BulletList && info.list == ListKind::Bullet && info.task == TaskState::None) || (type == ListType::NumberedList && info.list == ListKind::Ordered) || (type == ListType::CheckList && info.task != TaskState::None);
			if (!same && isTextKind(info.kind))
			{
				allSame = false;
			}
		}
		modifyBlocks(
			[&](BlockInfo &info)
			{
				if (!isTextKind(info.kind))
				{
					return;
				}
				if (type == ListType::NoList || allSame)
				{
					if (info.isListItem())
					{
						info.indent = info.listLevel - 1;
						info.list = ListKind::None;
						info.task = TaskState::None;
						info.listLevel = 0;
					}
					return;
				}
				if (!info.isListItem())
				{
					info.listLevel = info.indent + 1;
				}
				info.list = type == ListType::NumberedList ? ListKind::Ordered : ListKind::Bullet;
				if (type == ListType::CheckList)
				{
					info.task = info.task == TaskState::None ? TaskState::Unchecked : info.task;
				}
				else
				{
					info.task = TaskState::None;
				}
				if (info.kind == BlockKind::Heading && type != ListType::NoList)
				{
					info.kind = BlockKind::Paragraph, info.headingLevel = 0;
				}
			}
		);
	}

	void EditorController::toggleQuote()
	{
		if (m_plainText)
		{
			return;
		}
		bool allQuoted = true;
		for (const QTextBlock &block : selectedBlocks())
		{
			if (blockInfo(block).quoteDepth == 0)
			{
				allQuoted = false;
			}
		}
		modifyBlocks([&](BlockInfo &info) { info.quoteDepth = allQuoted ? 0 : std::max(1, info.quoteDepth); });
	}

	void EditorController::toggleCodeBlock()
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		const QList<QTextBlock> blocks = selectedBlocks();
		if (blocks.isEmpty())
		{
			return;
		}

		const BlockInfo first = blockInfo(blocks.first());
		if (first.kind == BlockKind::CodeBlock)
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

		// merge the selected blocks into one code block
		QStringList lines;
		for (const QTextBlock &block : blocks)
		{
			lines << block.text();
		}

		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		pinCaret(cursor);
		cursor.setPosition(blocks.first().position());
		cursor.setPosition(blockEnd(blocks.last()), QTextCursor::KeepAnchor);
		cursor.removeSelectedText();
		BlockInfo info = paragraphLike(first);
		info.kind = BlockKind::CodeBlock;
		cursor.setBlockFormat(blockFormatFor(info, m_theme));
		const QTextCharFormat format = charFormatFor(md::style::kNone, QString(), info, m_theme);
		cursor.setBlockCharFormat(format);
		cursor.insertText(lines.join(QChar(QChar::LineSeparator)), format);
		syncLists(m_document, m_theme);
		cursor.endEditBlock();
		finishStructuralChange();
	}

	void EditorController::insertRule()
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		Applying const guard(m_applying);
		QTextCursor cursor = selectionCursor();
		cursor.beginEditBlock();
		pinCaret(caret());
		QTextBlock const block = cursor.block();
		const BlockInfo current = blockInfo(block);
		BlockInfo rule;
		rule.kind = BlockKind::Rule;
		rule.quoteDepth = current.quoteDepth;
		const BlockInfo paragraph = paragraphLike(BlockInfo{});

		if (block.text().isEmpty() && current.kind == BlockKind::Paragraph && !current.isListItem())
		{
			cursor.setBlockFormat(blockFormatFor(rule, m_theme));
		}
		else
		{
			cursor.setPosition(blockEnd(block));
			cursor.insertBlock(blockFormatFor(rule, m_theme), charFormatFor(md::style::kNone, QString(), rule, m_theme));
		}
		cursor.insertBlock(blockFormatFor(paragraph, m_theme), charFormatFor(md::style::kNone, QString(), paragraph, m_theme));
		syncLists(m_document, m_theme);
		cursor.endEditBlock();
		finishStructuralChange();
	}

	QTextCursor EditorController::linkRange(int position) const
	{
		QTextCursor cursor(m_document);
		const QTextBlock block = m_document->findBlock(position);
		QString href;
		for (auto it = block.begin(); !it.atEnd(); ++it)
		{
			const QTextFragment fragment = it.fragment();
			if (position >= fragment.position() && position <= fragment.position() + fragment.length() && fragment.charFormat().isAnchor())
			{
				href = fragment.charFormat().anchorHref();
				if (position < fragment.position() + fragment.length())
				{
					break;
				}
			}
		}
		if (href.isEmpty())
		{
			return {};
		}
		int start = -1;
		int end = -1;
		for (auto it = block.begin(); !it.atEnd(); ++it)
		{
			const QTextFragment fragment = it.fragment();
			const bool inLink = fragment.charFormat().isAnchor() && fragment.charFormat().anchorHref() == href;
			const int fStart = fragment.position();
			const int fEnd = fStart + fragment.length();
			if (inLink)
			{
				if (start < 0 || fStart != end)
				{
					if (fStart > position)
					{
						break;
					}
					start = fStart;
				}
				end = fEnd;
			}
			else if (start >= 0 && end >= position)
			{
				break;
			}
			else
			{
				start = end = -1;
			}
		}
		if (start < 0 || position < start || position > end)
		{
			return {};
		}
		cursor.setPosition(start);
		cursor.setPosition(end, QTextCursor::KeepAnchor);
		return cursor;
	}

	void EditorController::setLink(const QString &rawUrl, const QString &text)
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		QString url = rawUrl.trimmed();
		if (url.isEmpty())
		{
			removeLink();
			return;
		}
		static const QRegularExpression scheme(QStringLiteral("^[a-zA-Z][a-zA-Z0-9+.-]*:"));
		const bool relative = url.startsWith(QLatin1Char('#')) || url.startsWith(QLatin1Char('/')) || url.startsWith(QLatin1Char('.')) || url.endsWith(QLatin1String(".md"), Qt::CaseInsensitive);
		if (!scheme.match(url).hasMatch() && !relative)
		{
			url.prepend(url.contains(QLatin1Char('@')) && !url.contains(QLatin1Char('/')) ? QStringLiteral("mailto:") : QStringLiteral("https://"));
		}

		Applying const guard(m_applying);
		QTextCursor selection = selectionCursor();
		if (!selection.hasSelection())
		{
			QTextCursor const existing = linkRange(selection.position());
			if (!existing.isNull() && existing.hasSelection())
			{
				selection = existing;
			}
			else
			{
				const BlockInfo info = blockInfo(selection.block());
				const QString label = text.isEmpty() ? rawUrl.trimmed() : text;
				selection.beginEditBlock();
				selection.insertText(label, charFormatFor(m_currentStyle & md::style::kEmphasisMask, url, info, m_theme));
				selection.setCharFormat(charFormatFor(m_currentStyle & md::style::kEmphasisMask, QString(), info, m_theme));
				selection.endEditBlock();
				updateState();
				return;
			}
		}

		selection.beginEditBlock();
		const int from = selection.selectionStart();
		const int to = selection.selectionEnd();
		QTextCursor cursor(m_document);
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			if (!isTextKind(info.kind))
			{
				continue;
			}
			std::vector<std::tuple<int, int, std::uint32_t>> pieces;
			for (auto it = block.begin(); !it.atEnd(); ++it)
			{
				const QTextFragment fragment = it.fragment();
				const int start = std::max(from, fragment.position());
				const int end = std::min(to, fragment.position() + fragment.length());
				if (start < end)
				{
					pieces.emplace_back(start, end, styleOf(fragment.charFormat(), info));
				}
			}
			for (const auto &[start, end, style] : pieces)
			{
				cursor.setPosition(start);
				cursor.setPosition(end, QTextCursor::KeepAnchor);
				cursor.setCharFormat(charFormatFor(style, url, info, m_theme));
			}
		}
		selection.endEditBlock();
		updateState();
	}

	void EditorController::removeLink()
	{
		if (m_plainText)
		{
			return;
		}
		if (!m_document)
		{
			return;
		}
		QTextCursor selection = selectionCursor();
		if (!selection.hasSelection())
		{
			selection = linkRange(selection.position());
		}
		if (selection.isNull() || !selection.hasSelection())
		{
			return;
		}

		Applying const guard(m_applying);
		selection.beginEditBlock();
		const int from = selection.selectionStart();
		const int to = selection.selectionEnd();
		QTextCursor cursor(m_document);
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			std::vector<std::tuple<int, int, std::uint32_t>> pieces;
			for (auto it = block.begin(); !it.atEnd(); ++it)
			{
				const QTextFragment fragment = it.fragment();
				const int start = std::max(from, fragment.position());
				const int end = std::min(to, fragment.position() + fragment.length());
				if (start < end)
				{
					pieces.emplace_back(start, end, styleOf(fragment.charFormat(), info));
				}
			}
			for (const auto &[start, end, style] : pieces)
			{
				cursor.setPosition(start);
				cursor.setPosition(end, QTextCursor::KeepAnchor);
				cursor.setCharFormat(charFormatFor(style, QString(), info, m_theme));
			}
		}
		selection.endEditBlock();
		updateState();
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
					info.listLevel = std::min(info.listLevel + 1, 8);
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
				if (!info.isListItem())
				{
					return;
				}
				if (info.listLevel > 1)
				{
					info.listLevel -= 1;
				}
				else
				{
					info.list = ListKind::None;
					info.task = TaskState::None;
					info.listLevel = 0;
					info.indent = 0;
				}
			}
		);
	}

	bool EditorController::handleTab(bool shift)
	{
		if (m_plainText)
		{
			return false;
		}
		if (!m_document)
		{
			return false;
		}
		bool anyList = false;
		for (const QTextBlock &block : selectedBlocks())
		{
			anyList = anyList || blockInfo(block).isListItem();
		}
		if (!anyList)
		{
			return false;
		}
		shift ? outdent() : indent();
		return true;
	}

	bool EditorController::handleReturn(bool shift)
	{
		if (m_plainText)
		{
			return false;
		}
		if (!m_document)
		{
			return false;
		}
		QTextCursor cursor = selectionCursor();
		const QTextBlock block = cursor.block();
		const BlockInfo info = blockInfo(block);
		const bool code = info.kind == BlockKind::CodeBlock || info.kind == BlockKind::Raw;

		if (shift && !code)
		{
			return false; // default: line break inside the paragraph
		}
		if (cursor.hasSelection() && !code)
		{
			return false;
		}

		Applying const guard(m_applying);
		cursor.beginEditBlock();
		auto done = [&]
		{
			syncLists(m_document, m_theme);
			cursor.endEditBlock();
			finishStructuralChange();
			return true;
		};

		if (code)
		{
			if (cursor.hasSelection())
			{
				cursor.removeSelectedText();
			}
			const QString text = block.text();
			const bool atEnd = cursor.position() == blockEnd(block);
			if (!shift && atEnd && text.endsWith(QChar(QChar::LineSeparator)))
			{
				// return on an empty last line leaves the code block
				cursor.deletePreviousChar();
				const BlockInfo paragraph = paragraphLike(info);
				cursor.insertBlock(blockFormatFor(paragraph, m_theme), charFormatFor(md::style::kNone, QString(), paragraph, m_theme));
			}
			else
			{
				cursor.insertText(QString(QChar(QChar::LineSeparator)));
			}
			return done();
		}

		const QString text = block.text();
		const bool atEnd = cursor.position() == blockEnd(block);
		const bool atStart = cursor.position() == block.position();

		if (info.kind == BlockKind::Paragraph && !info.isListItem() && atEnd)
		{
			static const QRegularExpression fence(QStringLiteral("^```\\s*([^`\\s]*)\\s*$"));
			static const QRegularExpression rule(QStringLiteral("^(-{3,}|\\*{3,}|_{3,})$"));
			if (const auto match = fence.match(text); match.hasMatch())
			{
				BlockInfo codeInfo = paragraphLike(info);
				codeInfo.kind = BlockKind::CodeBlock;
				codeInfo.codeInfo = match.captured(1);
				cursor.movePosition(QTextCursor::StartOfBlock);
				cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
				cursor.removeSelectedText();
				cursor.setBlockFormat(blockFormatFor(codeInfo, m_theme));
				cursor.setBlockCharFormat(charFormatFor(md::style::kNone, QString(), codeInfo, m_theme));
				return done();
			}
			if (rule.match(text).hasMatch())
			{
				BlockInfo ruleInfo;
				ruleInfo.kind = BlockKind::Rule;
				ruleInfo.quoteDepth = info.quoteDepth;
				cursor.movePosition(QTextCursor::StartOfBlock);
				cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
				cursor.removeSelectedText();
				cursor.setBlockFormat(blockFormatFor(ruleInfo, m_theme));
				const BlockInfo paragraph = paragraphLike(info);
				cursor.insertBlock(blockFormatFor(paragraph, m_theme), charFormatFor(md::style::kNone, QString(), paragraph, m_theme));
				return done();
			}
		}

		if (info.isListItem() && text.isEmpty())
		{
			BlockInfo changed = info;
			if (info.listLevel > 1)
			{
				changed.listLevel -= 1;
			}
			else
			{
				changed.list = ListKind::None;
				changed.task = TaskState::None;
				changed.listLevel = 0;
				changed.indent = 0;
			}
			pinCaret(cursor);
			cursor.setBlockFormat(blockFormatFor(changed, m_theme));
			return done();
		}

		if (!info.isListItem() && info.quoteDepth > 0 && text.isEmpty() && info.kind == BlockKind::Paragraph)
		{
			BlockInfo changed = info;
			changed.quoteDepth -= 1;
			pinCaret(cursor);
			cursor.setBlockFormat(blockFormatFor(changed, m_theme));
			normalizeBlock(block, m_theme);
			return done();
		}

		if (info.kind == BlockKind::Heading && (atEnd || atStart) && !text.isEmpty())
		{
			BlockInfo const paragraph = paragraphLike(info);
			if (atEnd)
			{
				cursor.insertBlock(blockFormatFor(paragraph, m_theme), charFormatFor(md::style::kNone, QString(), paragraph, m_theme));
			}
			else
			{
				cursor.insertBlock(block.blockFormat(), block.charFormat());
				QTextCursor previous(m_document->findBlock(cursor.position()).previous());
				previous.setBlockFormat(blockFormatFor(paragraph, m_theme));
				previous.setBlockCharFormat(charFormatFor(md::style::kNone, QString(), paragraph, m_theme));
			}
			return done();
		}

		if (info.isListItem())
		{
			QTextBlockFormat format = block.blockFormat();
			BlockInfo itemInfo = info;
			itemInfo.kind = BlockKind::Paragraph;
			if (info.task != TaskState::None)
			{
				itemInfo.task = TaskState::Unchecked;
				format.setProperty(prop::kTask, static_cast<int>(TaskState::Unchecked));
			}
			if (info.kind == BlockKind::Heading)
			{
				format = blockFormatFor(itemInfo, m_theme);
			}
			QTextCharFormat charFormat = cursor.charFormat();
			charFormat.setAnchor(false);
			charFormat.clearProperty(QTextFormat::AnchorHref);
			cursor.insertBlock(format, charFormatFor(styleOf(charFormat, itemInfo) & md::style::kEmphasisMask, QString(), itemInfo, m_theme));
			return done();
		}

		cursor.endEditBlock();
		return false;
	}

	bool EditorController::handleBackspace()
	{
		if (m_plainText)
		{
			return false;
		}
		if (!m_document)
		{
			return false;
		}
		QTextCursor cursor = selectionCursor();
		if (cursor.hasSelection())
		{
			return false;
		}
		const QTextBlock block = cursor.block();
		if (cursor.position() != block.position())
		{
			return false;
		}

		const BlockInfo info = blockInfo(block);
		BlockInfo changed = info;
		if (info.isListItem())
		{
			changed.indent = info.listLevel - 1;
			changed.list = ListKind::None;
			changed.task = TaskState::None;
			changed.listLevel = 0;
		}
		else if (info.kind == BlockKind::Heading || info.kind == BlockKind::CodeBlock || info.kind == BlockKind::Raw || info.kind == BlockKind::Rule)
		{
			changed.kind = BlockKind::Paragraph;
			changed.headingLevel = 0;
			changed.codeInfo.clear();
		}
		else if (info.quoteDepth > 0)
		{
			changed.quoteDepth -= 1;
		}
		else if (info.indent > 0)
		{
			changed.indent -= 1;
		}

		Applying const guard(m_applying);
		if (!sameInfo(changed, info))
		{
			cursor.beginEditBlock();
			pinCaret(cursor);
			cursor.setBlockFormat(blockFormatFor(changed, m_theme));
			normalizeBlock(block, m_theme, &info);
			syncLists(m_document, m_theme);
			cursor.endEditBlock();
			finishStructuralChange();
			return true;
		}

		// backspace after a separator removes the separator
		const QTextBlock previous = block.previous();
		if (previous.isValid() && blockInfo(previous).kind == BlockKind::Rule)
		{
			cursor.beginEditBlock();
			QTextCursor remove(previous);
			remove.setPosition(block.position(), QTextCursor::KeepAnchor);
			remove.removeSelectedText();
			QTextCursor merged(m_document->findBlock(remove.position()));
			merged.setBlockFormat(blockFormatFor(info, m_theme));
			normalizeBlock(merged.block(), m_theme, &info);
			syncLists(m_document, m_theme);
			cursor.endEditBlock();
			finishStructuralChange();
			return true;
		}
		return false;
	}

	bool EditorController::isTaskItemAt(int position) const
	{
		if (m_plainText)
		{
			return false;
		}
		if (!m_document)
		{
			return false;
		}
		return blockInfo(m_document->findBlock(position)).task != TaskState::None;
	}

	int EditorController::blockStartAt(int position) const
	{
		if (!m_document)
		{
			return 0;
		}
		return m_document->findBlock(position).position();
	}

	bool EditorController::toggleTaskAt(int position)
	{
		if (m_plainText)
		{
			return false;
		}
		if (!m_document)
		{
			return false;
		}
		const QTextBlock block = m_document->findBlock(position);
		BlockInfo info = blockInfo(block);
		if (info.task == TaskState::None)
		{
			return false;
		}
		info.task = info.task == TaskState::Checked ? TaskState::Unchecked : TaskState::Checked;
		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		pinCaret(cursor);
		cursor.setPosition(block.position());
		QTextBlockFormat format = block.blockFormat();
		format.setProperty(prop::kTask, static_cast<int>(info.task));
		cursor.setBlockFormat(format);
		normalizeBlock(block, m_theme);
		cursor.endEditBlock();
		finishStructuralChange();
		return true;
	}

	void EditorController::onContentsChange(int position, int removed, int added)
	{
		if (m_loading)
		{
			return;
		}
		emit contentModified();
		scheduleDecorations();
		if (m_applying || m_plainText)
		{
			return;
		}

		// qt may report a whole block as changed, rely on net growth and the cursor (updated before queued calls run)
		const int growth = added - removed;
		if (m_pendingActive && growth > 0 && position <= m_pendingEnd)
		{
			m_pendingEnd += growth;
			QTimer::singleShot(0, this, &EditorController::applyPendingFormat);
		}
		if (growth == 1)
		{
			QTimer::singleShot(0, this, [this] { tryMarkdownShortcut(m_cursor - 1); });
		}
	}

	void EditorController::applyPendingFormat()
	{
		if (!m_document || !m_pendingActive || m_pendingEnd <= m_pendingStart)
		{
			return;
		}
		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		const int from = m_pendingStart;
		const int to = std::min(m_pendingEnd, m_document->characterCount() - 1);
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			if (!isTextKind(info.kind))
			{
				continue;
			}
			std::vector<std::tuple<int, int, std::uint32_t, QString>> pieces;
			for (auto it = block.begin(); !it.atEnd(); ++it)
			{
				const QTextFragment fragment = it.fragment();
				const int start = std::max(from, fragment.position());
				const int end = std::min(to, fragment.position() + fragment.length());
				if (start >= end)
				{
					continue;
				}
				const QTextCharFormat format = fragment.charFormat();
				const std::uint32_t style = (styleOf(format, info) & ~(md::style::kEmphasisMask | md::style::kCode)) | m_pendingStyle;
				pieces.emplace_back(start, end, style, format.isAnchor() ? format.anchorHref() : QString());
			}
			for (const auto &[start, end, style, href] : pieces)
			{
				cursor.setPosition(start);
				cursor.setPosition(end, QTextCursor::KeepAnchor);
				cursor.setCharFormat(charFormatFor(style, href, info, m_theme));
			}
		}
		cursor.endEditBlock();
		m_pendingActive = false;
		updateState();
	}

	bool EditorController::tryMarkdownShortcut(int position)
	{
		if (!m_document || position < 0 || position >= m_document->characterCount() || m_document->characterAt(position) != QLatin1Char(' ') || m_selectionStart != m_selectionEnd)
		{
			return false;
		}
		const QTextBlock block = m_document->findBlock(position);
		const BlockInfo info = blockInfo(block);
		if (info.kind != BlockKind::Paragraph)
		{
			return false;
		}
		const QString prefix = block.text().left(position - block.position());
		if (prefix.isEmpty() || prefix.size() > 6)
		{
			return false;
		}

		static const QRegularExpression heading(QStringLiteral("^(#{1,6})$"));
		static const QRegularExpression bullet(QStringLiteral("^[-*+]$"));
		static const QRegularExpression ordered(QStringLiteral("^(\\d{1,4})[.)]$"));
		static const QRegularExpression task(QStringLiteral("^\\[( |x|X)?\\]$"));

		BlockInfo changed = info;
		if (const auto headingMatch = heading.match(prefix); headingMatch.hasMatch() && !info.isListItem())
		{
			changed.kind = BlockKind::Heading;
			changed.headingLevel = static_cast<int>(headingMatch.captured(1).size());
		}
		else if (bullet.match(prefix).hasMatch() && !info.isListItem())
		{
			changed.list = ListKind::Bullet;
			changed.listLevel = info.indent + 1;
		}
		else if (const auto orderedMatch = ordered.match(prefix); orderedMatch.hasMatch() && !info.isListItem())
		{
			changed.list = ListKind::Ordered;
			changed.listLevel = info.indent + 1;
			changed.listStart = orderedMatch.captured(1).toInt();
		}
		else if (const auto taskMatch = task.match(prefix); taskMatch.hasMatch())
		{
			if (!info.isListItem())
			{
				changed.listLevel = info.indent + 1;
			}
			changed.list = ListKind::Bullet;
			changed.task = taskMatch.captured(1).compare(QLatin1String("x"), Qt::CaseInsensitive) == 0 ? TaskState::Checked : TaskState::Unchecked;
		}
		else if (prefix == QLatin1String(">"))
		{
			changed.quoteDepth += 1;
		}
		else
		{
			return false;
		}

		applyMarkdownShortcut(block.position(), static_cast<int>(prefix.size()) + 1, changed, info);
		return true;
	}

	void EditorController::applyMarkdownShortcut(int blockPosition, int prefixLength, const BlockInfo &info, const BlockInfo &previous)
	{
		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		cursor.setPosition(blockPosition);
		cursor.setPosition(blockPosition + prefixLength, QTextCursor::KeepAnchor);
		cursor.removeSelectedText();
		cursor.setBlockFormat(blockFormatFor(info, m_theme));
		normalizeBlock(cursor.block(), m_theme, &previous);
		syncLists(m_document, m_theme);
		cursor.endEditBlock();
		finishStructuralChange();
	}

	void EditorController::normalizeRange(int from, int to)
	{
		if (!m_document)
		{
			return;
		}
		if (m_plainText)
		{
			// pasted rich text becomes plain text
			Applying const guard(m_applying);
			QTextCursor cursor = caret();
			cursor.beginEditBlock();
			cursor.setPosition(std::clamp(from, 0, m_document->characterCount() - 1));
			cursor.setPosition(std::clamp(to, 0, m_document->characterCount() - 1), QTextCursor::KeepAnchor);
			cursor.setBlockFormat(plainBlockFormat());
			cursor.setCharFormat(plainCharFormat());
			cursor.endEditBlock();
			scheduleDecorations();
			return;
		}
		Applying const guard(m_applying);
		QTextCursor cursor = caret();
		cursor.beginEditBlock();
		pinCaret(cursor);
		for (QTextBlock block = m_document->findBlock(from); block.isValid() && block.position() <= to; block = block.next())
		{
			const BlockInfo info = blockInfo(block);
			QTextCursor blockCursor(block);
			blockCursor.setBlockFormat(blockFormatFor(info, m_theme));
			normalizeBlock(block, m_theme);
		}
		syncLists(m_document, m_theme);
		cursor.endEditBlock();
		finishStructuralChange();
	}

	void EditorController::scheduleDecorations()
	{
		if (m_decorationsScheduled)
		{
			return;
		}
		m_decorationsScheduled = true;
		QTimer::singleShot(0, this,
			[this]
			{
				m_decorationsScheduled = false;
				updateDecorations();
			}
		);
	}

	void EditorController::updateDecorations()
	{
		QVariantList list;
		int words = 0;
		if (m_document)
		{
			struct Run
			{
				int start = -1;
				int end = -1;
			};

			std::vector<Run> quoteRuns; // index = depth - 1
			auto closeRuns = [&](std::size_t keep)
			{
				while (quoteRuns.size() > keep)
				{
					const Run run = quoteRuns.back();
					list << QVariantMap{{QStringLiteral("type"), QStringLiteral("quote")}, {QStringLiteral("start"), run.start}, {QStringLiteral("end"), run.end}, {QStringLiteral("depth"), static_cast<int>(quoteRuns.size())}};
					quoteRuns.pop_back();
				}
			};

			bool inWord = false;
			for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next())
			{
				const BlockInfo info = blockInfo(block);
				closeRuns(static_cast<std::size_t>(info.quoteDepth));
				while (static_cast<int>(quoteRuns.size()) < info.quoteDepth)
				{
					quoteRuns.push_back({block.position(), blockEnd(block)});
				}
				for (auto &run : quoteRuns)
				{
					run.end = blockEnd(block);
				}

				if (info.kind == BlockKind::Rule)
				{
					list << QVariantMap{{QStringLiteral("type"), QStringLiteral("rule")}, {QStringLiteral("start"), block.position()}, {QStringLiteral("end"), blockEnd(block)}, {QStringLiteral("depth"), info.quoteDepth}};
				}
				else if (info.kind == BlockKind::CodeBlock || info.kind == BlockKind::Raw)
				{
					list << QVariantMap{{QStringLiteral("type"), QStringLiteral("code")}, {QStringLiteral("start"), block.position()}, {QStringLiteral("end"), blockEnd(block)}, {QStringLiteral("depth"), info.quoteDepth}};
				}
				if (info.task != TaskState::None)
				{
					list << QVariantMap{{QStringLiteral("type"), QStringLiteral("task")}, {QStringLiteral("start"), block.position()}, {QStringLiteral("end"), blockEnd(block)}, {QStringLiteral("checked"), info.task == TaskState::Checked}};
				}
				for (const QChar ch : block.text())
				{
					const bool letter = ch.isLetterOrNumber();
					if (letter && !inWord)
					{
						++words;
					}
					inWord = letter || (inWord && (ch == QLatin1Char('\'') || ch == QChar(0x2019)));
				}
				inWord = false;
			}
			closeRuns(0);
		}
		m_decorations = list;
		emit decorationsChanged();
		if (words != m_wordCount)
		{
			m_wordCount = words;
			emit statisticsChanged();
		}
	}
}
