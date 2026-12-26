#include "ui/EditorPane.h"
#include "base/Text.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <cmath>

namespace sn::ui
{
	namespace style = markdown::style;
	using ListType = editor::EditorController::ListType;

	namespace
	{
		constexpr float kPathTop = 22;
		constexpr float kTitleTop = 50;
		constexpr float kTitleHeight = 36;
		constexpr float kToolbarTop = 98;
		constexpr float kToolbarHeight = 34;
		constexpr float kDividerTop = 140;
		constexpr float kBannerHeight = 52;
	}

	FormatToolbar::FormatToolbar(Widget *parent, editor::EditorController &editor): Widget(parent), m_editor(editor)
	{
		const auto letter = [](int weight) { return theme::textStyle(13, theme::kText, weight); };
		const auto addStyle = [&](const std::string &label, graphics::TextStyle look, const std::string &tooltip, std::uint32_t flag)
		{
			addLetter(label, look, tooltip, [this, flag] { m_editor.toggleStyle(flag); }, [this, flag] { return m_editor.hasStyle(flag); });
		};
		graphics::TextStyle italic = letter(500);
		italic.font.italic = true;
		graphics::TextStyle underline = letter(500);
		underline.underline = true;
		graphics::TextStyle strike = letter(500);
		strike.strike = true;
		addStyle("B", letter(700), "Bold  (Ctrl+B)", style::kBold);
		addStyle("I", italic, "Italic  (Ctrl+I)", style::kItalic);
		addStyle("U", underline, "Underline  (Ctrl+U)", style::kUnderline);
		addStyle("S", strike, "Strikethrough  (Ctrl+Shift+X)", style::kStrike);
		addButton("code", "Inline code  (Ctrl+E)", [this] { m_editor.toggleStyle(style::kCode); }, [this] { return m_editor.hasStyle(style::kCode); });
		m_items.emplace_back();
		for (int level = 1; level <= 3; ++level)
		{
			const std::string number = std::to_string(level);
			addLetter("H" + number, letter(500), "Heading " + number + "  (Ctrl+" + number + ")", [this, level] { m_editor.setHeading(level); }, [this, level] { return m_editor.headingLevel() == level; });
		}
		m_items.emplace_back();
		const auto addList = [&](const std::string &icon, const std::string &tooltip, ListType type) { addButton(icon, tooltip, [this, type] { m_editor.toggleList(type); }, [this, type] { return m_editor.listType() == type; }); };
		addList("listBullet", "Bulleted list  (Ctrl+Shift+8)", ListType::BulletList);
		addList("listNumber", "Numbered list  (Ctrl+Shift+7)", ListType::NumberedList);
		addList("checklist", "Checklist  (Ctrl+Shift+9)", ListType::CheckList);
		m_items.emplace_back();
		addButton("quote", "Quote  (Ctrl+Shift+Q)", [this] { m_editor.toggleQuote(); }, [this] { return m_editor.quote(); });
		addButton("codeBlock", "Code block  (Ctrl+Shift+C)", [this] { m_editor.toggleCodeBlock(); }, [this] { return m_editor.codeBlock(); });
		m_link = &add<IconButton>("link", "Link  (Ctrl+K)", [this] { linkRequested(m_link->geometry().x); });
		m_items.push_back({m_link, [this] { return !m_editor.link().empty(); }});
		addButton("rule", "Separator", [this] { m_editor.insertRule(); }, [] { return false; });
	}

	IconButton &FormatToolbar::addButton(const std::string &icon, const std::string &tooltip, std::function<void()> action, std::function<bool()> active)
	{
		IconButton &button = add<IconButton>(icon, tooltip,
			[this, action = std::move(action)]
			{
				action();
				acted();
			}
		);
		m_items.push_back({&button, std::move(active)});
		return button;
	}

	void FormatToolbar::addLetter(const std::string &letter, const graphics::TextStyle &style, const std::string &tooltip, std::function<void()> action, std::function<bool()> active)
	{
		addButton("", tooltip, std::move(action), std::move(active)).setLabel(letter, style);
	}

	void FormatToolbar::updateState()
	{
		for (const Item &item : m_items)
		{
			if (item.button)
			{
				item.button->setActive(item.active());
			}
		}
	}

	void FormatToolbar::layout()
	{
		m_dividers.clear();
		float x = -m_scroll;
		for (const Item &item : m_items)
		{
			if (!item.button)
			{
				m_dividers.push_back(x + 5);
				x += 12;
				continue;
			}
			const float buttonWidth = item.button->naturalWidth();
			item.button->setGeometry({x, 3, buttonWidth, 28});
			x += buttonWidth + 1;
		}
		m_contentWidth = x + m_scroll;
		const float limit = std::max(0.0f, m_contentWidth - width());
		if (m_scroll > limit)
		{
			m_scroll = limit;
			layout();
		}
	}

