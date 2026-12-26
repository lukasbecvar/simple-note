#pragma once
#include "base/Signal.h"
#include "editor/EditorController.h"
#include "ui/Controls.h"
#include "ui/Popup.h"
#include <map>
#include <memory>
#include <vector>

namespace sn::ui
{
	// scrolling view of a note, draws the document and edits it
	class TextView: public Widget
	{
		public:
			TextView(Widget *parent, editor::EditorController &editor);
			std::function<void()> linkRequested;
			std::function<void(const std::string &)> linkOpened;
			void scrollToTop();
			float scrollOffset() const { return m_scroller.offset(); }
			// caret in widget coordinates
			Rect positionRect(int position) const;
			int positionAt(Point point) const;

			void layout() override;
			void paint(Canvas &canvas) override;
			bool clipsChildren() const override { return true; }
			bool focusable() const override { return true; }
			bool acceptsText() const override { return true; }
			bool mousePressed(const MouseEvent &event) override;
			void mouseMoved(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &event) override;
			bool wheel(float notches) override;
			bool keyPressed(const KeyEvent &event) override;
			void textTyped(const std::string &text) override;
			void textComposed(const std::string &text) override;
			void focusChanged(bool focused) override;
			CursorShape cursorShape(Point point) const override;
			std::string tooltip(Point point) const override;
			Rect caretRect() const override;

		private:
			struct PlacedBlock
			{
				std::shared_ptr<const graphics::TextLayout> text;
				float x = 0; // from the start of the column
				float y = 0;
				std::string marker;
			};

			void refresh();
			std::shared_ptr<const graphics::TextLayout> layoutBlock(const editor::TextBlock &block, float width) const;
			void ensureCaretVisible();
			Point origin() const; // of the document
			int taskAt(Point point) const;
			std::string linkAt(Point point) const;
			void moveVertically(int lines, bool keepAnchor);
			void moveToLineEdge(bool end, bool keepAnchor);
			bool handleEditingKey(const KeyEvent &event);
			bool handleFormattingKey(const KeyEvent &event);
			void copy(bool cut);
			void paste();
			void openMenu(Point position);
			void paintDecorations(Canvas &canvas, std::size_t first, std::size_t last) const;
			void paintMarker(Canvas &canvas, std::size_t index) const;
			editor::EditorController &m_editor;
			Scroller m_scroller;
			CaretBlink m_blink;
			Menu &m_menu;
			std::vector<PlacedBlock> m_blocks;
			std::map<std::uint64_t, std::shared_ptr<const graphics::TextLayout>> m_layouts; // by block id
			float m_layoutWidth = 0;
			float m_layoutScale = 0;
			float m_columnX = 0;
			float m_columnWidth = 0;
			float m_textHeight = 0;
			float m_wantedX = -1; // column kept while moving up and down
			bool m_selecting = false;
			std::string m_composition;
			std::vector<Connection> m_connections;
			Timer m_autoScroll;
			Point m_dragPoint;
	};
}
