#include "ui/Controls.h"
#include "base/Text.h"
#include "editor/TextDocument.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <cmath>

namespace sn::ui
{
	float Button::naturalWidth() const
	{
		return std::max(72.0f, textWidth(m_text, theme::textStyle(theme::kFontSize, theme::kText, 500), scale()) + 28);
	}

	void Button::paint(Canvas &canvas)
	{
		const bool over = hovered() && enabled();
		const bool down = m_down && over;
		Color background = down ? theme::kSurfaceRaised : over ? Color::rgb(0x333333) : theme::kSurface;
		Color foreground = theme::kText;
		if (m_kind != Kind::Secondary)
		{
			const Color base = m_kind == Kind::Primary ? theme::kAccent : theme::kDangerStrong;
			background = down ? base.scaled(0.87f) : over ? base.scaled(1.07f) : base;
			foreground = m_kind == Kind::Primary ? theme::kOnAccent : Color::white(1);
		}
		canvas.save();
		canvas.multiplyOpacity(enabled() ? 1 : 0.45f);
		canvas.fillRounded(bounds(), theme::kRadius, background);
		if (m_kind == Kind::Secondary)
		{
			canvas.strokeRounded(bounds(), theme::kRadius, 1, theme::kBorder);
		}
		drawText(canvas, m_text, theme::textStyle(theme::kFontSize, foreground, 500), bounds(), Align::Center);
		canvas.restore();
		if (focused() && window()->keyboardFocus())
		{
			canvas.strokeRounded(bounds().grown(3), theme::kRadius + 3, 1, theme::kAccent.withOpacity(0.8f));
		}
	}

	bool Button::mousePressed(const MouseEvent &event)
	{
		m_down = event.button == MouseButton::Left;
		return true;
	}

	void Button::mouseReleased(const MouseEvent &event)
	{
		const bool clicked = m_down && bounds().contains(event.position);
		m_down = false;
		if (clicked)
		{
			const std::function<void()> action = m_action;
			action();
		}
	}

	bool Button::keyPressed(const KeyEvent &event)
	{
		const bool space = event.key == Key::Character && event.character == U' ' && !event.control && !event.alt;
		if (event.key != Key::Return && !space)
		{
			return false;
		}
		const std::function<void()> action = m_action;
		action();
		return true;
	}

	void IconButton::setLabel(std::string label, const graphics::TextStyle &style)
	{
		m_label = std::move(label);
		m_labelStyle = style;
	}

	void IconButton::setActive(bool active)
	{
		if (m_active != active)
		{
			m_active = active;
			update();
		}
	}

	float IconButton::naturalWidth() const
	{
		return m_label.empty() ? 28 : std::max(28.0f, textWidth(m_label, m_labelStyle, scale()) + 14);
	}

	void IconButton::paint(Canvas &canvas)
	{
		const bool over = hovered();
		const bool down = m_down && over;
		Color background{0, 0, 0, 0};
		Color foreground = m_active ? theme::kAccent : over ? theme::kText : theme::kTextSecondary;
		if (m_look == Look::Close)
		{
			background = down ? Color::rgb(0xa8352a) : over ? Color::rgb(0xc42b1c) : background;
			foreground = over ? Color::white(1) : foreground;
		}
		else
		{
			background = down ? theme::kPressed : m_active ? theme::kAccentSoft : over ? theme::kHover : background;
		}
		if (m_look == Look::Normal)
		{
			canvas.fillRounded(bounds(), theme::kRadiusSmall, background);
		}
		else
		{
			canvas.fill(bounds(), background);
		}
		if (m_label.empty())
		{
			graphics::drawIcon(canvas, m_icon, bounds().center(), m_iconSize, foreground, m_look == Look::Normal ? 1.6f : 1.3f);
			return;
		}
		graphics::TextStyle style = m_labelStyle;
		style.color = foreground;
		drawText(canvas, m_label, style, bounds(), Align::Center);
	}

	bool IconButton::mousePressed(const MouseEvent &event)
	{
		m_down = event.button == MouseButton::Left;
		return true;
	}

