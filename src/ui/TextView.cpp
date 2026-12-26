#include "ui/TextView.h"
#include "base/Text.h"
#include "editor/Html.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <cmath>

namespace sn::ui
{
	using editor::BlockInfo;
	using markdown::BlockKind;
	using markdown::ListKind;
	using markdown::TaskState;
	namespace style = markdown::style;

	namespace
	{
		constexpr float kTopMargin = 22;
		constexpr float kIndent = 26;
		constexpr float kQuoteIndent = 18;
		constexpr float kCodeFontSize = 14;
		constexpr float kHeadingSizes[] = {30, 24, 20, 17, 15, 14};
		constexpr Color kChecked = Color::rgb(0x7a7a7a);

		struct Spacing
		{
			float top = 0;
			float bottom = 2;
			float lineHeight = 1.18f;
		};

		Spacing spacingOf(const BlockInfo &info)
		{
			switch (info.kind)
			{
				case BlockKind::Heading:
					return info.headingLevel <= 2 ? Spacing{16, 8, 1.2f} : Spacing{10, 6, 1.2f};
				case BlockKind::CodeBlock:
				case BlockKind::Raw:
					return {14, 22, 1.35f};
				case BlockKind::Rule:
					return {4, 14, 1};
				default:
					return {};
			}
		}

		float leftOf(const BlockInfo &info)
		{
			return static_cast<float>(info.quoteDepth) * kQuoteIndent + static_cast<float>(info.depth()) * kIndent + (info.isCode() ? 2 : 0);
		}

		graphics::TextStyle textStyleFor(const BlockInfo &info, const editor::CharFormat &format)
		{
			graphics::TextStyle result = theme::textStyle(theme::kEditorFontSize, theme::kText);
			if (info.isCode())
			{
				result.font.family = graphics::FontFamily::Monospace;
				result.font.size = kCodeFontSize;
				result.color = info.kind == BlockKind::Raw ? theme::kTextSecondary : theme::kCodeText;
				return result;
			}
			if (info.kind == BlockKind::Heading)
			{
				result.font.size = kHeadingSizes[std::clamp(info.headingLevel, 1, 6) - 1];
				result.font.weight = 600;
			}
			if (info.quoteDepth > 0)
			{
				result.color = theme::kTextSecondary;
			}
			if (info.task == TaskState::Checked)
			{
				result.color = kChecked;
			}
			if (format.style & style::kBold)
			{
				result.font.weight = 700;
			}
			result.font.italic = format.style & style::kItalic;
			result.strike = format.style & style::kStrike;
			result.underline = format.style & style::kUnderline;
			if (format.style & style::kCode)
			{
				result.font.family = graphics::FontFamily::Monospace;
				if (info.kind != BlockKind::Heading)
				{
					result.font.size = kCodeFontSize;
				}
				result.color = theme::kCodeText;
				result.background = theme::kCodeBackground;
			}
			if (format.style & style::kRaw)
			{
				result.color = theme::kTextSecondary;
			}
			if (format.link != 0)
			{
				result.color = theme::kAccent;
			}
			return result;
		}

		// numbers of ordered lists and bullets of the others
		std::vector<std::string> listMarkers(const editor::TextDocument &document)
		{
			struct Level
			{
				ListKind kind = ListKind::None;
				bool task = false;
				int number = 0;
			};

			std::vector<std::string> markers;
			std::vector<Level> levels;
			int previousQuote = -1;
			for (const editor::TextBlock &block : document.blocks())
			{
				const BlockInfo &info = block.info;
				if (info.quoteDepth != previousQuote)
				{
					levels.clear();
				}
				previousQuote = info.quoteDepth;
				markers.emplace_back();
				if (!info.isListItem())
				{
					levels.resize(std::min(levels.size(), static_cast<std::size_t>(info.indent)));
					continue;
				}
				levels.resize(static_cast<std::size_t>(std::max(1, info.listLevel)));
				Level &level = levels.back();
				const bool task = info.task != TaskState::None;
				const bool continues = level.kind == info.list && level.task == task;
				level = {info.list, task, continues ? level.number + 1 : info.listStart};
				if (info.list == ListKind::Ordered)
				{
					markers.back() = std::to_string(level.number) + ".";
				}
			}
			return markers;
		}
	}

