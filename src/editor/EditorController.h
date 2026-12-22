#pragma once
#include "editor/TextDocumentBridge.h"
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTextCharFormat>
#include <QVariantList>
#include <functional>

class QTextDocument;
class QQuickTextDocument;

namespace sn::editor
{
	class EditorController : public QObject
	{
			Q_OBJECT
			Q_PROPERTY(bool bold READ bold NOTIFY formatChanged)
			Q_PROPERTY(bool italic READ italic NOTIFY formatChanged)
			Q_PROPERTY(bool underline READ underline NOTIFY formatChanged)
			Q_PROPERTY(bool strikethrough READ strikethrough NOTIFY formatChanged)
			Q_PROPERTY(bool inlineCode READ inlineCode NOTIFY formatChanged)
			Q_PROPERTY(QString link READ link NOTIFY formatChanged)
			Q_PROPERTY(int headingLevel READ headingLevel NOTIFY formatChanged)
			Q_PROPERTY(int listKind READ listKind NOTIFY formatChanged)
			Q_PROPERTY(bool quote READ quote NOTIFY formatChanged)
			Q_PROPERTY(bool codeBlock READ codeBlock NOTIFY formatChanged)
			Q_PROPERTY(QVariantList decorations READ decorations NOTIFY decorationsChanged)
			Q_PROPERTY(int wordCount READ wordCount NOTIFY statisticsChanged)
			Q_PROPERTY(bool plainText READ plainText NOTIFY plainTextChanged)

		public:
			enum class ListType
			{
				NoList = 0,
				BulletList = 1,
				NumberedList = 2,
				CheckList = 3
			};
			Q_ENUM(ListType)

		public:
			enum class InlineStyle
			{
				Bold = static_cast<int>(markdown::style::kBold),
				Italic = static_cast<int>(markdown::style::kItalic),
				Strikethrough = static_cast<int>(markdown::style::kStrike),
				Underline = static_cast<int>(markdown::style::kUnderline),
				Code = static_cast<int>(markdown::style::kCode),
			};
			Q_ENUM(InlineStyle)

		public:
			explicit EditorController(QObject *parent = nullptr);
			Q_INVOKABLE void attach(QQuickTextDocument *document);
			void setDocument(QTextDocument *document);
			QTextDocument *document() const { return m_document; }
			void loadMarkdown(const QString &markdown);
			QString toMarkdown() const;
			void loadPlainText(const QString &text);
			QString toPlainText() const;
			QString text() const;
			bool plainText() const { return m_plainText; }
			Q_INVOKABLE void setSelection(int cursorPosition, int selectionStart, int selectionEnd);
			Q_INVOKABLE void toggleStyle(int style);
			Q_INVOKABLE void setHeading(int level);
			Q_INVOKABLE void toggleList(int type);
			Q_INVOKABLE void toggleQuote();
			Q_INVOKABLE void toggleCodeBlock();
			Q_INVOKABLE void insertRule();
			Q_INVOKABLE void setLink(const QString &url, const QString &text = QString());
			Q_INVOKABLE void removeLink();
			Q_INVOKABLE void indent();
			Q_INVOKABLE void outdent();
			Q_INVOKABLE void clearFormatting();
			Q_INVOKABLE bool handleReturn(bool shift);
			Q_INVOKABLE bool handleBackspace();
			Q_INVOKABLE bool handleTab(bool shift);
			Q_INVOKABLE bool toggleTaskAt(int position);
			Q_INVOKABLE bool isTaskItemAt(int position) const;
			Q_INVOKABLE int blockStartAt(int position) const;
			Q_INVOKABLE void normalizeRange(int from, int to);
			bool bold() const { return m_currentStyle & markdown::style::kBold; }
			bool italic() const { return m_currentStyle & markdown::style::kItalic; }
			bool underline() const { return m_currentStyle & markdown::style::kUnderline; }
			bool strikethrough() const { return m_currentStyle & markdown::style::kStrike; }
			bool inlineCode() const { return m_currentStyle & markdown::style::kCode; }
			QString link() const { return m_currentLink; }
			int headingLevel() const { return m_currentBlock.kind == markdown::BlockKind::Heading ? m_currentBlock.headingLevel : 0; }
			int listKind() const;
			bool quote() const { return m_currentBlock.quoteDepth > 0; }
			bool codeBlock() const { return m_currentBlock.kind == markdown::BlockKind::CodeBlock; }
			QVariantList decorations() const { return m_decorations; }
			int wordCount() const { return m_wordCount; }
			const EditorTheme &theme() const { return m_theme; }

		signals:
			void contentModified();
			void documentChanged();
			void formatChanged();
			void decorationsChanged();
			void statisticsChanged();
			void plainTextChanged();

		private:
			void setPlainTextMode(bool plain);
			QTextBlockFormat plainBlockFormat() const;
			QTextCharFormat plainCharFormat() const;
			QTextCursor caret() const;
			QTextCursor selectionCursor() const;
			QList<QTextBlock> selectedBlocks() const;
			void modifyBlocks(const std::function<void(BlockInfo &)> &change);
			void finishStructuralChange();
			void updateState();
			void scheduleDecorations();
			void updateDecorations();
			void onContentsChange(int position, int removed, int added);
			void applyPendingFormat();
			void applyMarkdownShortcut(int blockPosition, int prefixLength, const BlockInfo &info, const BlockInfo &previous);
			bool tryMarkdownShortcut(int position);
			QTextCursor linkRange(int position) const;
			QPointer<QTextDocument> m_document;
			EditorTheme m_theme;
			int m_cursor = 0;
			int m_selectionStart = 0;
			int m_selectionEnd = 0;
			std::uint32_t m_currentStyle = 0;
			QString m_currentLink;
			BlockInfo m_currentBlock;
			bool m_pendingActive = false;
			std::uint32_t m_pendingStyle = 0;
			int m_pendingStart = 0;
			int m_pendingEnd = 0;
			bool m_plainText = false;
			bool m_loading = false;
			bool m_applying = false;
			bool m_decorationsScheduled = false;
			QVariantList m_decorations;
			int m_wordCount = 0;
	};
}
