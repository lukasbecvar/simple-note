#include "ui/MainWindow.h"
#include "base/Text.h"
#include "graphics/Icons.h"
#include "ui/Theme.h"
#include <cmath>

namespace sn::ui
{
	namespace
	{
		constexpr float kMinSidebar = 180;
		constexpr float kMaxSidebar = 520;
		constexpr float kDefaultSidebar = 260;
	}

	class TitleBar: public Widget
	{
		public:
			TitleBar(Widget *parent, MainWindow &owner, AppController &app):
				Widget(parent),
				m_owner(owner),
				m_app(app),
				m_sidebar(add<IconButton>("sidebar", "", [this] { m_owner.toggleSidebar(); }, 15.0f)),
				m_settings(add<IconButton>("settings", "Settings  (Ctrl+,)", [this] { m_owner.settingsDialog().open(); }, 15.0f)),
				m_minimize(add<IconButton>("minimize", "", [this] { m_owner.host().minimize(); })),
				m_maximize(add<IconButton>("maximize", "", [this] { m_owner.host().toggleMaximized(); })),
				m_close(add<IconButton>("close", "", [this] { m_owner.host().close(); }))
			{
				m_minimize.setLook(IconButton::Look::Window);
				m_maximize.setLook(IconButton::Look::Window);
				m_close.setLook(IconButton::Look::Close);
			}

			void updateState(bool sidebarVisible)
			{
				m_sidebar.setVisible(m_app.hasNotesDirectory());
				m_settings.setVisible(m_app.hasNotesDirectory());
				m_sidebar.setActive(sidebarVisible);
				m_sidebar.setTooltip(sidebarVisible ? "Hide sidebar  (Ctrl+\\)" : "Show sidebar  (Ctrl+\\)");
			}

			void layout() override
			{
				const float text = textWidth("Simple Note", labelStyle(), scale());
				m_sidebar.setGeometry({46 + text, 6, 26, 26});
				m_settings.setGeometry({width() - 3 * 46 - 38, 6, 26, 26});
				m_minimize.setGeometry({width() - 3 * 46, 0, 46, height()});
				m_maximize.setGeometry({width() - 2 * 46, 0, 46, height()});
				m_close.setGeometry({width() - 46, 0, 46, height()});
			}

			void paint(Canvas &canvas) override
			{
				m_maximize.setIcon(m_owner.host().maximized() ? "restore" : "maximize");
				canvas.fill(bounds(), theme::kSidebar);
				const Rect box{12, 11, 16, 16};
				canvas.fillRounded(box, 4, theme::kAccent);
				graphics::drawIcon(canvas, "note", box.center(), 12, theme::kOnAccent, 1.4f);
				drawText(canvas, "Simple Note", labelStyle(), {34, 0, 120, height()});
			}

			void paintOver(Canvas &canvas) override
			{
				canvas.fill({0, height() - 1, width(), 1}, theme::kBorder);
			}

			bool mousePressed(const MouseEvent &) override { return true; }

		private:
			static graphics::TextStyle labelStyle() { return theme::textStyle(theme::kFontSizeSmall, theme::kTextSecondary, 500); }
			MainWindow &m_owner;
			AppController &m_app;
			IconButton &m_sidebar;
			IconButton &m_settings;
			IconButton &m_minimize;
			IconButton &m_maximize;
			IconButton &m_close;
	};

	class StatusBar: public Widget
	{
		public:
			StatusBar(Widget *parent, AppController &app): Widget(parent), m_app(app) {}