	TextView::TextView(Widget *parent, editor::EditorController &editor):
		Widget(parent),
		m_editor(editor),
		m_scroller(*this, true),
		m_blink(*this),
		m_menu(add<Menu>()),
		m_autoScroll(30,
			[this]
			{
				if (!m_selecting)
				{
					return;
				}
				const float beyond = m_dragPoint.y < 0 ? m_dragPoint.y : m_dragPoint.y > height() ? m_dragPoint.y - height() : 0;
				if (beyond != 0)
				{
					m_scroller.scrollTo(m_scroller.offset() + beyond * 0.4f);
					m_editor.setCursor(positionAt(m_dragPoint), true);
				}
				m_autoScroll.start();
			}
		)
	{
		m_connections.push_back(m_editor.contentModified.connect([this] { refresh(); }));
		m_connections.push_back(m_editor.loaded.connect([this] { refresh(); }));
		m_connections.push_back(m_editor.selectionChanged.connect(
			[this]
			{
				m_blink.restart();
				if (!focused())
				{
					m_blink.stop();
				}
				else if (!m_selecting)
				{
					ensureCaretVisible();
				}
				update();
			}
		));
	}

	void TextView::layout()
	{
		m_columnWidth = std::max(280.0f, std::min(theme::kEditorMaxWidth, width() - 96));
		m_columnX = std::round((width() - m_columnWidth) / 2);
		refresh();
	}

	std::shared_ptr<const graphics::TextLayout> TextView::layoutBlock(const editor::TextBlock &block, float width) const
	{
		std::vector<graphics::TextSpan> spans;
		for (std::size_t i = 0; i < block.formats.size(); ++i)
		{
			if (i == 0 || block.formats[i] != block.formats[i - 1])
			{
				spans.push_back({0, textStyleFor(block.info, block.formats[i])});
			}
			++spans.back().length;
		}
		spans.push_back({1, textStyleFor(block.info, {})}); // height of an empty line
		return std::make_shared<graphics::TextLayout>(block.text, spans, graphics::TextLayout::Options{.width = width, .lineHeight = spacingOf(block.info).lineHeight, .scale = scale()});
	}

	void TextView::refresh()
	{
		if (m_columnWidth <= 0)
		{
			return;
		}
		if (m_layoutWidth != m_columnWidth || m_layoutScale != scale())
		{
			m_layouts.clear();
			m_layoutWidth = m_columnWidth;
			m_layoutScale = scale();
		}
		const editor::TextDocument &document = m_editor.document();
		const std::vector<std::string> markers = listMarkers(document);
		std::map<std::uint64_t, std::shared_ptr<const graphics::TextLayout>> layouts;
		m_blocks.clear();
		float y = 0;
		float previousMargin = 0;
		for (std::size_t i = 0; i < document.blocks().size(); ++i)
		{
			const editor::TextBlock &block = document.blocks()[i];
			const Spacing spacing = spacingOf(block.info);
			PlacedBlock placed;
			placed.x = leftOf(block.info);
			const auto known = m_layouts.find(block.id);
			placed.text = known != m_layouts.end() ? known->second : layoutBlock(block, std::max(60.0f, m_columnWidth - placed.x - (block.info.isCode() ? 2 : 0)));
			layouts[block.id] = placed.text;
			placed.marker = markers[i];
			y += i == 0 ? 0 : std::max(previousMargin, spacing.top);
			placed.y = y;
			y += placed.text->height();
			previousMargin = spacing.bottom;
			m_blocks.push_back(std::move(placed));
		}
		m_layouts = std::move(layouts);
		m_textHeight = y + previousMargin;
		const float content = kTopMargin + m_textHeight;
		m_scroller.setContent(std::max(height(), content + height() * 0.35f), content);
		update();
	}