	void IconButton::mouseReleased(const MouseEvent &event)
	{
		const bool clicked = m_down && bounds().contains(event.position);
		m_down = false;
		if (clicked)
		{
			const std::function<void()> action = m_action;
			action();
		}
	}

	CaretBlink::CaretBlink(Widget &widget):
		m_widget(widget),
		m_timer(550,
			[this]
			{
				m_visible = !m_visible;
				m_timer.setInterval(m_visible ? 550 : 450);
				m_timer.start();
				m_widget.update();
			}
		)
	{
	}

	void CaretBlink::restart()
	{
		m_visible = true;
		m_timer.setInterval(550);
		m_timer.start();
	}

	void CaretBlink::stop()
	{
		m_timer.stop();
	}

	LineEdit::LineEdit(Widget *parent): Widget(parent), m_style(theme::textStyle(theme::kFontSize, theme::kText)), m_background(theme::kSurface), m_focusedBorder(theme::kAccent.scaled(0.625f)), m_blink(*this) {}

	std::string LineEdit::text() const
	{
		return text::toUtf8(m_text);
	}

	void LineEdit::setText(const std::string &text)
	{
		m_text = text::toUtf32(text);
		m_cursor = m_anchor = static_cast<int>(m_text.size());
		m_undo.clear();
		m_redo.clear();
		m_scroll = 0;
		update();
	}

	void LineEdit::selectAll()
	{
		m_anchor = 0;
		m_cursor = static_cast<int>(m_text.size());
		update();
	}

	void LineEdit::setColors(Color background, Color focusedBorder)
	{
		m_background = background;
		m_focusedBorder = focusedBorder;
	}

	Rect LineEdit::textArea() const
	{
		const float left = !m_framed ? 0 : m_icon.empty() ? m_padding : 30;
		return {left, 0, std::max(0.0f, width() - left - (m_framed ? m_padding : 0)), height()};
	}

	graphics::TextLayout LineEdit::layoutText() const
	{
		return graphics::TextLayout(text::toUtf8(m_text), m_style, {.scale = scale()});
	}

	int LineEdit::offsetAt(Point point) const
	{
		return layoutText().offsetInLine(0, point.x - textArea().x + m_scroll);
	}

	void LineEdit::scrollToCaret()
	{
		const float caret = layoutText().caret(m_cursor).x;
		const float visible = textArea().width - 2;
		m_scroll = std::clamp(m_scroll, std::max(0.0f, caret - visible), caret);
	}

	Rect LineEdit::caretRect() const
	{
		const Rect area = textArea();
		return {area.x + layoutText().caret(m_cursor).x - m_scroll, 0, 2, height()};
	}

	void LineEdit::paint(Canvas &canvas)
	{
		const bool active = focused();
		if (m_framed)
		{
			canvas.fillRounded(bounds(), theme::kRadius, m_background);
			if (active)
			{
				canvas.strokeRounded(bounds(), theme::kRadius, 1, m_focusedBorder);
			}
			graphics::drawIcon(canvas, m_icon, {16, height() / 2}, 14, active ? theme::kTextSecondary : theme::kTextMuted);
		}
		const Rect area = textArea();
		canvas.save();
		canvas.clip({area.x - 1, 0, area.width + 2, height()});
		if (m_text.empty() && m_composition.empty())
		{
			graphics::TextStyle style = m_style;
			style.color = theme::kTextMuted;
			drawText(canvas, m_placeholder, style, area, Align::Left, graphics::Elide::Right);
		}
		const graphics::TextLayout layout = layoutText();
		const float x = area.x - m_scroll;
		const float y = (height() - layout.height()) / 2;
		const float caret = layout.caret(m_cursor).x;
		if (active && m_cursor != m_anchor)
		{
			const float other = layout.caret(m_anchor).x;
			canvas.fill({x + std::min(caret, other), y, std::abs(caret - other), layout.height()}, theme::kSelection);
		}
		layout.draw(canvas, {x, y});
		if (!m_composition.empty())
		{
			graphics::TextStyle style = m_style;
			style.underline = true;
			const float composed = textWidth(m_composition, style, scale());
			canvas.fill({x + caret, y, composed, layout.height()}, theme::kSurfaceRaised);
			drawText(canvas, m_composition, style, {x + caret, y, composed, layout.height()});
		}
		else if (active && m_cursor == m_anchor && m_blink.visible())
		{
			canvas.fill({x + caret, y, m_framed ? 1.0f : 2.0f, layout.height()}, theme::kText);
		}
		canvas.restore();
	}

