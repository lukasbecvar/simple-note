#include "ui/Dialogs.h"
#include "base/Text.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <array>
#include <cmath>

namespace sn::ui
{
	namespace
	{
		constexpr float kPadding = 22;
		constexpr float kDialogRadius = 10;
		constexpr std::array kScales{0.9, 1.0, 1.1, 1.25, 1.5, 1.75};
		constexpr float kShortcutRow = 23;
		constexpr float kShortcutsTop = 270;

		struct ShortcutHelp
		{
			const char *keys;
			const char *action;
		};

		constexpr std::array<ShortcutHelp, 20> kShortcuts{{
			{"Ctrl+N", "New note"},
			{"Ctrl+B / I / U", "Text styles"},
			{"Ctrl+Shift+N", "New folder"},
			{"Ctrl+Shift+X", "Strikethrough"},
			{"Ctrl+F", "Search notes"},
			{"Ctrl+E", "Inline code"},
			{"F2", "Rename note"},
			{"Ctrl+1 … 6, Ctrl+0", "Heading / text"},
			{"Ctrl+\\", "Toggle sidebar"},
			{"Ctrl+Shift+7 / 8 / 9", "Lists"},
			{"Ctrl+S", "Save now"},
			{"Ctrl+K", "Link"},
			{"Tab / Shift+Tab", "Indent list"},
			{"Ctrl+Shift+Q / C", "Quote / code block"},
			{"Ctrl+Alt+N", "New text file"},
			{"Ctrl+,", "Settings"},
			{"Ctrl+Click", "Open link"},
			{"Ctrl+O", "Open file"},
			{"Ctrl+Shift+P", "Pin / unpin note"},
			{"Double click", "New note (empty area)"},
		}};

		graphics::TextStyle headline()
		{
			return theme::textStyle(16, theme::kText, 600);
		}

		void drawSection(Canvas &canvas, const char *text, float y)
		{
			drawText(canvas, text, theme::textStyle(11, theme::kTextSecondary, 600, 1.1f), {kPadding, y, 400, 15});
		}
	}

	void Dialog::place()
	{
		const Point size = naturalSize();
		const float boxWidth = std::min(size.x, window()->width() - 24);
		const Point local = parent()->fromWindow({std::round((window()->width() - boxWidth) / 2), std::round(std::max(8.0f, (window()->height() - size.y) / 2))});
		setGeometry({local.x, local.y, boxWidth, size.y});
	}

	void Dialog::paint(Canvas &canvas)
	{
		drawShadow(canvas, bounds(), kDialogRadius);
		canvas.fillRounded(bounds(), kDialogRadius, theme::kSidebar);
		canvas.strokeRounded(bounds(), kDialogRadius, 1, theme::kBorder);
	}

	ConfirmDialog::ConfirmDialog(Widget *parent):
		Dialog(parent),
		m_cancel(add<Button>("Cancel", [this] { close(); })),
		m_confirm(add<Button>("Delete",
			[this]
			{
				close();
				m_confirmed();
			},
			Button::Kind::Danger
		))
	{
	}

	void ConfirmDialog::ask(std::string title, std::string message, std::function<void()> confirmed)
	{
		m_title = std::move(title);
		m_message = std::move(message);
		m_confirmed = std::move(confirmed);
		open();
	}

	void ConfirmDialog::opened()
	{
		Dialog::opened();
		m_confirm.focus();
	}

	graphics::Point ConfirmDialog::naturalSize() const
	{
		const float textWidth = 400 - 2 * kPadding;
		return {400, 18 + paragraphHeight(m_title, headline(), textWidth, scale()) + 10 + paragraphHeight(m_message, theme::textStyle(theme::kFontSize, theme::kText), textWidth, scale(), 1.3f) + 22 + 32 + kPadding};
	}

	void ConfirmDialog::layout()
	{
		const float y = height() - kPadding - 32;
		const float confirm = m_confirm.naturalWidth();
		const float cancel = m_cancel.naturalWidth();
		m_confirm.setGeometry({width() - kPadding - confirm, y, confirm, 32});
		m_cancel.setGeometry({width() - kPadding - confirm - 8 - cancel, y, cancel, 32});
	}

	void ConfirmDialog::paint(Canvas &canvas)
	{
		Dialog::paint(canvas);
		const float textWidth = width() - 2 * kPadding;
		const float title = paragraphHeight(m_title, headline(), textWidth, scale());
		drawParagraph(canvas, m_title, headline(), {kPadding, 18, textWidth, title});
		drawParagraph(canvas, m_message, theme::textStyle(theme::kFontSize, theme::kTextSecondary), {kPadding, 28 + title, textWidth, 0}, 1.3f);
	}

	SettingsDialog::SettingsDialog(Widget *parent, AppController &app):
		Dialog(parent),
		m_app(app),
		m_close(add<IconButton>("close", "", [this] { close(); })),
		m_openFolder(add<Button>("Open", [this] { m_app.showInFileManager(""); })),
		m_changeFolder(add<Button>("Change…",
			[this]
			{
				close();
				folderChangeRequested();
			}
		))
	{
		for (const double value : kScales)
		{
			m_scales.push_back(&add<Button>(std::to_string(std::lround(value * 100)) + " %", [this, value] { m_app.settings()->setUiScale(value); }));
		}
	}

	graphics::Point SettingsDialog::naturalSize() const
	{
		return {640, kShortcutsTop + 24 + static_cast<float>(kShortcuts.size() / 2) * kShortcutRow + 54};
	}