			void paint(Canvas &canvas) override
			{
				canvas.fill(bounds(), theme::kSidebar);
				canvas.fill({0, 0, width(), 1}, theme::kBorder);
				float right = width() - 14;
				const graphics::TextStyle small = theme::textStyle(theme::kFontSizeSmall, theme::kTextSecondary);
				if (m_app.hasCurrentNote())
				{
					using State = AppController::SaveState;
					const State state = m_app.saveState();
					const char *text = state == State::Saved ? "All changes saved" : state == State::Saving ? "Saving…" : state == State::Unsaved ? "Editing" : "Could not save";
					graphics::TextStyle style = small;
					style.color = state == State::SaveFailed ? theme::kDanger : theme::kTextSecondary;
					const float stateWidth = textWidth(text, style, scale());
					drawText(canvas, text, style, {right - stateWidth, 0, stateWidth, height()});
					right -= stateWidth + 12;
					canvas.fillRounded({right, height() / 2 - 3, 6, 6}, 3, state == State::SaveFailed ? theme::kDanger : state == State::Saved ? Color::rgb(0x6f8f5f) : theme::kAccent);
					const int words = m_app.editor()->wordCount();
					const std::string count = words == 1 ? "1 word" : std::to_string(words) + " words";
					style.color = theme::kTextMuted;
					const float countWidth = textWidth(count, style, scale());
					right -= 14 + countWidth;
					drawText(canvas, count, style, {right, 0, countWidth, height()});
				}
				const bool over = hovered() && overFolder(m_mouse);
				graphics::TextStyle style = small;
				style.color = over ? theme::kText : theme::kTextSecondary;
				graphics::drawIcon(canvas, "folder", {20.5f, height() / 2}, 13, over ? theme::kTextSecondary : theme::kTextMuted);
				const std::string folder = m_app.notesDirectoryDisplay();
				m_folderWidth = std::clamp(textWidth(folder, style, scale()), 0.0f, std::max(0.0f, right - 48));
				drawText(canvas, folder, style, {33, 0, m_folderWidth, height()}, Align::Left, graphics::Elide::Middle);
			}

			bool mousePressed(const MouseEvent &event) override
			{
				if (event.button == MouseButton::Left && overFolder(event.position))
				{
					m_app.showInFileManager("");
				}
				return true;
			}

			void mouseMoved(const MouseEvent &event) override
			{
				m_mouse = event.position;
				update();
			}

			CursorShape cursorShape(Point point) const override { return overFolder(point) ? CursorShape::Hand : CursorShape::Arrow; }
			std::string tooltip(Point point) const override { return overFolder(point) ? "Open the notes folder" : ""; }

		private:
			bool overFolder(Point point) const { return point.x >= 10 && point.x <= 37 + m_folderWidth; }
			AppController &m_app;
			Point m_mouse;
			float m_folderWidth = 0;
	};

	class WelcomeScreen: public Widget
	{
		public:
			WelcomeScreen(Widget *parent, AppController &app, std::function<void()> choose):
				Widget(parent),
				m_app(app),
				m_choose(add<Button>("Choose a folder…", std::move(choose), Button::Kind::Primary)),
				m_default(add<Button>("Use the default folder", [this] { m_app.chooseNotesDirectory(m_app.defaultNotesDirectory()); }))
			{
			}

			void layout() override
			{
				const float card = std::min(340.0f, width() - 64);
				const float x = std::round((width() - card) / 2);
				const float top = std::round(height() / 2) + 38;
				m_choose.setGeometry({x, top, card, 36});
				m_default.setGeometry({x, top + 46, card, 36});
			}

			void paint(Canvas &canvas) override
			{
				canvas.fill(bounds(), theme::kBackground);
				const float middle = std::round(height() / 2);
				const float textWidth = std::min(440.0f, width() - 64);
				const float x = (width() - textWidth) / 2;
				const Rect logo{std::round(width() / 2) - 28, middle - 168, 56, 56};
				canvas.fillRounded(logo, 14, theme::kAccent);
				graphics::drawIcon(canvas, "note", logo.center(), 32, theme::kOnAccent, 1.5f);
				drawText(canvas, "Welcome to Simple Note", theme::textStyle(24, theme::kText, 600), {0, middle - 90, width(), 34}, Align::Center);
				const char *text = "Choose a folder for your notes. Every note is a plain Markdown file in that folder — no account, no cloud, no database. You can open the files with any other editor.";
				drawParagraph(canvas, text, theme::textStyle(14, theme::kTextSecondary), {x, middle - 46, textWidth, 0}, 1.35f, true);
				const graphics::TextStyle small = theme::textStyle(theme::kFontSizeSmall, theme::kTextMuted);
				drawText(canvas, m_app.defaultNotesDirectory(), small, {x, m_default.geometry().bottom() + 6, textWidth, 18}, Align::Center, graphics::Elide::Middle);
				drawText(canvas, "You can change the folder later in Settings.", small, {x, m_default.geometry().bottom() + 40, textWidth, 18}, Align::Center);
			}