	bool FormatToolbar::wheel(float notches)
	{
		if (m_contentWidth <= width())
		{
			return false;
		}
		m_scroll = std::clamp(m_scroll - notches * 60, 0.0f, m_contentWidth - width());
		layout();
		update();
		return true;
	}

	void FormatToolbar::paint(Canvas &canvas)
	{
		for (const float x : m_dividers)
		{
			canvas.fill({x, 9, 1, 16}, theme::kBorder);
		}
	}

	ExternalChangeBanner::ExternalChangeBanner(Widget *parent, AppController &app):
		Widget(parent),
		m_app(app),
		m_theirs(add<Button>("", [this] { m_app.loadTheirs(); })),
		m_mine(add<Button>("", [this] { m_app.keepMine(); }, Button::Kind::Primary))
	{
	}

	void ExternalChangeBanner::updateState()
	{
		const bool deleted = m_app.externalState() == AppController::ExternalState::ExternalDeleted;
		setVisible(m_app.externalState() != AppController::ExternalState::NoExternalChange);
		m_theirs.setText(deleted ? "Close note" : "Load their version");
		m_mine.setText(deleted ? "Save it again" : "Keep my version");
	}

	void ExternalChangeBanner::layout()
	{
		const float mine = m_mine.naturalWidth();
		const float theirs = m_theirs.naturalWidth();
		m_mine.setGeometry({width() - 10 - mine, 10, mine, 32});
		m_theirs.setGeometry({width() - 20 - mine - theirs, 10, theirs, 32});
	}

	void ExternalChangeBanner::paint(Canvas &canvas)
	{
		canvas.fillRounded(bounds(), theme::kRadius, Color::rgb(0x2a2419));
		canvas.strokeRounded(bounds(), theme::kRadius, 1, Color::rgb(0x5a4a2e));
		graphics::drawIcon(canvas, "warning", {22, height() / 2}, 16, theme::kAccent);
		const bool deleted = m_app.externalState() == AppController::ExternalState::ExternalDeleted;
		const char *message = deleted ? "This note was deleted or moved by another program." : "This note was changed by another program while you were editing it.";
		const graphics::TextStyle style = theme::textStyle(theme::kFontSize, theme::kText);
		const float space = std::max(20.0f, m_theirs.geometry().x - 50);
		const float textHeight = paragraphHeight(message, style, space, scale());
		canvas.save();
		canvas.clip(bounds());
		drawParagraph(canvas, message, style, {40, (height() - textHeight) / 2, space, textHeight});
		canvas.restore();
	}

	EditorPane::EditorPane(Widget *parent, AppController &app):
		Widget(parent),
		m_app(app),
		m_title(add<LineEdit>()),
		m_pin(add<IconButton>("pin", "", [this] { m_app.togglePinned(m_app.currentNotePath()); }, 14.0f)),
		m_toolbar(add<FormatToolbar>(*app.editor())),
		m_banner(add<ExternalChangeBanner>(app)),
		m_text(add<TextView>(*app.editor())),
		m_newNote(add<Button>("New note", [this] { noteRequested(); }, Button::Kind::Primary)),
		m_linkPopup(add<LinkPopup>(app))
	{
		m_title.setFramed(false);
		m_title.setTextStyle(theme::textStyle(theme::kFontSizeTitle, theme::kText, 600));
		m_title.setPlaceholder("Untitled");
		m_title.accepted = [this] { focusEditor(); };
		m_title.movedDown = [this] { focusEditor(); };
		m_title.cancelled = [this]
		{
			m_title.setText(m_app.currentNoteName());
			focusEditor();
		};
		m_title.focusMoved = [this](bool focused)
		{
			if (!focused)
			{
				commitTitle();
			}
		};
		m_toolbar.acted = [this] { focusEditor(); };
		m_toolbar.linkRequested = [this](float x) { requestLink(x); };
		m_text.linkRequested = [this] { requestLink(); };
		m_text.linkOpened = [this](const std::string &link) { m_app.openLink(link); };

		m_connections.push_back(m_app.aboutToLeaveNote.connect(
			[this]
			{
				// a name still being typed belongs to the note that is left
				if (m_title.focused())
				{
					focusEditor();
				}
			}
		));
		m_connections.push_back(m_app.noteLoaded.connect([this] { m_text.scrollToTop(); }));
		m_connections.push_back(m_app.currentNoteChanged.connect([this] { updateNote(); }));
		m_connections.push_back(m_app.currentNotePinnedChanged.connect([this] { updateNote(); }));
		m_connections.push_back(m_app.externalStateChanged.connect([this] { updateNote(); }));
		m_connections.push_back(m_app.editor()->selectionChanged.connect([this] { m_toolbar.updateState(); }));
		m_connections.push_back(m_app.editor()->loaded.connect([this] { updateNote(); }));
		updateNote();
	}

