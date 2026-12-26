#include "ui/Popup.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"

namespace sn::ui
{
	namespace
	{
		constexpr float kMenuWidth = 230;
		constexpr float kMenuPadding = 4;
		constexpr float kItemHeight = 28;
		constexpr float kSeparatorHeight = 9;
	}

	void Popup::open()
	{
		if (m_open)
		{
			return;
		}
		m_open = true;
		setVisible(true);
		m_opacity.set(0);
		m_opacity.animate(*this, 1, theme::kFast);
		m_previousFocus = window()->focusWidget();
		window()->openPopup(*this);
		opened();
	}

	void Popup::close()
	{
		if (!m_open)
		{
			return;
		}
		m_open = false;
		m_opacity.animate(*this, 0, theme::kFast);
		window()->closePopup(*this);
		window()->setFocus(m_previousFocus);
		m_previousFocus = nullptr;
		closed();
	}

	void Popup::paintPopup(Canvas &canvas)
	{
		const float opacity = m_opacity.value(*this);
		if (!m_open && opacity <= 0)
		{
			setVisible(false);
			return;
		}
		canvas.save();
		canvas.multiplyOpacity(opacity);
		if (modal())
		{
			canvas.fill(window()->bounds(), Color::black(0.45f));
		}
		const Point origin = parent()->toWindow({});
		canvas.translate(origin.x, origin.y);
		paintTree(canvas);
		canvas.restore();
	}

	void Menu::openAt(Point position, std::vector<Item> items)
	{
		m_items = std::move(items);
		m_highlighted = -1;
		float height = 2 * kMenuPadding;
		for (const Item &item : m_items)
		{
			height += item.action ? kItemHeight : kSeparatorHeight;
		}
		const Window &root = *window();
		const float x = std::clamp(position.x, 0.0f, std::max(0.0f, root.width() - kMenuWidth - 2));
		const float y = std::clamp(position.y, 0.0f, std::max(0.0f, root.height() - height - 2));
		const Point local = parent()->fromWindow({x, y});
		setGeometry({local.x, local.y, kMenuWidth, height});
		open();
		focus();
	}

	Rect Menu::itemRect(std::size_t index) const
	{
		float y = kMenuPadding;
		for (std::size_t i = 0; i < index; ++i)
		{
			y += m_items[i].action ? kItemHeight : kSeparatorHeight;
		}
		return {kMenuPadding, y, width() - 2 * kMenuPadding, m_items[index].action ? kItemHeight : kSeparatorHeight};
	}

	int Menu::itemAt(Point point) const
	{
		for (std::size_t i = 0; i < m_items.size(); ++i)
		{
			if (m_items[i].action && m_items[i].enabled && itemRect(i).contains(point))
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	void Menu::paint(Canvas &canvas)
	{
		drawShadow(canvas, bounds(), theme::kRadius);
		canvas.fillRounded(bounds(), theme::kRadius, theme::kSurface);
		canvas.strokeRounded(bounds(), theme::kRadius, 1, theme::kBorder);
		for (std::size_t i = 0; i < m_items.size(); ++i)
		{
			const Item &item = m_items[i];
			const Rect rect = itemRect(i);
			if (!item.action)
			{
				canvas.fill({rect.x, rect.center().y, rect.width, 1}, theme::kBorder);
				continue;
			}
			const bool highlighted = static_cast<int>(i) == m_highlighted;
			if (highlighted)
			{
				canvas.fillRounded(rect, theme::kRadiusSmall, theme::kHover);
			}
			const bool danger = item.danger && highlighted;
			graphics::drawIcon(canvas, item.icon, {rect.x + 16, rect.center().y}, 15, danger ? theme::kDanger : item.enabled ? theme::kTextSecondary : theme::kTextMuted);
			drawText(canvas, item.text, theme::textStyle(theme::kFontSize, !item.enabled ? theme::kTextMuted : danger ? theme::kDanger : theme::kText), {rect.x + 33, rect.y, rect.width - 43, rect.height});
			drawText(canvas, item.shortcut, theme::textStyle(theme::kFontSizeSmall, theme::kTextMuted), {rect.x, rect.y, rect.width - 10, rect.height}, Align::Right);
		}
	}

	void Menu::mouseMoved(const MouseEvent &event)
	{
		m_highlighted = itemAt(event.position);
		update();
	}

	void Menu::mouseLeft()
	{
		m_highlighted = -1;
		update();
	}

	void Menu::mouseReleased(const MouseEvent &event)
	{
		run(itemAt(event.position));
	}

	void Menu::run(int index)
	{
		if (index < 0)
		{
			return;
		}
		const std::function<void()> action = m_items[static_cast<std::size_t>(index)].action;
		close();
		action();
	}

	void Menu::moveHighlight(int step)
	{
		const int count = static_cast<int>(m_items.size());
		int index = m_highlighted;
		for (int i = 0; i < count; ++i)
		{
			index = index < 0 ? (step > 0 ? 0 : count - 1) : (index + step + count) % count;
			const Item &item = m_items[static_cast<std::size_t>(index)];
			if (item.action && item.enabled)
			{
				m_highlighted = index;
				update();
				return;
			}
		}
	}

	bool Menu::keyPressed(const KeyEvent &event)
	{
		switch (event.key)
		{
			case Key::Down:
				moveHighlight(1);
				break;
			case Key::Up:
				moveHighlight(-1);
				break;
			case Key::Return:
				run(m_highlighted);
				break;
			default:
				return false;
		}
		return true;
	}
}