		private:
			AppController &m_app;
			Button &m_choose;
			Button &m_default;
	};

	// border between the sidebar and the editor, changes the sidebar width
	class Splitter: public Widget
	{
		public:
			Splitter(Widget *parent, MainWindow &owner): Widget(parent), m_owner(owner) {}

			void paint(Canvas &canvas) override
			{
				canvas.fill({3, 0, 1, height()}, hovered() || m_dragging ? theme::kAccent : theme::kBorder);
			}

			bool mousePressed(const MouseEvent &event) override
			{
				if (event.clicks == 2)
				{
					resizeTo(kDefaultSidebar);
					m_owner.m_app.settings()->setSidebarWidth(static_cast<int>(kDefaultSidebar));
					return true;
				}
				m_dragging = true;
				m_grab = toWindow(event.position).x - m_owner.m_sidebarWidth;
				return true;
			}

			void mouseMoved(const MouseEvent &event) override
			{
				if (m_dragging)
				{
					resizeTo(toWindow(event.position).x - m_grab);
				}
			}

			void mouseReleased(const MouseEvent &) override
			{
				m_dragging = false;
				m_owner.m_app.settings()->setSidebarWidth(static_cast<int>(m_owner.m_sidebarWidth));
			}

			CursorShape cursorShape(Point) const override { return CursorShape::ResizeHorizontal; }

		private:
			void resizeTo(float sidebar)
			{
				m_owner.m_sidebarWidth = std::round(std::clamp(sidebar, kMinSidebar, kMaxSidebar));
				m_owner.layout();
				update();
			}

			MainWindow &m_owner;
			bool m_dragging = false;
			float m_grab = 0;
	};

	Toast::Toast(Widget *parent): Widget(parent), m_hideTimer(4500, [this] { m_shown.animate(*this, 0, theme::kNormal); })
	{
		setVisible(false);
	}

	void Toast::show(const std::string &message)
	{
		m_message = message;
		setVisible(true);
		m_shown.animate(*this, 1, theme::kNormal);
		m_hideTimer.start();
		place();
	}

	void Toast::place()
	{
		const graphics::TextStyle style = theme::textStyle(theme::kFontSize, theme::kText);
		const Window &root = *window();
		const float text = std::min(textWidth(m_message, style, scale()), std::max(100.0f, root.width() - 80)) + 1;
		const float boxHeight = paragraphHeight(m_message, style, text, scale()) + 18;
		setGeometry({std::round((root.width() - text - 32) / 2), root.height() - boxHeight - 44, text + 32, boxHeight});
	}

	void Toast::paint(Canvas &canvas)
	{
		const float shown = m_shown.value(*this);
		if (shown <= 0 && m_shown.target() <= 0)
		{
			setVisible(false);
			return;
		}
		canvas.save();
		canvas.multiplyOpacity(shown);
		canvas.translate(0, (1 - shown) * 40);
		canvas.fillRounded(bounds(), theme::kRadius, theme::kSurfaceRaised);
		canvas.strokeRounded(bounds(), theme::kRadius, 1, theme::kBorder);
		drawParagraph(canvas, m_message, theme::textStyle(theme::kFontSize, theme::kText), {16, 9, width() - 32, height() - 18});
		canvas.restore();
	}

	bool Toast::mousePressed(const MouseEvent &)
	{
		m_shown.animate(*this, 0, theme::kNormal);
		return true;
	}

