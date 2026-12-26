#pragma once
#include "base/EventLoop.h"
#include "ui/Widget.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace sn::ui
{
	class Popup;

	// what the interface needs from the system
	class Host
	{
		public:
			virtual ~Host() = default;
			virtual void setClipboard(const std::string &text, const std::string &html) = 0;
			virtual std::string clipboardText() = 0;
			virtual std::string clipboardHtml() = 0;
			virtual void setPrimarySelection(const std::string &text) = 0;
			virtual std::string primarySelection() = 0;
			virtual void minimize() = 0;
			virtual void toggleMaximized() = 0;
			virtual bool maximized() const = 0;
			virtual void close() = 0;
			virtual void chooseFolder(const std::string &current, std::function<void(const std::string &)> chosen) = 0;
			virtual void chooseFiles(std::function<void(const std::vector<std::string> &)> chosen) = 0;
	};

	// value moving smoothly to its target
	class Animated
	{
		public:
			explicit Animated(float value = 0): m_from(value), m_to(value) {}
			void set(float value) { m_from = m_to = value; }
			void animate(const Widget &widget, float target, int milliseconds);
			float target() const { return m_to; }
			bool running() const;
			// keeps the window painting until the target is reached
			float value(const Widget &widget) const;

		private:
			float current() const;
			float m_from = 0;
			float m_to = 0;
			EventLoop::Clock::time_point m_start;
			int m_duration = 0;
	};

	// root of all widgets, turns input into widget events
	class Window: public Widget
	{
		public:
			explicit Window(Host &host);
			~Window() override;
			Window *window() const override { return const_cast<Window *>(this); }
			Host &host() const { return m_host; }
			void resize(int width, int height, float scale); // pixels
			float scale() const { return m_scale; }
			const Canvas &render();
			bool needsPaint() const { return m_needsPaint; }
			void requestPaint() { m_needsPaint = true; }

			void mousePress(Point position, MouseButton button, int clicks = 1, bool control = false, bool shift = false);
			void mouseMove(Point position, bool control = false, bool shift = false);
			void mouseRelease(Point position, MouseButton button);
			void mouseExit();
			void mouseWheel(Point position, float notches);
			void keyPress(const KeyEvent &event);
			void textInput(const std::string &text);
			void textComposition(const std::string &text);

			Widget *hoverWidget() const { return m_hover; }
			Widget *focusWidget() const { return m_focus; }
			bool keyboardFocus() const { return m_keyboardFocus; } // moved with tab
			void setFocus(Widget *widget);
			CursorShape currentCursor() const;
			void openPopup(Popup &popup);
			void closePopup(Popup &popup);
			bool hasPopup() const { return !m_popups.empty(); }

		protected:
			friend class Widget;
			virtual bool shortcut(const KeyEvent &) { return false; }
			void forget(const Widget *widget);

		private:
			Widget *target(Point position);
			void updateHover(Point position);
			void moveFocus(bool backward);
			void paintTooltip(Canvas &canvas);
			Host &m_host;
			Canvas m_canvas;
			float m_scale = 1;
			bool m_needsPaint = true;
			Point m_mouse;
			bool m_mouseInside = false;
			Widget *m_hover = nullptr;
			Widget *m_pressed = nullptr;
			Widget *m_focus = nullptr;
			bool m_keyboardFocus = false;
			std::vector<Popup *> m_popups;
			std::string m_tooltip;
			bool m_tooltipVisible = false;
			Point m_tooltipPosition;
			Timer m_tooltipTimer;
	};
}
