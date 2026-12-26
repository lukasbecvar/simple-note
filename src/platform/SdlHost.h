#pragma once
#include "core/AppController.h"
#include "ui/MainWindow.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct SDL_Cursor;
struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Window;
union SDL_Event;

namespace sn
{
	// application window on the desktop
	class SdlHost: public ui::Host
	{
		public:
			explicit SdlHost(AppController &app);
			~SdlHost() override;
			SdlHost(const SdlHost &) = delete;
			SdlHost &operator=(const SdlHost &) = delete;
			// runs until the window is closed
			int run();

			void setClipboard(const std::string &text, const std::string &html) override;
			std::string clipboardText() override;
			std::string clipboardHtml() override;
			void setPrimarySelection(const std::string &text) override;
			std::string primarySelection() override;
			void minimize() override;
			void toggleMaximized() override;
			bool maximized() const override;
			void close() override { m_running = false; }
			void chooseFolder(const std::string &current, std::function<void(const std::string &)> chosen) override;
			void chooseFiles(std::function<void(const std::vector<std::string> &)> chosen) override;

		private:
			bool createWindow();
			void restoreGeometry();
			void saveGeometry();
			float contentScale() const;
			ui::Point toLogical(float x, float y) const;
			void resized();
			void paint();
			void handle(const SDL_Event &event);
			void handleKey(const SDL_Event &event);
			void updateTextInput();
			void updateCursor();
			int hitTest(int x, int y);
			AppController &m_app;
			std::unique_ptr<ui::MainWindow> m_view;
			SDL_Window *m_window = nullptr;
			SDL_Renderer *m_renderer = nullptr;
			SDL_Texture *m_texture = nullptr;
			int m_textureWidth = 0;
			int m_textureHeight = 0;
			std::vector<SDL_Cursor *> m_cursors;
			ui::CursorShape m_cursor = ui::CursorShape::Arrow;
			std::string m_title;
			std::string m_copiedText;
			std::string m_copiedHtml;
			std::vector<std::string> m_dropped;
			std::uint64_t m_lastTitlePress = 0;
			std::uint16_t m_modifiers = 0; // at the last key event, newer ones may be waiting
			bool m_textInput = false;
			bool m_running = true;
			std::vector<Connection> m_connections;
	};
}
