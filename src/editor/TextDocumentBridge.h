#pragma once
#include "markdown/MarkdownDocument.h"
#include <QColor>
#include <QString>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>

class QTextDocument;
class QTextCursor;

namespace sn::editor
{
	struct EditorTheme
	{
		QColor text{0xE5, 0xE5, 0xE5};
		QColor secondary{0x99, 0x99, 0x99};
		QColor accent{0xD6, 0xA8, 0x5C};
		QColor muted{0x7a, 0x7a, 0x7a};
		QColor codeText{0xE8, 0xC9, 0x8F};
		QColor codeBackground{0x26, 0x26, 0x26};
		QString monoFamily = QStringLiteral("monospace");
		int basePixelSize = 15;
		int codePixelSize = 14;
		int headingPixelSize[6] = {30, 24, 20, 17, 15, 14};
		int paragraphSpacing = 2;
		int listItemSpacing = 2;
		int quoteIndent = 18;
	};

	// custom text format properties
	namespace prop
	{
		constexpr int kBlockKind = QTextFormat::UserProperty + 1; // markdown::BlockKind
		constexpr int kListKind = QTextFormat::UserProperty + 2; // markdown::ListKind
		constexpr int kListLevel = QTextFormat::UserProperty + 3; // 1-based list item level
		constexpr int kListStart = QTextFormat::UserProperty + 4; // ordered list start number
		constexpr int kInlineCode = QTextFormat::UserProperty + 5; // char: inline code
		constexpr int kRawInline = QTextFormat::UserProperty + 6; // char: verbatim markdown
		constexpr int kHardBreak = QTextFormat::UserProperty + 7; // char: explicit hard line break
		constexpr int kTask = QTextFormat::UserProperty + 8; // markdown::TaskState of a checklist item
	}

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
		QString codeInfo;
		bool isListItem() const { return list != markdown::ListKind::None; }
		int depth() const { return isListItem() ? listLevel : indent; }
	};

	BlockInfo blockInfo(const QTextBlock &block);
	void applyBlockInfo(QTextCursor &cursor, const BlockInfo &info, const EditorTheme &theme);
	QTextBlockFormat blockFormatFor(const BlockInfo &info, const EditorTheme &theme);
	std::uint32_t styleOf(const QTextCharFormat &format, const BlockInfo &block);
	QTextCharFormat charFormatFor(std::uint32_t style, const QString &href, const BlockInfo &block, const EditorTheme &theme);
	void normalizeBlock(const QTextBlock &block, const EditorTheme &theme, const BlockInfo *previous = nullptr);
	void syncLists(QTextDocument *document, const EditorTheme &theme);
	void loadDocument(QTextDocument *document, const markdown::Document &markdown, const EditorTheme &theme);
	markdown::Document readDocument(const QTextDocument *document);
}
