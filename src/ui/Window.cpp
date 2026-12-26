#include "ui/Window.h"
#include "ui/Popup.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cmath>

namespace sn::ui
{
	namespace
	{
		constexpr int kTooltipDelay = 600;

		bool isInside(const Widget *widget, const Widget *ancestor)
		{
			while (widget && widget != ancestor)
			{
				widget = widget->parent();
			}
			return widget != nullptr;
		}
	}

	float Animated::current() const
	{
		const auto elapsed = std::chrono::duration<float, std::milli>(EventLoop::Clock::now() - m_start).count();
		if (m_duration <= 0 || elapsed >= static_cast<float>(m_duration))
		{
			return m_to;
		}
		const float left = 1 - elapsed / static_cast<float>(m_duration);
		return m_from + (m_to - m_from) * (1 - left * left * left);
	}

	void Animated::animate(const Widget &widget, float target, int milliseconds)
	{
		m_from = current();
		m_to = target;
		m_start = EventLoop::Clock::now();
		m_duration = milliseconds;
		widget.update();
	}

	bool Animated::running() const
	{
		return m_from != m_to && EventLoop::Clock::now() - m_start < std::chrono::milliseconds(m_duration);
	}

	float Animated::value(const Widget &widget) const
	{
		if (running())
		{
			widget.update();
		}
		return current();
	}

	Window::Window(Host &host):
		Widget(nullptr),
		m_host(host),
		m_tooltipTimer(kTooltipDelay,
			[this]
			{
				m_tooltipVisible = !m_tooltip.empty();
				m_tooltipPosition = m_mouse;
				requestPaint();
			}
		)
	{
	}

	Window::~Window()
	{
		m_children.clear();
	}

	void Window::forget(const Widget *widget)
	{
		for (Widget **known : {&m_hover, &m_pressed, &m_focus})
		{
			*known = *known == widget ? nullptr : *known;
		}
		std::erase_if(m_popups, [&](const Popup *popup) { return popup == widget; });
	}

	void Window::resize(int width, int height, float scale)
	{
		m_scale = scale;
		m_canvas.resize(width, height, scale);
		setGeometry({0, 0, static_cast<float>(width) / scale, static_cast<float>(height) / scale});
		for (Popup *popup : std::vector<Popup *>(m_popups))
		{
			popup->place();
		}
		requestPaint();
	}

	const Canvas &Window::render()
	{
		// widgets ask for the next frame while they paint
		m_needsPaint = false;
		paintTree(m_canvas);
		const auto paintPopups = [&](const auto &self, const Widget &widget) -> void
		{
			for (const auto &child : widget.children())
			{
				auto *popup = dynamic_cast<Popup *>(child.get());
				if (popup && popup->visible())
				{
					popup->paintPopup(m_canvas);
				}
				self(self, *child);
			}
		};
		paintPopups(paintPopups, *this);
		paintTooltip(m_canvas);
		return m_canvas;
	}

	void Window::paintTooltip(Canvas &canvas)
	{
		if (!m_tooltipVisible)
		{
			return;
		}
		const graphics::TextStyle style = theme::textStyle(theme::kFontSizeSmall, theme::kText);
		const float boxWidth = std::min(textWidth(m_tooltip, style, m_scale), width() - 40) + 18;
		const float boxHeight = paragraphHeight(m_tooltip, style, boxWidth - 18, m_scale) + 12;
		const float x = std::clamp(m_tooltipPosition.x + 12, 4.0f, std::max(4.0f, width() - boxWidth - 4));
		float y = m_tooltipPosition.y + 18;
		if (y + boxHeight > height() - 4)
		{
			y = m_tooltipPosition.y - boxHeight - 6;
		}
		const Rect box{x, y, boxWidth, boxHeight};
		canvas.fillRounded(box, theme::kRadiusSmall, theme::kSurfaceRaised);
		canvas.strokeRounded(box, theme::kRadiusSmall, 1, theme::kBorder);
		drawParagraph(canvas, m_tooltip, style, {x + 9, y + 6, boxWidth - 18, boxHeight - 12});
	}

	Widget *Window::target(Point position)
	{
		for (auto popup = m_popups.rbegin(); popup != m_popups.rend(); ++popup)
		{
			if (Widget *found = (*popup)->widgetAt((*popup)->fromWindow(position)))
			{
				return found;
			}
			if ((*popup)->modal())
			{
				return nullptr;
			}
		}
		return widgetAt(position);
	}

	void Window::updateHover(Point position)
	{
		Widget *const found = m_pressed ? m_pressed : m_mouseInside ? target(position) : nullptr;
		if (found != m_hover)
		{
			if (m_hover)
			{
				m_hover->mouseLeft();
			}
			m_hover = found;
			requestPaint();
		}
		const std::string text = m_hover && !m_pressed ? m_hover->tooltip(m_hover->fromWindow(position)) : std::string();
		if (text != m_tooltip)
		{
			m_tooltip = text;
			m_tooltipVisible = false;
			m_tooltipTimer.stop();
			if (!text.empty())
			{
				m_tooltipTimer.start();
			}
			requestPaint();
		}
	}

