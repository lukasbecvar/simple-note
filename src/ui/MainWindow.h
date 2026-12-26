#pragma once
#include "core/AppController.h"
#include "ui/Dialogs.h"
#include "ui/EditorPane.h"
#include "ui/Sidebar.h"
#include "ui/Window.h"
#include <string>
#include <vector>

namespace sn::ui
{
	class TitleBar;
	class StatusBar;
	class WelcomeScreen;
	class Splitter;

	// short message at the bottom of the window
	class Toast: public Widget
	{
		public:
			explicit Toast(Widget *parent);
			void show(const std::string &message);
			const std::string &message() const { return m_message; }
			void layout() override {}
			void place();
			void paint(Canvas &canvas) override;
			bool mousePressed(const MouseEvent &) override;

		private:
			std::string m_message;
			Animated m_shown;
			Timer m_hideTimer;
	};

	class MainWindow: public Window
	{
		public:
			MainWindow(Host &host, AppController &app);
			EditorPane &editorPane() { return m_editorPane; }
			Sidebar &sidebar() { return m_sidebar; }
			SettingsDialog &settingsDialog() { return m_settingsDialog; }
			ConfirmDialog &confirmDialog() { return m_confirmDialog; }
			Toast &toast() { return m_toast; }
			std::string title() const;
			// free part of the title bar, moves the window
			bool isDragArea(Point position);
			void setDropActive(bool active);
			void dropFiles(const std::vector<std::string> &files);
			void saveState();
			void layout() override;
			void paint(Canvas &canvas) override;
			void paintOver(Canvas &canvas) override;

		protected:
			bool shortcut(const KeyEvent &event) override;

		private:
			friend class TitleBar;
			friend class Splitter;
			void updateState();
			void chooseFolder();
			void chooseFiles();
			void toggleSidebar();
			void confirmDelete(const std::string &path, const std::string &name, bool isFolder);
			AppController &m_app;
			float m_sidebarWidth = 260;
			bool m_sidebarVisible = true;
			bool m_dropActive = false;
			Animated m_sidebarSlide;
			TitleBar &m_titleBar;
			WelcomeScreen &m_welcome;
			EditorPane &m_editorPane;
			Sidebar &m_sidebar;
			Splitter &m_splitter;
			StatusBar &m_statusBar;
			Toast &m_toast;
			SettingsDialog &m_settingsDialog;
			ConfirmDialog &m_confirmDialog;
			std::vector<Connection> m_connections;
	};
}