	MainWindow::MainWindow(Host &host, AppController &app):
		Window(host),
		m_app(app),
		m_sidebarWidth(std::clamp(static_cast<float>(app.settings()->sidebarWidth()), kMinSidebar, kMaxSidebar)),
		m_sidebarVisible(app.settings()->boolValue("sidebarVisible", true)),
		m_sidebarSlide(m_sidebarVisible ? 1.0f : 0.0f),
		m_titleBar(add<TitleBar>(*this, app)),
		m_welcome(add<WelcomeScreen>(app, [this] { chooseFolder(); })),
		m_editorPane(add<EditorPane>(app)),
		m_sidebar(add<Sidebar>(app)),
		m_splitter(add<Splitter>(*this)),
		m_statusBar(add<StatusBar>(app)),
		m_toast(add<Toast>()),
		m_settingsDialog(add<SettingsDialog>(app)),
		m_confirmDialog(add<ConfirmDialog>())
	{
		m_editorPane.noteRequested = [this] { m_sidebar.createNote(); };
		m_sidebar.noteCreated = [this] { m_editorPane.focusTitle(); };
		m_sidebar.importRequested = [this] { chooseFiles(); };
		m_sidebar.deleteRequested = [this](const std::string &path, const std::string &name, bool isFolder) { confirmDelete(path, name, isFolder); };
		m_settingsDialog.folderChangeRequested = [this] { chooseFolder(); };
		m_connections.push_back(m_app.errorOccurred.connect([this](const std::string &message) { m_toast.show(message); }));
		m_connections.push_back(m_app.notesDirectoryChanged.connect([this] { updateState(); }));
		m_connections.push_back(m_app.saveStateChanged.connect([this] { requestPaint(); }));
		updateState();
	}

	std::string MainWindow::title() const
	{
		return m_app.hasCurrentNote() ? m_app.currentNoteName() + " — Simple Note" : "Simple Note";
	}

	void MainWindow::updateState()
	{
		const bool ready = m_app.hasNotesDirectory();
		m_welcome.setVisible(!ready);
		m_editorPane.setVisible(ready);
		m_sidebar.setVisible(ready);
		m_splitter.setVisible(ready && m_sidebarVisible);
		m_statusBar.setVisible(ready);
		m_titleBar.updateState(m_sidebarVisible);
		layout();
		requestPaint();
	}

	void MainWindow::layout()
	{
		if (width() <= 0)
		{
			return;
		}
		const float slide = m_sidebarSlide.value(*this);
		const float top = theme::kTitleBarHeight;
		const float bottom = height() - theme::kStatusBarHeight;
		const float sidebarX = std::round(m_sidebarWidth * (slide - 1));
		m_titleBar.setGeometry({0, 0, width(), top});
		m_welcome.setGeometry({0, top, width(), height() - top});
		m_sidebar.setGeometry({sidebarX, top, m_sidebarWidth, bottom - top});
		m_sidebar.setVisible(m_app.hasNotesDirectory() && slide > 0);
		m_splitter.setGeometry({sidebarX + m_sidebarWidth - 3, top, 7, bottom - top});
		const float pane = m_sidebarVisible ? m_sidebarWidth + 1 : 0;
		m_editorPane.setGeometry({pane, top, std::max(0.0f, width() - pane), bottom - top});
		m_statusBar.setGeometry({0, bottom, width(), theme::kStatusBarHeight});
		m_toast.place();
	}

	void MainWindow::paint(Canvas &canvas)
	{
		canvas.fill(bounds(), theme::kBackground);
		const float slide = m_sidebarSlide.value(*this);
		if (const float x = std::round(m_sidebarWidth * (slide - 1)); x != m_sidebar.geometry().x)
		{
			layout();
		}
	}

	void MainWindow::paintOver(Canvas &canvas)
	{
		if (m_dropActive && m_app.hasNotesDirectory())
		{
			const Rect area = Rect{0, theme::kTitleBarHeight, width(), height() - theme::kTitleBarHeight - theme::kStatusBarHeight}.grown(-8);
			canvas.fillRounded(area, theme::kRadius, Color::black(0.35f));
			canvas.strokeRounded(area, theme::kRadius, 2, theme::kAccent);
			drawText(canvas, "Drop Markdown or text files to open them", theme::textStyle(theme::kFontSize + 2, theme::kText), area, Align::Center);
		}
		if (!host().maximized())
		{
			canvas.strokeRounded(bounds(), 0, 1, Color::rgb(0x3a3a3a));
		}
	}