	Point TextView::origin() const
	{
		return {m_columnX, kTopMargin - m_scroller.offset()};
	}

	void TextView::scrollToTop()
	{
		m_scroller.scrollTo(0);
	}

	Rect TextView::positionRect(int position) const
	{
		if (m_blocks.empty())
		{
			return {};
		}
		const editor::TextDocument &document = m_editor.document();
		const int index = document.blockIndex(position);
		const PlacedBlock &block = m_blocks[static_cast<std::size_t>(index)];
		return block.text->caret(position - document.blockStart(index)).moved(origin().x + block.x, origin().y + block.y);
	}

	int TextView::positionAt(Point point) const
	{
		if (m_blocks.empty())
		{
			return 0;
		}
		const float y = point.y - origin().y;
		std::size_t index = 0;
		while (index + 1 < m_blocks.size() && y >= (m_blocks[index].y + m_blocks[index].text->height() + m_blocks[index + 1].y) / 2)
		{
			++index;
		}
		if (index + 1 == m_blocks.size() && y > m_textHeight)
		{
			return m_editor.document().length();
		}
		const PlacedBlock &block = m_blocks[index];
		return m_editor.document().blockStart(static_cast<int>(index)) + block.text->offsetAt({point.x - origin().x - block.x, y - block.y});
	}

	Rect TextView::caretRect() const
	{
		return positionRect(m_editor.cursor());
	}

	void TextView::ensureCaretVisible()
	{
		const Rect caret = caretRect().moved(0, m_scroller.offset());
		const float offset = m_scroller.offset();
		if (caret.y - 24 < offset)
		{
			m_scroller.scrollTo(caret.y - 24);
		}
		else if (caret.bottom() + 48 > offset + height())
		{
			m_scroller.scrollTo(caret.bottom() + 48 - height());
		}
	}

	void TextView::paintDecorations(Canvas &canvas, std::size_t first, std::size_t last) const
	{
		const Point base = origin();
		for (std::size_t i = first; i <= last; ++i)
		{
			const BlockInfo &info = m_editor.document().block(static_cast<int>(i)).info;
			const PlacedBlock &block = m_blocks[i];
			const float top = base.y + block.y;
			const float bottom = top + block.text->height();
			for (int depth = 1; depth <= info.quoteDepth; ++depth)
			{
				// bars of neighbouring blocks touch each other
				const bool joined = i + 1 < m_blocks.size() && m_editor.document().block(static_cast<int>(i) + 1).info.quoteDepth >= depth;
				const bool continues = i > 0 && m_editor.document().block(static_cast<int>(i) - 1).info.quoteDepth >= depth;
				const float from = continues ? top - 1 : top + 2;
				const float to = joined ? base.y + m_blocks[i + 1].y : bottom - 2;
				const float x = base.x + static_cast<float>(depth - 1) * kQuoteIndent + 1;
				canvas.fill({x, from, 3, to - from}, theme::kQuoteBar);
			}
			if (info.isCode())
			{
				const float x = base.x + static_cast<float>(info.quoteDepth) * kQuoteIndent + static_cast<float>(info.indent) * kIndent - 12;
				const Rect box{x, top - 9, base.x + m_columnWidth - x + 12, bottom - top + 18};
				canvas.fillRounded(box, theme::kRadius, theme::kCodeBackground);
				canvas.strokeRounded(box, theme::kRadius, 1, Color::rgb(0x2e2e2e));
			}
			else if (info.kind == BlockKind::Rule)
			{
				canvas.fill({base.x, (top + bottom) / 2, m_columnWidth, 1}, theme::kBorder);
			}
		}
	}