	void SettingsDialog::opened()
	{
		Dialog::opened();
		focus();
	}

	void SettingsDialog::updateScaleButtons()
	{
		for (std::size_t i = 0; i < kScales.size(); ++i)
		{
			m_scales[i]->setKind(std::abs(m_app.settings()->uiScale() - kScales[i]) < 0.001 ? Button::Kind::Primary : Button::Kind::Secondary);
		}
	}

	void SettingsDialog::layout()
	{
		m_close.setGeometry({width() - kPadding - 28, 18, 28, 28});
		const float change = m_changeFolder.naturalWidth();
		const float open = m_openFolder.naturalWidth();
		m_changeFolder.setGeometry({width() - kPadding - 10 - change, 97, change, 28});
		m_openFolder.setGeometry({width() - kPadding - 18 - change - open, 97, open, 28});
		float x = kPadding;
		for (Button *button : m_scales)
		{
			button->setGeometry({x, 206, 64, 28});
			x += 70;
		}
	}

	void SettingsDialog::paint(Canvas &canvas)
	{
		updateScaleButtons();
		Dialog::paint(canvas);
		const float inner = width() - 2 * kPadding;
		const graphics::TextStyle small = theme::textStyle(theme::kFontSizeSmall, theme::kTextMuted);
		drawText(canvas, "Settings", headline(), {kPadding, 18, inner, 28});
		drawSection(canvas, "NOTES FOLDER", 64);
		canvas.fillRounded({kPadding, 87, inner, 48}, theme::kRadius, theme::kSurface);
		graphics::drawIcon(canvas, "folder", {kPadding + 20, 111}, 15, theme::kTextSecondary);
		drawText(canvas, m_app.notesDirectoryDisplay(), theme::textStyle(theme::kFontSize, theme::kText), {kPadding + 35, 87, m_openFolder.geometry().x - kPadding - 43, 48}, Align::Left, graphics::Elide::Middle);
		drawText(canvas, "Notes are stored as plain .md files. Other files in the folder are never modified or deleted.", small, {kPadding, 143, inner, 18}, Align::Left, graphics::Elide::Right);
		drawSection(canvas, "INTERFACE SIZE", 183);
		drawSection(canvas, "KEYBOARD SHORTCUTS", kShortcutsTop - 14);
		const float column = (inner - 18) / 2;
		for (std::size_t i = 0; i < kShortcuts.size(); ++i)
		{
			const float x = kPadding + static_cast<float>(i % 2) * (column + 18);
			const float y = kShortcutsTop + 8 + static_cast<float>(i / 2) * kShortcutRow;
			drawText(canvas, kShortcuts[i].keys, theme::textStyle(theme::kFontSizeSmall, theme::kText), {x, y, 134, 18});
			drawText(canvas, kShortcuts[i].action, theme::textStyle(theme::kFontSizeSmall, theme::kTextSecondary), {x + 138, y, column - 138, 18}, Align::Left, graphics::Elide::Right);
		}
		canvas.fill({kPadding, height() - 54, inner, 1}, theme::kBorder);
		drawText(canvas, "Simple Note " + m_app.version(), small, {kPadding, height() - 41, inner, 18});
	}

	LinkPopup::LinkPopup(Widget *parent, AppController &app):
		Popup(parent),
		m_app(app),
		m_url(add<LineEdit>()),
		m_remove(add<Button>("Remove",
			[this]
			{
				m_app.editor()->removeLink();
				close();
			}
		)),
		m_open(add<Button>("Open",
			[this]
			{
				const std::string link = m_app.editor()->link();
				close();
				m_app.openLink(link);
			}
		)),
		m_apply(add<Button>("Add link", [this] { apply(); }, Button::Kind::Primary))
	{
		m_url.setIcon("link");
		m_url.setPlaceholder("Paste a link or a note name (e.g. Ideas.md)");
		m_url.accepted = [this] { apply(); };
		m_url.changed = [this] { m_apply.setEnabled(!text::trimmed(m_url.text()).empty()); };
	}

	void LinkPopup::openAt(Point position)
	{
		const std::string &link = m_app.editor()->link();
		constexpr float kWidth = 340;
		const float x = std::clamp(position.x, 8.0f, std::max(8.0f, parent()->width() - kWidth - 8));
		m_url.setText(link);
		m_url.changed();
		m_remove.setVisible(!link.empty());
		m_open.setVisible(!link.empty());
		m_apply.setText(link.empty() ? "Add link" : "Update");
		setGeometry({x, position.y, kWidth, 90});
		open();
		m_url.focus();
		m_url.selectAll();
	}

	void LinkPopup::apply()
	{
		const std::string url = text::trimmed(m_url.text());
		if (!url.empty())
		{
			m_app.editor()->setLink(url);
			close();
		}
	}

	void LinkPopup::layout()
	{
		m_url.setGeometry({10, 10, width() - 20, 30});
		const float remove = m_remove.naturalWidth();
		m_remove.setGeometry({10, 48, remove, 32});
		m_open.setGeometry({16 + remove, 48, m_open.naturalWidth(), 32});
		const float apply = m_apply.naturalWidth();
		m_apply.setGeometry({width() - 10 - apply, 48, apply, 32});
	}

	void LinkPopup::paint(Canvas &canvas)
	{
		drawShadow(canvas, bounds(), theme::kRadius);
		canvas.fillRounded(bounds(), theme::kRadius, theme::kSurface);
		canvas.strokeRounded(bounds(), theme::kRadius, 1, theme::kBorder);
	}
}
