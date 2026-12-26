#pragma once
#include "ui/Window.h"
#include <functional>
#include <string>
#include <vector>

namespace sn::ui
{
	// drawn above everything else, closes with escape or a press outside
	class Popup: public Widget
	{
		public:
			explicit Popup(Widget *parent): Widget(parent) { Widget::setVisible(false); }
			void open();
			void close();
			bool isOpen() const { return m_open; }
			bool onTop() const override { return true; }
			virtual bool modal() const { return false; }
			virtual void opened() {}
			virtual void closed() {}
			virtual void place() {} // called when the window size changes
			void paintPopup(Canvas &canvas);

		private:
			bool m_open = false;
			Animated m_opacity;
			Widget *m_previousFocus = nullptr;
			friend class Window;
	};

	class Menu: public Popup
	{
		public:
			struct Item
			{
				std::string text;
				std::string icon;
				std::string shortcut;
				std::function<void()> action; // a separator has neither text nor action
				bool enabled = true;
				bool danger = false;
			};

			using Popup::Popup;
			// position in window coordinates
			void openAt(Point position, std::vector<Item> items);
			const std::vector<Item> &items() const { return m_items; }
			Rect itemRect(std::size_t index) const;
			void paint(Canvas &canvas) override;
			bool mousePressed(const MouseEvent &) override { return true; }
			void mouseMoved(const MouseEvent &event) override;
			void mouseReleased(const MouseEvent &event) override;
			void mouseLeft() override;
			bool keyPressed(const KeyEvent &event) override;

		private:
			int itemAt(Point point) const;
			void run(int index);
			void moveHighlight(int step);
			std::vector<Item> m_items;
			int m_highlighted = -1;
	};
}