	void TextView::paintMarker(Canvas &canvas, std::size_t index) const
	{
		const BlockInfo &info = m_editor.document().block(static_cast<int>(index)).info;
		if (!info.isListItem())
		{
			return;
		}
		const PlacedBlock &block = m_blocks[index];
		const float x = origin().x + block.x;
		const float y = origin().y + block.y;
		// middle of the small letters
		const float middle = y + block.text->lines().front().baseline - theme::kEditorFontSize * 0.33f;
		if (info.task != TaskState::None)
		{
			const Rect box{x - 25, std::round(middle - 7), 15, 15};
			const bool checked = info.task == TaskState::Checked;
			if (checked)
			{
				canvas.fillRounded(box, 4, theme::kAccent);
				graphics::drawIcon(canvas, "check", box.center(), 11, theme::kOnAccent, 2);
			}
			else
			{
				canvas.strokeRounded(box, 4, 1.5f, Color::rgb(0x6a6a6a));
			}
			return;
		}
		const Color color = info.quoteDepth > 0 ? theme::kTextSecondary : theme::kText;
		if (info.list == ListKind::Ordered)
		{
			const graphics::TextStyle style = theme::textStyle(theme::kEditorFontSize, color);
			const graphics::TextLayout number(block.marker, style, {.scale = scale()});
			number.draw(canvas, {x - 7 - number.width(), y + block.text->lines().front().baseline - number.lines().front().baseline});
			return;
		}
		const Rect bullet{x - 15, std::round(middle - 1.5f), 5, 5};
		switch ((info.listLevel - 1) % 3)
		{
			case 0:
				canvas.fillRounded(bullet, 2.5f, color);
				break;
			case 1:
				canvas.strokeRounded(bullet.grown(0.5f), 3, 1, color);
				break;
			default:
				canvas.fill(bullet, color);
				break;
		}
	}

	void TextView::paint(Canvas &canvas)
	{
		canvas.save();
		canvas.clip(bounds());
		canvas.fill(bounds(), theme::kBackground);
		const Point base = origin();
		std::size_t first = 0;
		while (first + 1 < m_blocks.size() && base.y + m_blocks[first + 1].y < -30)
		{
			++first;
		}
		std::size_t last = first;
		while (last + 1 < m_blocks.size() && base.y + m_blocks[last + 1].y < height() + 30)
		{
			++last;
		}
		const editor::TextDocument &document = m_editor.document();
		if (!m_blocks.empty())
		{
			paintDecorations(canvas, first, last);
		}
		for (std::size_t i = first; i < m_blocks.size() && i <= last; ++i)
		{
			const PlacedBlock &block = m_blocks[i];
			const Point position{base.x + block.x, base.y + block.y};
			const int start = document.blockStart(static_cast<int>(i));
			const int end = document.blockEnd(static_cast<int>(i));
			if (m_editor.hasSelection())
			{
				for (const Rect &area : block.text->areas(m_editor.selectionStart() - start, m_editor.selectionEnd() - start))
				{
					canvas.fill(area.moved(position.x, position.y), theme::kSelection);
				}
				// a selected line end
				if (m_editor.selectionStart() <= end && m_editor.selectionEnd() > end)
				{
					const Rect caret = block.text->caret(end - start);
					canvas.fill({position.x + caret.x, position.y + caret.y, 6, caret.height}, theme::kSelection);
				}
			}
			block.text->draw(canvas, position);
			paintMarker(canvas, i);
		}
		if (focused() && !m_editor.hasSelection())
		{
			const Rect caret = caretRect();
			if (!m_composition.empty())
			{
				graphics::TextStyle style = theme::textStyle(theme::kEditorFontSize, theme::kText);
				style.underline = true;
				const Rect box{caret.x, caret.y, textWidth(m_composition, style, scale()), caret.height};
				canvas.fill(box, theme::kSurfaceRaised);
				drawText(canvas, m_composition, style, box);
			}
			else if (m_blink.visible())
			{
				canvas.fill({caret.x, caret.y, 2, caret.height}, theme::kAccent);
			}
		}
		m_scroller.paint(canvas, hovered());
		canvas.restore();
	}

