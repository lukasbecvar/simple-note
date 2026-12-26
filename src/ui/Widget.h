#pragma once
#include "graphics/Canvas.h"
#include "graphics/TextLayout.h"
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sn::ui
{
	using graphics::Canvas;
	using graphics::Color;
	using graphics::Point;
	using graphics::Rect;

	class Window;

	enum class Key
	{
		None,
		Return,
		Escape,
		Backspace,
		Delete,
		Tab,
		Left,
		Right,
		Up,
		Down,
		Home,
		End,
		PageUp,
		PageDown,
		F2,
		Character
	};

	struct KeyEvent
	{
		Key key = Key::None;
		char32_t character = 0; // lower case letter or symbol of the key
		bool control = false;
		bool shift = false;
		bool alt = false;
		int digit = -1; // number key without looking at the layout
		bool isControl(char32_t ch) const { return control && !alt && !shift && key == Key::Character && character == ch; }
		bool isControlShift(char32_t ch) const { return control && !alt && shift && key == Key::Character && character == ch; }
	};

	enum class MouseButton
	{
		Left,
		Middle,
		Right
	};

	struct MouseEvent
	{
		Point position; // relative to the widget
		MouseButton button = MouseButton::Left;
		int clicks = 1;
		bool control = false;
		bool shift = false;
	};

	enum class CursorShape
	{
		Arrow,
		Text,
		Hand,
		ResizeHorizontal,
		Grab
	};

	class Widget
	{
		public:
			explicit Widget(Widget *parent): m_parent(parent) {}
			virtual ~Widget();
			Widget(const Widget &) = delete;
			Widget &operator=(const Widget &) = delete;

			template <typename T, typename... Args>
			T &add(Args &&...args)
			{
				auto child = std::make_unique<T>(this, std::forward<Args>(args)...);
				T &result = *child;
				m_children.push_back(std::move(child));
				return result;
			}

			Widget *parent() const { return m_parent; }
			const std::vector<std::unique_ptr<Widget>> &children() const { return m_children; }
			virtual Window *window() const { return m_parent ? m_parent->window() : nullptr; }
			const Rect &geometry() const { return m_geometry; } // relative to the parent
			float width() const { return m_geometry.width; }
			float height() const { return m_geometry.height; }
			Rect bounds() const { return {0, 0, m_geometry.width, m_geometry.height}; }
			void setGeometry(const Rect &geometry);
			Point toWindow(Point point) const;
			Point fromWindow(Point point) const;
			Rect windowRect() const;
			bool visible() const { return m_visible; }
			bool shown() const; // together with all parents
			void setVisible(bool visible);
			bool enabled() const { return m_enabled; }
			void setEnabled(bool enabled);
			bool hovered() const;
			bool focused() const;
			void focus();
			void update() const;
			void paintTree(Canvas &canvas);
			// deepest visible widget at a point
			Widget *widgetAt(Point point);

			virtual void layout() {}
			virtual void paint(Canvas &) {}
			virtual void paintOver(Canvas &) {}
			virtual bool clipsChildren() const { return false; }
			virtual bool onTop() const { return false; } // painted and hit by the window itself
			virtual bool focusable() const { return false; } // reachable with tab
			virtual bool acceptsText() const { return false; }
			// an accepted press gets the moves and the release too
			virtual bool mousePressed(const MouseEvent &) { return false; }
			virtual void mouseMoved(const MouseEvent &) {}
			virtual void mouseReleased(const MouseEvent &) {}
			virtual void mouseLeft() {}
			virtual bool wheel(float) { return false; }
			virtual bool keyPressed(const KeyEvent &) { return false; }
			virtual void textTyped(const std::string &) {}
			virtual void textComposed(const std::string &) {}
			virtual void focusChanged(bool) {}
			virtual CursorShape cursorShape(Point) const { return CursorShape::Arrow; }
			virtual std::string tooltip(Point) const { return {}; }
			// where input methods put their window
			virtual Rect caretRect() const { return {}; }

		protected:
			float scale() const;

		private:
			friend class Window;
			Widget *m_parent = nullptr;
			std::vector<std::unique_ptr<Widget>> m_children;
			Rect m_geometry;
			bool m_visible = true;
			bool m_enabled = true;
	};

	enum class Align
	{
		Left,
		Center,
		Right
	};

	// one line of text, vertically centered
	void drawText(Canvas &canvas, std::string_view text, const graphics::TextStyle &style, const Rect &rect, Align align = Align::Left, graphics::Elide elide = graphics::Elide::None);
	void drawParagraph(Canvas &canvas, std::string_view text, const graphics::TextStyle &style, const Rect &rect, float lineHeight = 1, bool center = false);
	float textWidth(std::string_view text, const graphics::TextStyle &style, float scale);
	float paragraphHeight(std::string_view text, const graphics::TextStyle &style, float width, float scale, float lineHeight = 1);
	void drawShadow(Canvas &canvas, const Rect &rect, float radius);
}