	void LineEdit::moveTo(int offset, bool keepAnchor)
	{
		m_cursor = std::clamp(offset, 0, static_cast<int>(m_text.size()));
		if (!keepAnchor)
		{
			m_anchor = m_cursor;
		}
		m_blink.restart();
		scrollToCaret();
		update();
	}

	std::string LineEdit::selected() const
	{
		const int from = std::min(m_cursor, m_anchor);
		return text::toUtf8(m_text.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(std::abs(m_cursor - m_anchor))));
	}

	void LineEdit::replaceSelection(const std::u32string &text)
	{
		const int from = std::min(m_cursor, m_anchor);
		m_undo.push_back({m_text, m_cursor});
		m_redo.clear();
		std::u32string line = text;
		std::replace_if(line.begin(), line.end(), [](char32_t ch) { return ch == U'\n' || ch == U'\r' || ch == U'\t'; }, U' ');
		m_text.replace(static_cast<std::size_t>(from), static_cast<std::size_t>(std::abs(m_cursor - m_anchor)), line);
		moveTo(from + static_cast<int>(line.size()), false);
		if (changed)
		{
			changed();
		}
	}

	void LineEdit::textTyped(const std::string &text)
	{
		m_composition.clear();
		replaceSelection(text::toUtf32(text));
	}

	void LineEdit::textComposed(const std::string &text)
	{
		m_composition = text;
	}

	void LineEdit::focusChanged(bool focused)
	{
		m_composition.clear();
		if (focused)
		{
			m_blink.restart();
		}
		else
		{
			m_blink.stop();
			m_anchor = m_cursor;
		}
		if (focusMoved)
		{
			focusMoved(focused);
		}
	}

	bool LineEdit::mousePressed(const MouseEvent &event)
	{
		focus();
		if (event.button == MouseButton::Middle)
		{
			moveTo(offsetAt(event.position), false);
			replaceSelection(text::toUtf32(window()->host().primarySelection()));
			return true;
		}
		if (event.button != MouseButton::Left)
		{
			return true;
		}
		if (event.clicks == 1)
		{
			moveTo(offsetAt(event.position), event.shift);
			m_selecting = true;
		}
		else if (event.clicks == 2)
		{
			const int offset = offsetAt(event.position);
			m_anchor = editor::previousWord(m_text, std::min(offset + 1, static_cast<int>(m_text.size())));
			moveTo(editor::nextWord(m_text, m_anchor), true);
			while (m_cursor > m_anchor && text::isSpace(m_text[static_cast<std::size_t>(m_cursor - 1)]))
			{
				--m_cursor;
			}
		}
		else
		{
			selectAll();
		}
		return true;
	}

	void LineEdit::mouseMoved(const MouseEvent &event)
	{
		if (m_selecting)
		{
			moveTo(offsetAt(event.position), true);
		}
	}

	bool LineEdit::keyPressed(const KeyEvent &event)
	{
		const bool hasSelection = m_cursor != m_anchor;
		const int size = static_cast<int>(m_text.size());
		const auto remove = [&](int to)
		{
			if (!hasSelection)
			{
				m_anchor = to;
			}
			if (m_cursor != m_anchor)
			{
				replaceSelection({});
			}
		};
		const auto restore = [&](std::vector<State> &from, std::vector<State> &to)
		{
			if (from.empty())
			{
				return;
			}
			to.push_back({m_text, m_cursor});
			m_text = from.back().text;
			const int cursor = from.back().cursor;
			from.pop_back();
			moveTo(cursor, false);
			if (changed)
			{
				changed();
			}
		};
		const int left = event.control ? editor::previousWord(m_text, m_cursor) : editor::previousCharacter(m_text, m_cursor);
		const int right = event.control ? editor::nextWord(m_text, m_cursor) : editor::nextCharacter(m_text, m_cursor);
		switch (event.key)
		{
			case Key::Left:
				moveTo(hasSelection && !event.shift && !event.control ? std::min(m_cursor, m_anchor) : left, event.shift);
				return true;
			case Key::Right:
				moveTo(hasSelection && !event.shift && !event.control ? std::max(m_cursor, m_anchor) : right, event.shift);
				return true;
			case Key::Home:
				moveTo(0, event.shift);
				return true;
			case Key::End:
				moveTo(size, event.shift);
				return true;
			case Key::Backspace:
				remove(left);
				return true;
			case Key::Delete:
				remove(right);
				return true;
			case Key::Return:
				if (!accepted)
				{
					return false;
				}
				accepted();
				return true;
			case Key::Escape:
				if (!cancelled)
				{
					return false;
				}
				cancelled();
				return true;
			case Key::Down:
				if (!movedDown)
				{
					return false;
				}
				movedDown();
				return true;
			default:
				break;
		}
		Host &host = window()->host();
		if (event.isControl(U'a'))
		{
			selectAll();
		}
		else if (event.isControl(U'c') || event.isControl(U'x'))
		{
			if (hasSelection)
			{
				host.setClipboard(selected(), {});
				if (event.isControl(U'x'))
				{
					replaceSelection({});
				}
			}
		}
		else if (event.isControl(U'v'))
		{
			replaceSelection(text::toUtf32(host.clipboardText()));
		}
		else if (event.isControl(U'z'))
		{
			restore(m_undo, m_redo);
		}
		else if (event.isControl(U'y') || event.isControlShift(U'z'))
		{
			restore(m_redo, m_undo);
		}
		else
		{
			return false;
		}
		return true;
	}

	void Scroller::setContent(float height, float textHeight)
	{
		m_content = height;
		m_text = textHeight;
		if (m_offset.target() > limit())
		{
			m_offset.set(limit());
		}
	}

	float Scroller::limit() const
	{
		return std::max(0.0f, m_content - m_widget.height());
	}

	void Scroller::scrollTo(float offset, bool animated)
	{
		const float target = std::clamp(offset, 0.0f, limit());
		if (animated)
		{
			m_offset.animate(m_widget, target, 140);
		}
		else
		{
			m_offset.set(target);
		}
		m_widget.update();
	}

	void Scroller::wheel(float notches)
	{
		constexpr float kStep = 110;
		scrollTo(m_offset.target() - notches * kStep, true);
	}

	Rect Scroller::thumb() const
	{
		const float view = m_widget.height();
		if (m_text <= view || limit() <= 0)
		{
			return {};
		}
		const float length = std::max(24.0f, view * view / m_content);
		return {m_widget.width() - 8, (view - length) * offset() / limit(), 6, length};
	}

	bool Scroller::overBar(Point point) const
	{
		return thumb().height > 0 && point.x >= m_widget.width() - 10;
	}

	void Scroller::paint(Canvas &canvas, bool hovered) const
	{
		const Rect bar = thumb();
		if (bar.height <= 0 || (!m_persistent && !hovered && !m_dragging && !m_offset.running()))
		{
			return;
		}
		if (m_persistent)
		{
			canvas.fill({m_widget.width() - 10, 0, 10, m_widget.height()}, Color::white(0.03f));
		}
		canvas.fillRounded({bar.x, bar.y + 2, bar.width, bar.height - 4}, 3, Color::white(m_dragging ? 0.28f : 0.16f));
	}

	bool Scroller::press(Point point)
	{
		if (!overBar(point))
		{
			return false;
		}
		const Rect bar = thumb();
		if (point.y < bar.y || point.y > bar.bottom())
		{
			scrollTo((point.y - bar.height / 2) / (m_widget.height() - bar.height) * limit());
		}
		m_dragging = true;
		m_dragStart = point.y;
		m_dragOffset = m_offset.target();
		return true;
	}

	bool Scroller::drag(Point point)
	{
		if (!m_dragging)
		{
			return false;
		}
		const float space = m_widget.height() - thumb().height;
		scrollTo(m_dragOffset + (point.y - m_dragStart) / std::max(1.0f, space) * limit());
		return true;
	}
}
