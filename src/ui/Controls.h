#pragma once
#include "base/EventLoop.h"
#include "ui/Window.h"
#include <functional>
#include <string>
#include <vector>

namespace sn::ui
{
	class Button: public Widget
	{
		public:
			enum class Kind
			{
				Secondary,
				Primary,
				Danger
			};

			Button(Widget *parent, std::string text, std::function<void()> action, Kind kind = Kind::Secondary): Widget(parent), m_text(std::move(text)), m_action(std::move(action)), m_kind(kind) {}
			void setText(std::string text) { m_text = std::move(text); }
			const std::string &text() const { return m_text; }
			void setKind(Kind kind) { m_kind = kind; }
			Kind kind() const { return m_kind; }
			float naturalWidth() const;
			void click() { m_action(); }
			void paint(Canvas &canvas) override;
			bool focusable() const override { return true; }
			bool mousePressed(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &event) override;
			bool keyPressed(const KeyEvent &event) override;

		private:
			std::string m_text;
			std::function<void()> m_action;
			Kind m_kind = Kind::Secondary;
			bool m_down = false;
	};

	class IconButton: public Widget
	{
		public:
			enum class Look
			{
				Normal,
				Window,
				Close
			};

			IconButton(Widget *parent, std::string icon, std::string tooltip, std::function<void()> action, float iconSize = 16): Widget(parent), m_icon(std::move(icon)), m_tooltip(std::move(tooltip)), m_action(std::move(action)), m_iconSize(iconSize) {}
			void setLabel(std::string label, const graphics::TextStyle &style);
			void setIcon(std::string icon) { m_icon = std::move(icon); }
			void setTooltip(std::string tooltip) { m_tooltip = std::move(tooltip); }
			void setActive(bool active);
			void setLook(Look look) { m_look = look; }
			float naturalWidth() const;
			void paint(Canvas &canvas) override;
			bool mousePressed(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &event) override;
			std::string tooltip(Point) const override { return m_tooltip; }

		private:
			std::string m_icon;
			std::string m_label;
			graphics::TextStyle m_labelStyle;
			std::string m_tooltip;
			std::function<void()> m_action;
			float m_iconSize = 16;
			Look m_look = Look::Normal;
			bool m_active = false;
			bool m_down = false;
	};

	// blinking caret shared by text widgets
	class CaretBlink
	{
		public:
			explicit CaretBlink(Widget &widget);
			void restart();
			void stop();
			bool visible() const { return m_visible; }

		private:
			Widget &m_widget;
			bool m_visible = true;
			Timer m_timer;
	};

	// single line of editable text
	class LineEdit: public Widget
	{
		public:
			explicit LineEdit(Widget *parent);
			std::string text() const;
			void setText(const std::string &text);
			void selectAll();
			void setPlaceholder(std::string text) { m_placeholder = std::move(text); }
			void setIcon(std::string icon) { m_icon = std::move(icon); }
			void setTextStyle(const graphics::TextStyle &style) { m_style = style; }
			// framed: box with a background, otherwise only the text
			void setFramed(bool framed) { m_framed = framed; }
			void setColors(Color background, Color focusedBorder);
			void setPadding(float padding) { m_padding = padding; }
			std::function<void()> changed;
			std::function<void()> accepted;
			std::function<void()> cancelled;
			std::function<void()> movedDown;
			std::function<void(bool)> focusMoved;

			void paint(Canvas &canvas) override;
			bool focusable() const override { return true; }
			bool acceptsText() const override { return true; }
			bool mousePressed(const MouseEvent &event) override;
			void mouseMoved(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &) override { m_selecting = false; }
			bool keyPressed(const KeyEvent &event) override;
			void textTyped(const std::string &text) override;
			void textComposed(const std::string &text) override;
			void focusChanged(bool focused) override;
			CursorShape cursorShape(Point) const override { return CursorShape::Text; }
			Rect caretRect() const override;

		private:
			struct State
			{
				std::u32string text;
				int cursor = 0;
			};

			Rect textArea() const;
			graphics::TextLayout layoutText() const;
			int offsetAt(Point point) const;
			void moveTo(int offset, bool keepAnchor);
			void replaceSelection(const std::u32string &text);
			void scrollToCaret();
			std::string selected() const;
			std::u32string m_text;
			int m_cursor = 0;
			int m_anchor = 0;
			float m_scroll = 0;
			std::vector<State> m_undo;
			std::vector<State> m_redo;
			std::string m_composition;
			std::string m_placeholder;
			std::string m_icon;
			graphics::TextStyle m_style;
			Color m_background;
			Color m_focusedBorder;
			bool m_framed = true;
			float m_padding = 10;
			bool m_selecting = false;
			CaretBlink m_blink;
	};

	// vertical scrolling with a bar
	class Scroller
	{
		public:
			explicit Scroller(Widget &widget, bool persistent): m_widget(widget), m_persistent(persistent) {}
			// the bar is shown for the text only, not for free space behind it
			void setContent(float height, float textHeight);
			float offset() const { return m_offset.value(m_widget); }
			void scrollTo(float offset, bool animated = false);
			void wheel(float notches);
			void paint(Canvas &canvas, bool hovered) const;
			bool press(Point point);
			bool drag(Point point);
			void release() { m_dragging = false; }
			bool dragging() const { return m_dragging; }
			bool overBar(Point point) const;

		private:
			float limit() const;
			Rect thumb() const;
			Widget &m_widget;
			bool m_persistent = false;
			float m_content = 0;
			float m_text = 0;
			Animated m_offset;
			bool m_dragging = false;
			float m_dragStart = 0;
			float m_dragOffset = 0;
	};
}