	int TextView::taskAt(Point point) const
	{
		const int position = positionAt(point);
		if (!m_editor.isTaskItemAt(position))
		{
			return -1;
		}
		const int start = m_editor.document().blockStart(m_editor.document().blockIndex(position));
		const Rect line = positionRect(start);
		return point.x < line.x && point.x > line.x - 30 && point.y >= line.y - 2 && point.y <= line.bottom() + 2 ? start : -1;
	}

	std::string TextView::linkAt(Point point) const
	{
		const int position = positionAt(point);
		const editor::TextDocument &document = m_editor.document();
		const int index = document.blockIndex(position);
		const int start = document.blockStart(index);
		const PlacedBlock &block = m_blocks[static_cast<std::size_t>(index)];
		// the nearest position can be on either side of the character
		for (const int offset : {position - start, position - start - 1})
		{
			if (offset < 0)
			{
				continue;
			}
			for (const Rect &area : block.text->areas(offset, offset + 1))
			{
				if (area.moved(origin().x + block.x, origin().y + block.y).contains(point))
				{
					return m_editor.linkAt(start + offset);
				}
			}
		}
		return {};
	}

	CursorShape TextView::cursorShape(Point point) const
	{
		if (m_scroller.dragging() || m_scroller.overBar(point))
		{
			return CursorShape::Arrow;
		}
		return !m_blocks.empty() && (taskAt(point) >= 0 || !linkAt(point).empty()) ? CursorShape::Hand : CursorShape::Text;
	}

	std::string TextView::tooltip(Point point) const
	{
		const std::string link = m_blocks.empty() ? std::string() : linkAt(point);
		return link.empty() ? std::string() : link + "\nCtrl+click to open";
	}

	bool TextView::mousePressed(const MouseEvent &event)
	{
		if (event.button == MouseButton::Left && m_scroller.press(event.position))
		{
			return true;
		}
		focus();
		m_wantedX = -1;
		const int position = positionAt(event.position);
		if (event.button == MouseButton::Right)
		{
			if (!m_editor.hasSelection() || position < m_editor.selectionStart() || position > m_editor.selectionEnd())
			{
				m_editor.setCursor(position);
			}
			openMenu(toWindow(event.position));
			return true;
		}
		if (event.button == MouseButton::Middle)
		{
			m_editor.setCursor(position);
			m_editor.pasteText(window()->host().primarySelection());
			return true;
		}
		if (const std::string link = linkAt(event.position); event.control && !link.empty())
		{
			linkOpened(link);
			return true;
		}
		if (const int task = taskAt(event.position); task >= 0)
		{
			m_editor.setCursor(task);
			m_editor.toggleTaskAt(task);
			return true;
		}
		if (event.clicks == 2)
		{
			m_editor.selectWordAt(position);
			return true;
		}
		if (event.clicks > 2)
		{
			m_editor.selectBlockAt(position);
			return true;
		}
		m_selecting = true;
		m_dragPoint = event.position;
		m_autoScroll.start();
		m_editor.setCursor(position, event.shift);
		return true;
	}

	void TextView::mouseMoved(const MouseEvent &event)
	{
		if (m_scroller.drag(event.position))
		{
			return;
		}
		if (m_selecting)
		{
			m_dragPoint = event.position;
			m_editor.setCursor(positionAt(event.position), true);
		}
	}

	void TextView::mouseReleased(const MouseEvent &)
	{
		m_scroller.release();
		m_selecting = false;
		m_autoScroll.stop();
		if (m_editor.hasSelection())
		{
			window()->host().setPrimarySelection(m_editor.selectedText());
		}
		update();
	}

	bool TextView::wheel(float notches)
	{
		m_scroller.wheel(notches);
		return true;
	}

	void TextView::focusChanged(bool focused)
	{
		m_composition.clear();
		if (focused)
		{
			m_blink.restart();
		}
		else
		{
			m_blink.stop();
			m_selecting = false;
		}
	}

	void TextView::textTyped(const std::string &text)
	{
		m_composition.clear();
		m_wantedX = -1;
		m_editor.typeText(text);
	}

