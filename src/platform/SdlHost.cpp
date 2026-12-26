#include "platform/SdlHost.h"
#include "base/EventLoop.h"
#include "base/Log.h"
#include "base/Text.h"
#include "graphics/Icons.h"
#include "platform/Paths.h"
#include "ui/Theme.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstring>

namespace sn
{
	namespace
	{
		constexpr float kDefaultWidth = 1120;
		constexpr float kDefaultHeight = 740;
		constexpr float kMinWidth = 560;
		constexpr float kMinHeight = 400;
		constexpr std::uint64_t kDoubleClick = 400; // milliseconds
		constexpr const char *kHtmlType = "text/html";

		using FilesChosen = std::function<void(const std::vector<std::string> &)>;

		// dialogs answer on any thread
		void SDLCALL dialogFinished(void *data, const char *const *files, int)
		{
			std::vector<std::string> chosen;
			const std::string error = files ? "" : SDL_GetError();
			for (; files && *files; ++files)
			{
				chosen.emplace_back(*files);
			}
			EventLoop::instance().post(
				[callback = std::shared_ptr<FilesChosen>(static_cast<FilesChosen *>(data)), chosen, error]
				{
					if (!error.empty())
					{
						log::warn("dialog", "cannot open the file dialog: " + error);
					}
					(*callback)(chosen);
				}
			);
		}

		struct ClipboardContent
		{
			std::string text;
			std::string html;
		};

		const void *SDLCALL clipboardData(void *data, const char *type, std::size_t *size)
		{
			const auto *content = static_cast<const ClipboardContent *>(data);
			const std::string &value = type && std::strcmp(type, kHtmlType) == 0 ? content->html : content->text;
			*size = type ? value.size() : 0;
			return type ? value.data() : nullptr;
		}

		void SDLCALL clipboardCleanup(void *data)
		{
			delete static_cast<ClipboardContent *>(data);
		}

		std::string takeString(char *raw)
		{
			std::string result = raw ? raw : "";
			SDL_free(raw);
			return result;
		}

		ui::Key keyOf(SDL_Keycode key)
		{
			switch (key)
			{
				case SDLK_RETURN:
				case SDLK_KP_ENTER:
					return ui::Key::Return;
				case SDLK_ESCAPE:
					return ui::Key::Escape;
				case SDLK_BACKSPACE:
					return ui::Key::Backspace;
				case SDLK_DELETE:
					return ui::Key::Delete;
				case SDLK_TAB:
				case SDLK_LEFT_TAB:
					return ui::Key::Tab;
				case SDLK_LEFT:
					return ui::Key::Left;
				case SDLK_RIGHT:
					return ui::Key::Right;
				case SDLK_UP:
					return ui::Key::Up;
				case SDLK_DOWN:
					return ui::Key::Down;
				case SDLK_HOME:
					return ui::Key::Home;
				case SDLK_END:
					return ui::Key::End;
				case SDLK_PAGEUP:
					return ui::Key::PageUp;
				case SDLK_PAGEDOWN:
					return ui::Key::PageDown;
				case SDLK_F2:
					return ui::Key::F2;
				default:
					return key >= 0x20 && key < 0x110000 ? ui::Key::Character : ui::Key::None;
			}
		}

		void setIcon(SDL_Window *window)
		{
			constexpr int kSize = 64;
			graphics::Canvas canvas;
			canvas.resize(kSize, kSize, 1);
			canvas.fillRounded({0, 0, kSize, kSize}, 14, ui::theme::kAccent);
			graphics::drawIcon(canvas, "note", {kSize / 2.0f, kSize / 2.0f}, 40, ui::theme::kOnAccent, 3.4f);
			std::vector<std::uint32_t> pixels = canvas.pixels();
			for (std::uint32_t &pixel : pixels)
			{
				// nothing but the corners is black
				pixel = pixel == 0xFF000000u ? 0 : pixel;
			}
			if (SDL_Surface *surface = SDL_CreateSurfaceFrom(kSize, kSize, SDL_PIXELFORMAT_ARGB8888, pixels.data(), kSize * 4))
			{
				SDL_SetWindowIcon(window, surface);
				SDL_DestroySurface(surface);
			}
		}
	}