	bool MainWindow::isDragArea(Point position)
	{
		return !hasPopup() && position.y < theme::kTitleBarHeight && widgetAt(position) == &m_titleBar;
	}

	void MainWindow::setDropActive(bool active)
	{
		m_dropActive = active;
		requestPaint();
	}

	void MainWindow::dropFiles(const std::vector<std::string> &files)
	{
		for (const std::string &file : files)
		{
			if (m_app.hasNotesDirectory())
			{
				m_app.importNote(file);
			}
		}
	}

	void MainWindow::saveState()
	{
		m_app.settings()->setValue("sidebarVisible", m_sidebarVisible);
		m_app.settings()->setSidebarWidth(static_cast<int>(m_sidebarWidth));
	}

	void MainWindow::chooseFolder()
	{
		host().chooseFolder(m_app.notesDirectory(), [this](const std::string &folder) { m_app.chooseNotesDirectory(folder); });
	}

	void MainWindow::chooseFiles()
	{
		host().chooseFiles([this](const std::vector<std::string> &files) { dropFiles(files); });
	}

	void MainWindow::toggleSidebar()
	{
		m_sidebarVisible = !m_sidebarVisible;
		m_sidebarSlide.animate(*this, m_sidebarVisible ? 1.0f : 0.0f, theme::kNormal);
		updateState();
	}

	void MainWindow::confirmDelete(const std::string &path, const std::string &name, bool isFolder)
	{
		m_confirmDialog.ask(text::arg(isFolder ? "Delete folder “%1”?" : "Delete “%1”?", name), isFolder ? "The folder and the notes in it will be moved to the trash." : "The note will be moved to the trash.", [this, path] { m_app.remove(path); });
	}

	bool MainWindow::shortcut(const KeyEvent &event)
	{
		if (event.isControl(U'q'))
		{
			host().close();
			return true;
		}
		if (event.isControl(U's'))
		{
			m_app.saveNow();
			return true;
		}
		if (!m_app.hasNotesDirectory())
		{
			return false;
		}
		if (event.isControl(U'n'))
		{
			m_sidebar.createNote();
		}
		else if (event.control && event.alt && event.character == U'n')
		{
			m_sidebar.createNote({}, "txt");
		}
		else if (event.isControlShift(U'n'))
		{
			if (!m_sidebarVisible)
			{
				toggleSidebar();
			}
			m_sidebar.createFolder();
		}
		else if (event.isControl(U'f') || event.isControl(U'p'))
		{
			if (!m_sidebarVisible)
			{
				toggleSidebar();
			}
			m_sidebar.focusSearch();
		}
		else if (event.isControl(U','))
		{
			m_settingsDialog.open();
		}
		else if (event.isControl(U'\\'))
		{
			toggleSidebar();
		}
		else if (event.isControl(U'o'))
		{
			chooseFiles();
		}
		else if (!m_app.hasCurrentNote())
		{
			return false;
		}
		else if (event.isControlShift(U'p'))
		{
			m_app.togglePinned(m_app.currentNotePath());
		}
		else if (event.key == Key::F2)
		{
			m_editorPane.focusTitle();
		}
		else if (event.control && !event.alt && !event.shift && event.digit >= 0 && event.digit <= 6)
		{
			m_app.editor()->setHeading(event.digit);
		}
		else if (event.control && !event.alt && event.shift && event.digit >= 7)
		{
			using ListType = editor::EditorController::ListType;
			m_app.editor()->toggleList(event.digit == 7 ? ListType::NumberedList : event.digit == 8 ? ListType::BulletList : ListType::CheckList);
		}
		else
		{
			return false;
		}
		return true;
	}
}