	void TextView::textComposed(const std::string &text)
	{
		m_composition = text;
	}

	void TextView::moveVertically(int lines, bool keepAnchor)
	{
		const Rect caret = caretRect();
		const float x = m_wantedX >= 0 ? m_wantedX : caret.x;
		const editor::TextDocument &document = m_editor.document();
		int index = document.blockIndex(m_editor.cursor());
		int line = m_blocks[static_cast<std::size_t>(index)].text->lineAt(m_editor.cursor() - document.blockStart(index));
		const int step = lines > 0 ? 1 : -1;
		for (int left = std::abs(lines); left > 0; --left)
		{
			line += step;
			const int count = static_cast<int>(m_blocks[static_cast<std::size_t>(index)].text->lines().size());
			if (line >= 0 && line < count)
			{
				continue;
			}
			index += step;
			if (index < 0 || index >= document.blockCount())
			{
				m_editor.setCursor(step > 0 ? document.length() : 0, keepAnchor);
				m_wantedX = x;
				return;
			}
			line = step > 0 ? 0 : static_cast<int>(m_blocks[static_cast<std::size_t>(index)].text->lines().size()) - 1;
		}
		const PlacedBlock &block = m_blocks[static_cast<std::size_t>(index)];
		m_editor.setCursor(document.blockStart(index) + block.text->offsetInLine(line, x - origin().x - block.x), keepAnchor);
		m_wantedX = x;
	}

	void TextView::moveToLineEdge(bool end, bool keepAnchor)
	{
		const editor::TextDocument &document = m_editor.document();
		const int index = document.blockIndex(m_editor.cursor());
		const int start = document.blockStart(index);
		const graphics::TextLayout &text = *m_blocks[static_cast<std::size_t>(index)].text;
		const int line = text.lineAt(m_editor.cursor() - start);
		m_editor.setCursor(start + text.offsetInLine(line, end ? 1e8f : -1e8f), keepAnchor);
	}

	bool TextView::keyPressed(const KeyEvent &event)
	{
		if (m_blocks.empty())
		{
			return false;
		}
		const int cursor = m_editor.cursor();
		const bool vertical = event.key == Key::Up || event.key == Key::Down || event.key == Key::PageUp || event.key == Key::PageDown;
		if (!vertical)
		{
			m_wantedX = -1;
		}
		const int page = std::max(1, static_cast<int>(height() / 26) - 1);
		switch (event.key)
		{
			case Key::Left:
				m_editor.setCursor(m_editor.hasSelection() && !event.shift && !event.control ? m_editor.selectionStart() : event.control ? m_editor.wordLeft(cursor) : m_editor.characterLeft(cursor), event.shift);
				return true;
			case Key::Right:
				m_editor.setCursor(m_editor.hasSelection() && !event.shift && !event.control ? m_editor.selectionEnd() : event.control ? m_editor.wordRight(cursor) : m_editor.characterRight(cursor), event.shift);
				return true;
			case Key::Up:
				moveVertically(-1, event.shift);
				return true;
			case Key::Down:
				moveVertically(1, event.shift);
				return true;
			case Key::PageUp:
				moveVertically(-page, event.shift);
				return true;
			case Key::PageDown:
				moveVertically(page, event.shift);
				return true;
			case Key::Home:
			case Key::End:
				if (event.control)
				{
					m_editor.setCursor(event.key == Key::End ? m_editor.document().length() : 0, event.shift);
				}
				else
				{
					moveToLineEdge(event.key == Key::End, event.shift);
				}
				return true;
			default:
				return handleEditingKey(event) || handleFormattingKey(event);
		}
	}