	SdlHost::SdlHost(AppController &app): m_app(app)
	{
		m_app.setUrlOpener([](const std::string &url) { return SDL_OpenURL(url.c_str()); });
		m_connections.push_back(m_app.settings()->uiScaleChanged.connect([this] { resized(); }));
	}

	SdlHost::~SdlHost()
	{
		EventLoop::instance().setWakeHandler({});
		m_view.reset();
		for (SDL_Cursor *cursor : m_cursors)
		{
			SDL_DestroyCursor(cursor);
		}
		SDL_DestroyTexture(m_texture);
		SDL_DestroyRenderer(m_renderer);
		SDL_DestroyWindow(m_window);
		SDL_Quit();
	}

	bool SdlHost::createWindow()
	{
		SDL_SetAppMetadata("Simple Note", SIMPLENOTE_VERSION, "simple-note");
		SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
		SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
		SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			log::warn("window", std::string("cannot start: ") + SDL_GetError());
			return false;
		}
		const std::uint32_t wake = SDL_RegisterEvents(1);
		EventLoop::instance().setWakeHandler(
			[wake]
			{
				SDL_Event event{};
				event.type = wake;
				SDL_PushEvent(&event);
			}
		);
		m_window = SDL_CreateWindow("Simple Note", static_cast<int>(kDefaultWidth), static_cast<int>(kDefaultHeight), SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
		m_renderer = m_window ? SDL_CreateRenderer(m_window, nullptr) : nullptr;
		if (!m_renderer)
		{
			log::warn("window", std::string("cannot open the window: ") + SDL_GetError());
			return false;
		}
		setIcon(m_window);
		for (const SDL_SystemCursor cursor : {SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_TEXT, SDL_SYSTEM_CURSOR_POINTER, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_MOVE})
		{
			m_cursors.push_back(SDL_CreateSystemCursor(cursor));
		}
		return true;
	}

	float SdlHost::contentScale() const
	{
		const float display = SDL_GetWindowDisplayScale(m_window);
		return (display > 0 ? display : 1) * static_cast<float>(m_app.settings()->uiScale());
	}

	ui::Point SdlHost::toLogical(float x, float y) const
	{
		const float factor = SDL_GetWindowPixelDensity(m_window) / m_view->scale();
		return {x * factor, y * factor};
	}