	void Window::mousePress(Point position, MouseButton button, int clicks, bool control, bool shift)
	{
		m_mouse = position;
		m_mouseInside = true;
		m_tooltipVisible = false;
		m_tooltipTimer.stop();
		m_keyboardFocus = false;
		requestPaint();
		Widget *widget = target(position);
		while (!m_popups.empty() && !isInside(widget, m_popups.back()))
		{
			Popup *popup = m_popups.back();
			const bool blocked = popup->modal() || dynamic_cast<Menu *>(popup);
			popup->close();
			if (blocked)
			{
				updateHover(position);
				return;
			}
		}
		for (; widget; widget = widget->parent())
		{
			if (!widget->enabled())
			{
				return;
			}
			if (widget->mousePressed({widget->fromWindow(position), button, clicks, control, shift}))
			{
				// the press may have closed or destroyed the widget
				Widget *known = target(position);
				m_pressed = isInside(known, widget) ? widget : nullptr;
				updateHover(position);
				return;
			}
		}
	}

	void Window::mouseMove(Point position, bool control, bool shift)
	{
		m_mouse = position;
		m_mouseInside = true;
		updateHover(position);
		if (Widget *widget = m_pressed ? m_pressed : m_hover)
		{
			widget->mouseMoved({widget->fromWindow(position), MouseButton::Left, 1, control, shift});
		}
	}

	void Window::mouseRelease(Point position, MouseButton button)
	{
		m_mouse = position;
		if (Widget *widget = m_pressed)
		{
			m_pressed = nullptr;
			widget->mouseReleased({widget->fromWindow(position), button});
		}
		updateHover(position);
		requestPaint();
	}

	void Window::mouseExit()
	{
		m_mouseInside = false;
		updateHover(m_mouse);
	}

	void Window::mouseWheel(Point position, float notches)
	{
		m_mouse = position;
		m_mouseInside = true;
		for (Widget *widget = target(position); widget; widget = widget->parent())
		{
			if (widget->wheel(notches))
			{
				break;
			}
		}
		updateHover(position);
	}

	void Window::setFocus(Widget *widget)
	{
		if (m_focus == widget)
		{
			return;
		}
		Widget *const previous = m_focus;
		m_focus = widget;
		if (previous)
		{
			previous->focusChanged(false);
		}
		if (m_focus == widget && widget)
		{
			widget->focusChanged(true);
		}
		requestPaint();
	}

	void Window::moveFocus(bool backward)
	{
		std::vector<Widget *> candidates;
		const auto collect = [&](const auto &self, const Widget &widget) -> void
		{
			for (const auto &child : widget.children())
			{
				const bool closedPopup = dynamic_cast<Popup *>(child.get()) != nullptr;
				if (!child->visible() || !child->enabled() || closedPopup)
				{
					continue;
				}
				if (child->focusable())
				{
					candidates.push_back(child.get());
				}
				self(self, *child);
			}
		};
		collect(collect, m_popups.empty() ? static_cast<const Widget &>(*this) : *m_popups.back());
		if (candidates.empty())
		{
			return;
		}
		if (backward)
		{
			std::reverse(candidates.begin(), candidates.end());
		}
		const auto current = std::find(candidates.begin(), candidates.end(), m_focus);
		const bool last = current == candidates.end() || current + 1 == candidates.end();
		m_keyboardFocus = true;
		setFocus(last ? candidates.front() : *(current + 1));
	}

	void Window::keyPress(const KeyEvent &event)
	{
		requestPaint();
		m_tooltipVisible = false;
		for (Widget *widget = m_focus; widget && widget != this; widget = widget->parent())
		{
			if (widget->keyPressed(event))
			{
				return;
			}
		}
		if (event.key == Key::Escape && !m_popups.empty())
		{
			m_popups.back()->close();
			return;
		}
		if (event.key == Key::Tab && !event.control)
		{
			moveFocus(event.shift);
			return;
		}
		if (m_popups.empty())
		{
			shortcut(event);
		}
	}

	void Window::textInput(const std::string &text)
	{
		if (m_focus && m_focus->acceptsText())
		{
			m_focus->textTyped(text);
			requestPaint();
		}
	}

	void Window::textComposition(const std::string &text)
	{
		if (m_focus && m_focus->acceptsText())
		{
			m_focus->textComposed(text);
			requestPaint();
		}
	}

	CursorShape Window::currentCursor() const
	{
		return m_hover ? m_hover->cursorShape(m_hover->fromWindow(m_mouse)) : CursorShape::Arrow;
	}

	void Window::openPopup(Popup &popup)
	{
		m_popups.push_back(&popup);
		m_pressed = nullptr;
		requestPaint();
	}

	void Window::closePopup(Popup &popup)
	{
		std::erase(m_popups, &popup);
		m_pressed = nullptr;
		updateHover(m_mouse);
		requestPaint();
	}
}
