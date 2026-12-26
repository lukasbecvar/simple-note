#pragma once
#include "base/Signal.h"
#include "editor/TextDocument.h"
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sn::editor
{
	class EditorController
	{
		public:
			enum class ListType
			{
				NoList,
				BulletList,
				NumberedList,
				CheckList
			};

			const TextDocument &document() const { return m_document; }
			void loadMarkdown(std::string_view markdown);
			std::string toMarkdown() const;
			void loadPlainText(std::string_view text);
			std::string toPlainText() const;
			// content the way it is saved
			std::string text() const;
			bool plainText() const { return m_plainText; }

			const Selection &selection() const { return m_selection; }
			int cursor() const { return m_selection.cursor; }
			int selectionStart() const;
			int selectionEnd() const;
			bool hasSelection() const { return m_selection.cursor != m_selection.anchor; }
			std::string selectedText() const;
			markdown::Document selectedContent() const;
			void setCursor(int position, bool keepAnchor = false);
			void select(int anchor, int cursor);
			void selectAll();
			void selectWordAt(int position);
			void selectBlockAt(int position);
			int characterLeft(int position) const;
			int characterRight(int position) const;
			int wordLeft(int position) const;
			int wordRight(int position) const;

			void typeText(std::string_view text);
			void pasteText(std::string_view text);
			void pasteContent(const markdown::Document &content);
			void removeSelection();
			void insertReturn(bool shift);
			void backspace(bool word = false);
			void deleteForward(bool word = false);
			void insertTab(bool shift);
			bool canUndo() const { return m_document.canUndo(); }
			bool canRedo() const { return m_document.canRedo(); }
			void undo();
			void redo();

			void toggleStyle(std::uint32_t style);
			void setHeading(int level);
			void toggleList(ListType type);
			void toggleQuote();
			void toggleCodeBlock();
			void insertRule();
			void setLink(std::string_view url, std::string_view text = {});
			void removeLink();
			void indent();
			void outdent();
			void clearFormatting();
			bool toggleTaskAt(int position);
			bool isTaskItemAt(int position) const;
			std::string linkAt(int position) const;

			// state at the cursor
			bool hasStyle(std::uint32_t style) const { return m_currentStyle & style; }
			const std::string &link() const { return m_currentLink; }
			int headingLevel() const;
			ListType listType() const;
			bool quote() const { return currentInfo().quoteDepth > 0; }
			bool codeBlock() const { return currentInfo().kind == markdown::BlockKind::CodeBlock; }
			int wordCount() const;

			Signal<> contentModified;
			Signal<> selectionChanged;
			Signal<> loaded;

		private:
			class Edit;
			const BlockInfo &currentInfo() const;
			std::pair<int, int> selectedBlocks() const;
			CharFormat typingFormat() const;
			void modifyBlocks(const std::function<void(BlockInfo &)> &change);
			void setPending(std::uint32_t style);
			void updateState();
			void load(TextDocument::Blocks blocks, bool plainText);
			void insertText(std::u32string_view text, bool typing, bool newStep = false);
			bool tryMarkdownShortcut();
			std::optional<std::pair<int, int>> linkRange(int position) const;
			TextDocument m_document;
			Selection m_selection;
			std::uint32_t m_currentStyle = 0;
			std::string m_currentLink;
			std::optional<std::uint32_t> m_pendingStyle; // for text typed at the cursor
			bool m_plainText = false;
			mutable std::optional<int> m_wordCount;
	};
}
