#include "ui/Widget.h"
#include "ui/Window.h"
#include <cmath>
#include <map>
#include <tuple>

namespace sn::ui
{
	Widget::~Widget()
	{
		m_children.clear();
		if (Window *root = window(); root && root != this)
		{
			root->forget(this);
		}
	}

	void Widget::setGeometry(const Rect &geometry)
	{
		const bool changed = !(geometry == m_geometry);
		m_geometry = geometry;
		layout();
		if (changed)
		{
			update();
		}
	}

	Point Widget::toWindow(Point point) const
	{
		for (const Widget *widget = this; widget; widget = widget->m_parent)
		{
			point = point + widget->m_geometry.position();
		}
		return point;
	}

	Point Widget::fromWindow(Point point) const
	{
		return point - toWindow({});
	}

	Rect Widget::windowRect() const
	{
		const Point position = toWindow({});
		return {position.x, position.y, width(), height()};
	}

	bool Widget::shown() const
	{
		for (const Widget *widget = this; widget; widget = widget->m_parent)
		{
			if (!widget->m_visible)
			{
				return false;
			}
		}
		return true;
	}

	void Widget::setVisible(bool visible)
	{
		if (m_visible != visible)
		{
			m_visible = visible;
			update();
		}
	}

	void Widget::setEnabled(bool enabled)
	{
		if (m_enabled != enabled)
		{
			m_enabled = enabled;
			update();
		}
	}

	bool Widget::hovered() const
	{
		const Window *root = window();
		for (const Widget *widget = root ? root->hoverWidget() : nullptr; widget; widget = widget->m_parent)
		{
			if (widget == this)
			{
				return true;
			}
		}
		return false;
	}

	bool Widget::focused() const
	{
		const Window *root = window();
		return root && root->focusWidget() == this;
	}

	void Widget::focus()
	{
		if (Window *root = window())
		{
			root->setFocus(this);
		}
	}

	void Widget::update() const
	{
		if (Window *root = window())
		{
			root->requestPaint();
		}
	}

	float Widget::scale() const
	{
		const Window *root = window();
		return root ? root->scale() : 1;
	}

	void Widget::paintTree(Canvas &canvas)
	{
		if (!m_visible)
		{
			return;
		}
		canvas.save();
		canvas.translate(m_geometry.x, m_geometry.y);
		paint(canvas);
		if (clipsChildren())
		{
			canvas.clip(bounds());
		}
		for (const auto &child : m_children)
		{
			if (!child->onTop())
			{
				child->paintTree(canvas);
			}
		}
		paintOver(canvas);
		canvas.restore();
	}

	Widget *Widget::widgetAt(Point point)
	{
		if (!m_visible || !bounds().contains(point))
		{
			return nullptr;
		}
		for (auto child = m_children.rbegin(); child != m_children.rend(); ++child)
		{
			if ((*child)->onTop())
			{
				continue;
			}
			if (Widget *found = (*child)->widgetAt(point - (*child)->m_geometry.position()))
			{
				return found;
			}
		}
		return this;
	}

	namespace
	{
		using LayoutKey = std::tuple<std::string, graphics::FontStyle, float, float, float, float>;

		// the same labels are drawn in every frame, the color is not part of the cached layout
		const graphics::TextLayout &cachedLayout(std::string_view text, const graphics::TextStyle &style, float width, float scale, float lineHeight, bool center)
		{
			struct Entry
			{
				graphics::TextStyle style;
				graphics::TextLayout layout;
			};

			static std::map<LayoutKey, std::vector<Entry>> cache;
			constexpr std::size_t kMaxEntries = 1500;
			if (cache.size() > kMaxEntries)
			{
				cache.clear();
			}
			std::vector<Entry> &entries = cache[LayoutKey(std::string(text), style.font, center ? -width - 2 : width, scale, lineHeight, style.letterSpacing)];
			for (const Entry &entry : entries)
			{
				if (entry.style == style)
				{
					return entry.layout;
				}
			}
			entries.push_back({style, graphics::TextLayout(text, style, {.width = width, .lineHeight = lineHeight, .scale = scale, .center = center})});
			return entries.back().layout;
		}
	}

	float textWidth(std::string_view text, const graphics::TextStyle &style, float scale)
	{
		return std::ceil(cachedLayout(text, style, -1, scale, 1, false).width());
	}

	float paragraphHeight(std::string_view text, const graphics::TextStyle &style, float width, float scale, float lineHeight)
	{
		return std::ceil(cachedLayout(text, style, width, scale, lineHeight, false).height());
	}

	void drawText(Canvas &canvas, std::string_view text, const graphics::TextStyle &style, const Rect &rect, Align align, graphics::Elide elide)
	{
		std::string shortened;
		float width = cachedLayout(text, style, -1, canvas.scale(), 1, false).width();
		if (elide != graphics::Elide::None && width > rect.width + 0.5f)
		{
			shortened = graphics::elided(text, style, rect.width, elide, canvas.scale());
			text = shortened;
			width = cachedLayout(text, style, -1, canvas.scale(), 1, false).width();
		}
		const graphics::TextLayout &layout = cachedLayout(text, style, -1, canvas.scale(), 1, false);
		float x = rect.x;
		if (align == Align::Center)
		{
			x += (rect.width - width) / 2;
		}
		else if (align == Align::Right)
		{
			x += rect.width - width;
		}
		layout.draw(canvas, {x, rect.y + (rect.height - layout.height()) / 2});
	}

	void drawParagraph(Canvas &canvas, std::string_view text, const graphics::TextStyle &style, const Rect &rect, float lineHeight, bool center)
	{
		cachedLayout(text, style, rect.width, canvas.scale(), lineHeight, center).draw(canvas, rect.position());
	}

	void drawShadow(Canvas &canvas, const Rect &rect, float radius)
	{
		for (int i = 0; i < 4; ++i)
		{
			const auto grow = static_cast<float>((i + 1) * 2);
			canvas.fillRounded(rect.grown(grow).moved(0, 2), radius + grow, Color::black(0.16f - static_cast<float>(i) * 0.035f));
		}
	}
}