	void EditorPane::updateNote()
	{
		const bool open = m_app.hasCurrentNote();
		if (!m_title.focused() && m_title.text() != m_app.currentNoteName())
		{
			m_title.setText(m_app.currentNoteName());
		}
		m_title.setVisible(open);
		m_pin.setVisible(open);
		m_text.setVisible(open);
		m_toolbar.setVisible(open && !m_app.editor()->plainText());
		m_newNote.setVisible(!open);
		m_pin.setActive(m_app.currentNotePinned());
		m_pin.setTooltip(m_app.currentNotePinned() ? "Unpin  (Ctrl+Shift+P)" : "Pin to top  (Ctrl+Shift+P)");
		m_banner.updateState();
		m_toolbar.updateState();
		layout();
		update();
	}

	void EditorPane::commitTitle()
	{
		const std::string name = text::trimmed(m_title.text());
		if (!name.empty() && name != m_app.currentNoteName() && m_app.hasCurrentNote())
		{
			m_app.rename(m_app.currentNotePath(), name);
		}
		m_title.setText(m_app.currentNoteName());
	}

	void EditorPane::focusTitle()
	{
		m_title.setText(m_app.currentNoteName());
		m_title.focus();
		m_title.selectAll();
	}

	void EditorPane::focusEditor()
	{
		m_text.focus();
	}

	void EditorPane::requestLink(float buttonX)
	{
		if (!m_app.editor()->plainText())
		{
			m_linkPopup.openAt({m_toolbar.geometry().x + buttonX - 8, kToolbarTop + 41});
		}
	}

	void EditorPane::layout()
	{
		const float column = std::max(280.0f, std::min(theme::kEditorMaxWidth, width() - 96));
		const float x = std::round((width() - column) / 2);
		m_pin.setGeometry({x + column - 24, kPathTop, 24, 24});
		m_title.setGeometry({x, kTitleTop, column, kTitleHeight});
		m_toolbar.setGeometry({x - 4, kToolbarTop, column + 4, kToolbarHeight});
		float top = kDividerTop + 1;
		if (m_banner.visible())
		{
			m_banner.setGeometry({x, top + 12, column, kBannerHeight});
			top += 12 + kBannerHeight;
		}
		m_text.setGeometry({0, top, width(), std::max(0.0f, height() - top)});
		m_newNote.setGeometry({std::round((width() - m_newNote.naturalWidth()) / 2), std::round(height() / 2 + 35), m_newNote.naturalWidth(), 32});
	}

	void EditorPane::paint(Canvas &canvas)
	{
		canvas.fill(bounds(), theme::kBackground);
		if (!m_app.hasCurrentNote())
		{
			const float middle = height() / 2;
			graphics::drawIcon(canvas, "note", {width() / 2, middle - 48}, 40, theme::kTextMuted, 1.2f);
			drawText(canvas, "No note selected", theme::textStyle(16, theme::kText, 500), {0, middle - 17, width(), 22}, Align::Center);
			drawText(canvas, "Pick a note in the sidebar or start a new one.", theme::textStyle(theme::kFontSize, theme::kTextSecondary), {0, middle + 5, width(), 20}, Align::Center);
			return;
		}
		const Rect title = m_title.geometry();
		float x = title.x;
		if (m_app.currentNoteExternal())
		{
			graphics::drawIcon(canvas, "external", {x + 6, kPathTop + 12}, 12, theme::kTextMuted);
			x += 18;
		}
		std::vector<std::string> parts = text::split(m_app.currentNoteFolder(), '/');
		std::erase(parts, "");
		drawText(canvas, text::join(parts, "  /  "), theme::textStyle(theme::kFontSizeSmall, theme::kTextMuted), {x, kPathTop, title.right() - x - 30, 24}, Align::Left, graphics::Elide::Middle);
		if (m_app.editor()->plainText())
		{
			const float middle = kToolbarTop + kToolbarHeight / 2;
			const graphics::TextStyle label = theme::textStyle(10, theme::kTextSecondary, 600, 0.8f);
			const Rect box{title.x, middle - 10, textWidth("TXT", label, scale()) + 12, 20};
			canvas.fillRounded(box, theme::kRadiusSmall, theme::kSurface);
			canvas.strokeRounded(box, theme::kRadiusSmall, 1, theme::kBorder);
			drawText(canvas, "TXT", label, box, Align::Center);
			drawText(canvas, "Plain text — saved exactly as typed, without formatting", theme::textStyle(theme::kFontSizeSmall, theme::kTextMuted), {box.right() + 8, middle - 10, title.width - box.width - 8, 20}, Align::Left, graphics::Elide::Right);
		}
		canvas.fill({title.x, kDividerTop, title.width, 1}, theme::kBorder);
	}
}