	bool TextView::handleEditingKey(const KeyEvent &event)
	{
		switch (event.key)
		{
			case Key::Return:
				if (event.control || event.alt)
				{
					return false;
				}
				m_editor.insertReturn(event.shift);
				return true;
			case Key::Backspace:
				m_editor.backspace(event.control);
				return true;
			case Key::Delete:
				if (event.shift)
				{
					copy(true);
				}
				else
				{
					m_editor.deleteForward(event.control);
				}
				return true;
			case Key::Tab:
				if (event.control)
				{
					return false;
				}
				m_editor.insertTab(event.shift);
				return true;
			default:
				break;
		}
		if (event.isControl(U'c') || event.isControl(U'x'))
		{
			copy(event.isControl(U'x'));
		}
		else if (event.isControl(U'v'))
		{
			paste();
		}
		else if (event.isControlShift(U'v'))
		{
			m_editor.pasteText(window()->host().clipboardText());
		}
		else if (event.isControl(U'a'))
		{
			m_editor.selectAll();
		}
		else if (event.isControl(U'z'))
		{
			m_editor.undo();
		}
		else if (event.isControl(U'y') || event.isControlShift(U'z'))
		{
			m_editor.redo();
		}
		else
		{
			return false;
		}
		return true;
	}

	bool TextView::handleFormattingKey(const KeyEvent &event)
	{
		if (event.isControl(U'b'))
		{
			m_editor.toggleStyle(style::kBold);
		}
		else if (event.isControl(U'i'))
		{
			m_editor.toggleStyle(style::kItalic);
		}
		else if (event.isControl(U'u'))
		{
			m_editor.toggleStyle(style::kUnderline);
		}
		else if (event.isControl(U'e'))
		{
			m_editor.toggleStyle(style::kCode);
		}
		else if (event.isControl(U'k'))
		{
			linkRequested();
		}
		else if (event.isControlShift(U'x'))
		{
			m_editor.toggleStyle(style::kStrike);
		}
		else if (event.isControlShift(U'q'))
		{
			m_editor.toggleQuote();
		}
		else if (event.isControlShift(U'c'))
		{
			m_editor.toggleCodeBlock();
		}
		else
		{
			return false;
		}
		return true;
	}

	void TextView::copy(bool cut)
	{
		if (!m_editor.hasSelection())
		{
			return;
		}
		window()->host().setClipboard(m_editor.selectedText(), m_editor.plainText() ? std::string() : editor::toHtml(m_editor.selectedContent()));
		if (cut)
		{
			m_editor.removeSelection();
		}
	}

	void TextView::paste()
	{
		Host &host = window()->host();
		const std::string html = m_editor.plainText() || m_editor.codeBlock() ? std::string() : host.clipboardHtml();
		const markdown::Document content = editor::fromHtml(html);
		if (content.blocks.empty())
		{
			m_editor.pasteText(host.clipboardText());
		}
		else
		{
			m_editor.pasteContent(content);
		}
	}

	void TextView::openMenu(Point position)
	{
		const bool selection = m_editor.hasSelection();
		const bool formatted = !m_editor.plainText();
		const bool link = !m_editor.link().empty();
		std::vector<Menu::Item> items{
			{"Cut", "", "Ctrl+X", [this] { copy(true); }, selection},
			{"Copy", "", "Ctrl+C", [this] { copy(false); }, selection},
			{"Paste", "", "Ctrl+V", [this] { paste(); }, !window()->host().clipboardText().empty()},
			{},
			{"Bold", "", "Ctrl+B", [this] { m_editor.toggleStyle(style::kBold); }, formatted},
			{"Italic", "", "Ctrl+I", [this] { m_editor.toggleStyle(style::kItalic); }, formatted},
			{link ? "Edit link…" : "Add link…", "link", "Ctrl+K", [this] { linkRequested(); }, formatted},
		};
		if (link)
		{
			items.push_back({"Open link", "external", "", [this] { linkOpened(m_editor.link()); }});
		}
		items.push_back({"Clear formatting", "clear", "", [this] { m_editor.clearFormatting(); }, formatted});
		items.emplace_back();
		items.push_back({"Select all", "", "Ctrl+A", [this] { m_editor.selectAll(); }});
		m_menu.openAt(position, std::move(items));
	}
}