	void SdlHost::restoreGeometry()
	{
		const Settings &settings = *m_app.settings();
		const float factor = contentScale() / SDL_GetWindowPixelDensity(m_window);
		const float width = std::max(kMinWidth, static_cast<float>(settings.intValue("windowWidth", static_cast<int>(kDefaultWidth))));
		const float height = std::max(kMinHeight, static_cast<float>(settings.intValue("windowHeight", static_cast<int>(kDefaultHeight))));
		SDL_Rect area{0, 0, 1 << 14, 1 << 14};
		SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(m_window), &area);
		SDL_SetWindowMinimumSize(m_window, std::min(area.w, static_cast<int>(kMinWidth * factor)), std::min(area.h, static_cast<int>(kMinHeight * factor)));
		SDL_SetWindowSize(m_window, std::min(area.w, static_cast<int>(width * factor)), std::min(area.h, static_cast<int>(height * factor)));
		const int x = settings.intValue("windowX", -1);
		const int y = settings.intValue("windowY", -1);
		const SDL_Point corner{x + 50, y + 20};
		SDL_Rect display{};
		// wayland does not let windows choose their place
		if (x >= 0 && y >= 0 && SDL_GetDisplayBounds(SDL_GetDisplayForPoint(&corner), &display) && SDL_PointInRect(&corner, &display))
		{
			SDL_SetWindowPosition(m_window, x, y);
		}
		if (settings.boolValue("windowMaximized", false))
		{
			SDL_MaximizeWindow(m_window);
		}
	}

	void SdlHost::saveGeometry()
	{
		Settings &settings = *m_app.settings();
		settings.setValue("windowMaximized", maximized());
		if (!maximized())
		{
			int x = 0;
			int y = 0;
			SDL_GetWindowPosition(m_window, &x, &y);
			settings.setValue("windowWidth", static_cast<int>(std::lround(m_view->width())));
			settings.setValue("windowHeight", static_cast<int>(std::lround(m_view->height())));
			settings.setValue("windowX", x);
			settings.setValue("windowY", y);
		}
		m_view->saveState();
	}

	void SdlHost::resized()
	{
		if (m_view && m_window)
		{
			int width = 0;
			int height = 0;
			SDL_GetWindowSizeInPixels(m_window, &width, &height);
			m_view->resize(width, height, contentScale());
		}
	}

	void SdlHost::paint()
	{
		const graphics::Canvas &canvas = m_view->render();
		if (!m_texture || m_textureWidth != canvas.width() || m_textureHeight != canvas.height())
		{
			SDL_DestroyTexture(m_texture);
			m_texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, canvas.width(), canvas.height());
			m_textureWidth = canvas.width();
			m_textureHeight = canvas.height();
			SDL_SetTextureScaleMode(m_texture, SDL_SCALEMODE_NEAREST);
		}
		SDL_UpdateTexture(m_texture, nullptr, canvas.pixels().data(), canvas.width() * 4);
		SDL_RenderClear(m_renderer);
		SDL_RenderTexture(m_renderer, m_texture, nullptr, nullptr);
		SDL_RenderPresent(m_renderer);
		if (const std::string title = m_view->title(); title != m_title)
		{
			m_title = title;
			SDL_SetWindowTitle(m_window, title.c_str());
		}
	}

	int SdlHost::hitTest(int x, int y)
	{
		const ui::Point point = toLogical(static_cast<float>(x), static_cast<float>(y));
		if (!maximized())
		{
			constexpr float kEdge = 5;
			constexpr float kCorner = 12;
			const float right = m_view->width() - point.x;
			const float bottom = m_view->height() - point.y;
			const bool edge = point.x < kEdge || point.y < kEdge || right < kEdge || bottom < kEdge;
			if (edge)
			{
				const bool nearLeft = point.x < kCorner;
				const bool nearRight = right < kCorner;
				if (point.y < kCorner)
				{
					return nearLeft ? SDL_HITTEST_RESIZE_TOPLEFT : nearRight ? SDL_HITTEST_RESIZE_TOPRIGHT : SDL_HITTEST_RESIZE_TOP;
				}
				if (bottom < kCorner)
				{
					return nearLeft ? SDL_HITTEST_RESIZE_BOTTOMLEFT : nearRight ? SDL_HITTEST_RESIZE_BOTTOMRIGHT : SDL_HITTEST_RESIZE_BOTTOM;
				}
				return nearLeft ? SDL_HITTEST_RESIZE_LEFT : SDL_HITTEST_RESIZE_RIGHT;
			}
		}
		return m_view->isDragArea(point) ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
	}

	int SdlHost::run()
	{
		if (!createWindow())
		{
			return 1;
		}
		m_view = std::make_unique<ui::MainWindow>(*this, m_app);
		restoreGeometry();
		resized();
		SDL_SetWindowHitTest(m_window, [](SDL_Window *, const SDL_Point *area, void *data) { return static_cast<SDL_HitTestResult>(static_cast<SdlHost *>(data)->hitTest(area->x, area->y)); }, this);
		paint();
		SDL_ShowWindow(m_window);

		std::uint64_t lastPaint = 0;
		while (m_running)
		{
			constexpr std::uint64_t kFrame = 8; // milliseconds
			std::optional<int> wait = EventLoop::instance().nextDelay();
			if (m_view->needsPaint())
			{
				const std::uint64_t since = SDL_GetTicks() - lastPaint;
				const int frame = since >= kFrame ? 0 : static_cast<int>(kFrame - since);
				wait = wait ? std::min(*wait, frame) : frame;
			}
			SDL_Event event{};
			if (SDL_WaitEventTimeout(&event, wait.value_or(-1)))
			{
				do
				{
					handle(event);
				}
				while (m_running && SDL_PollEvent(&event));
			}
			EventLoop::instance().process();
			if (m_running && m_view->needsPaint() && SDL_GetTicks() - lastPaint >= kFrame)
			{
				lastPaint = SDL_GetTicks();
				paint();
			}
			updateTextInput();
			updateCursor();
		}
		saveGeometry();
		m_app.shutdown();
		return 0;
	}

	void SdlHost::updateTextInput()
	{
		ui::Widget *focus = m_view->focusWidget();
		const bool wanted = focus && focus->acceptsText();
		if (wanted != m_textInput)
		{
			m_textInput = wanted;
			wanted ? SDL_StartTextInput(m_window) : SDL_StopTextInput(m_window);
		}
		if (wanted)
		{
			const ui::Rect caret = focus->caretRect();
			const ui::Point position = focus->toWindow(caret.position());
			const float factor = m_view->scale() / SDL_GetWindowPixelDensity(m_window);
			const SDL_Rect area{static_cast<int>(position.x * factor), static_cast<int>(position.y * factor), 2, static_cast<int>(caret.height * factor)};
			SDL_SetTextInputArea(m_window, &area, 0);
		}
	}

	void SdlHost::updateCursor()
	{
		const ui::CursorShape shape = m_view->currentCursor();
		if (shape != m_cursor)
		{
			m_cursor = shape;
			SDL_SetCursor(m_cursors[static_cast<std::size_t>(shape)]);
		}
	}

	void SdlHost::handleKey(const SDL_Event &event)
	{
		const SDL_Keymod modifiers = event.key.mod;
		ui::KeyEvent key;
		key.key = keyOf(event.key.key);
		key.character = key.key == ui::Key::Character ? text::toLower(static_cast<char32_t>(event.key.key)) : 0;
		// altgr is reported as control and alt by some systems
		const bool altGr = modifiers & SDL_KMOD_MODE;
		key.control = (modifiers & SDL_KMOD_CTRL) && !altGr;
		key.shift = modifiers & SDL_KMOD_SHIFT;
		key.alt = (modifiers & SDL_KMOD_ALT) && !altGr;
		const SDL_Scancode code = event.key.scancode;
		if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_0)
		{
			key.digit = code == SDL_SCANCODE_0 ? 0 : code - SDL_SCANCODE_1 + 1;
		}
		else if (code >= SDL_SCANCODE_KP_1 && code <= SDL_SCANCODE_KP_0)
		{
			key.digit = code == SDL_SCANCODE_KP_0 ? 0 : code - SDL_SCANCODE_KP_1 + 1;
		}
		if (key.control && code == SDL_SCANCODE_BACKSLASH && key.character >= 0x80)
		{
			key.character = U'\\'; // layouts without the symbol on its own key
		}
		m_view->keyPress(key);
	}

	void SdlHost::handle(const SDL_Event &event)
	{
		switch (event.type)
		{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				m_running = false;
				break;
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
			case SDL_EVENT_WINDOW_MAXIMIZED:
			case SDL_EVENT_WINDOW_RESTORED:
				resized();
				break;
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_RENDER_TARGETS_RESET:
				m_view->requestPaint();
				break;
			case SDL_EVENT_RENDER_DEVICE_RESET:
				m_texture = nullptr;
				m_view->requestPaint();
				break;
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
				m_view->mouseExit();
				break;
			case SDL_EVENT_WINDOW_HIT_TEST:
			{
				if (event.window.data1 != SDL_HITTEST_DRAGGABLE)
				{
					break;
				}
				const std::uint64_t now = SDL_GetTicks();
				if (now - m_lastTitlePress < kDoubleClick)
				{
					toggleMaximized();
					m_lastTitlePress = 0;
				}
				else
				{
					m_lastTitlePress = now;
				}
			}
			break;
			case SDL_EVENT_KEY_DOWN:
				m_modifiers = event.key.mod;
				handleKey(event);
				break;
			case SDL_EVENT_KEY_UP:
				m_modifiers = event.key.mod;
				break;
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				m_modifiers = 0;
				break;
			case SDL_EVENT_TEXT_INPUT:
				// shortcuts must not type anything
				if (!(m_modifiers & SDL_KMOD_CTRL) || (m_modifiers & (SDL_KMOD_ALT | SDL_KMOD_MODE)))
				{
					m_view->textInput(event.text.text);
				}
				break;
			case SDL_EVENT_TEXT_EDITING:
				m_view->textComposition(event.edit.text ? event.edit.text : "");
				break;
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			{
				if (event.button.button > SDL_BUTTON_RIGHT)
				{
					break;
				}
				const auto button = event.button.button == SDL_BUTTON_LEFT ? ui::MouseButton::Left : event.button.button == SDL_BUTTON_MIDDLE ? ui::MouseButton::Middle : ui::MouseButton::Right;
				const ui::Point position = toLogical(event.button.x, event.button.y);
				if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
				{
					SDL_CaptureMouse(false);
					m_view->mouseRelease(position, button);
					break;
				}
				SDL_CaptureMouse(true);
				m_view->mousePress(position, button, event.button.clicks, m_modifiers & SDL_KMOD_CTRL, m_modifiers & SDL_KMOD_SHIFT);
			}
			break;
			case SDL_EVENT_MOUSE_MOTION:
				m_view->mouseMove(toLogical(event.motion.x, event.motion.y));
				break;
			case SDL_EVENT_MOUSE_WHEEL:
			{
				const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
				m_view->mouseWheel(toLogical(event.wheel.mouse_x, event.wheel.mouse_y), event.wheel.y * direction);
			}
			break;
			case SDL_EVENT_DROP_BEGIN:
				m_dropped.clear();
				m_view->setDropActive(true);
				break;
			case SDL_EVENT_DROP_FILE:
				m_dropped.emplace_back(event.drop.data);
				break;
			case SDL_EVENT_DROP_COMPLETE:
				m_view->setDropActive(false);
				m_view->dropFiles(std::exchange(m_dropped, {}));
				break;
			default:
				break;
		}
	}

	void SdlHost::setClipboard(const std::string &text, const std::string &html)
	{
		m_copiedText = text;
		m_copiedHtml = html;
		std::vector<const char *> types{"text/plain;charset=utf-8", "text/plain", "UTF8_STRING", "TEXT", "STRING"};
		if (!html.empty())
		{
			types.push_back(kHtmlType);
		}
		auto content = std::make_unique<ClipboardContent>(ClipboardContent{text, html});
		const bool set = SDL_SetClipboardData(clipboardData, clipboardCleanup, content.get(), types.data(), types.size());
		if (set)
		{
			content.release(); // freed by the cleanup
		}
		if (!set || !SDL_HasClipboardText())
		{
			SDL_SetClipboardText(text.c_str());
		}
	}

	std::string SdlHost::clipboardText()
	{
		return takeString(SDL_GetClipboardText());
	}

	std::string SdlHost::clipboardHtml()
	{
		if (SDL_HasClipboardData(kHtmlType))
		{
			std::size_t size = 0;
			void *data = SDL_GetClipboardData(kHtmlType, &size);
			std::string html(static_cast<const char *>(data), data ? size : 0);
			SDL_free(data);
			// some programs offer utf-16
			if (html.size() >= 2 && (html.find('\0') != std::string::npos))
			{
				std::string converted;
				for (std::size_t i = html.starts_with("\xFF\xFE") ? 2 : 0; i + 1 < html.size(); i += 2)
				{
					text::append(converted, static_cast<char32_t>(static_cast<unsigned char>(html[i]) | (static_cast<unsigned char>(html[i + 1]) << 8)));
				}
				return converted;
			}
			return html;
		}
		// systems without html on the clipboard keep the formatting inside the application
		return !m_copiedText.empty() && text::replaceAll(clipboardText(), "\r\n", "\n") == m_copiedText ? m_copiedHtml : std::string();
	}

	void SdlHost::setPrimarySelection(const std::string &text)
	{
		SDL_SetPrimarySelectionText(text.c_str());
	}

	std::string SdlHost::primarySelection()
	{
		return takeString(SDL_GetPrimarySelectionText());
	}

	void SdlHost::minimize()
	{
		SDL_MinimizeWindow(m_window);
	}

	void SdlHost::toggleMaximized()
	{
		maximized() ? SDL_RestoreWindow(m_window) : SDL_MaximizeWindow(m_window);
	}

	bool SdlHost::maximized() const
	{
		return SDL_GetWindowFlags(m_window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN);
	}

	void SdlHost::chooseFolder(const std::string &current, std::function<void(const std::string &)> chosen)
	{
		auto *callback = new FilesChosen(
			[chosen = std::move(chosen)](const std::vector<std::string> &files)
			{
				if (!files.empty())
				{
					chosen(files.front());
				}
			}
		);
		SDL_ShowOpenFolderDialog(dialogFinished, callback, m_window, current.empty() ? nullptr : current.c_str(), false);
	}

	void SdlHost::chooseFiles(std::function<void(const std::vector<std::string> &)> chosen)
	{
		static const SDL_DialogFileFilter kFilters[] = {{"Notes", "md;MD;txt;TXT"}, {"All files", "*"}};
		SDL_ShowOpenFileDialog(dialogFinished, new FilesChosen(std::move(chosen)), m_window, kFilters, 2, nullptr, true);
	}
}
