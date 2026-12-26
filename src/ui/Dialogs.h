#pragma once
#include "core/AppController.h"
#include "ui/Controls.h"
#include "ui/Popup.h"
#include <functional>
#include <string>
#include <vector>

namespace sn::ui
{
	// centered box above a darkened window
	class Dialog: public Popup
	{
		public:
			using Popup::Popup;
			bool modal() const override { return true; }
			void place() override;
			void opened() override { place(); }
			void paint(Canvas &canvas) override;
			bool mousePressed(const MouseEvent &) override { return true; }

		protected:
			virtual graphics::Point naturalSize() const = 0;
	};

	class ConfirmDialog: public Dialog
	{
		public:
			explicit ConfirmDialog(Widget *parent);
			void ask(std::string title, std::string message, std::function<void()> confirmed);
			void opened() override;
			void layout() override;
			void paint(Canvas &canvas) override;

		protected:
			graphics::Point naturalSize() const override;

		private:
			std::string m_title;
			std::string m_message;
			std::function<void()> m_confirmed;
			Button &m_cancel;
			Button &m_confirm;
	};

	class SettingsDialog: public Dialog
	{
		public:
			SettingsDialog(Widget *parent, AppController &app);
			std::function<void()> folderChangeRequested;
			void opened() override;
			void layout() override;
			void paint(Canvas &canvas) override;

		protected:
			graphics::Point naturalSize() const override;

		private:
			void updateScaleButtons();
			AppController &m_app;
			IconButton &m_close;
			Button &m_openFolder;
			Button &m_changeFolder;
			std::vector<Button *> m_scales;
	};

	// small box under the toolbar for the address of a link
	class LinkPopup: public Popup
	{
		public:
			LinkPopup(Widget *parent, AppController &app);
			void openAt(Point position);
			void layout() override;
			void paint(Canvas &canvas) override;
			bool mousePressed(const MouseEvent &) override { return true; }

		private:
			void apply();
			AppController &m_app;
			LineEdit &m_url;
			Button &m_remove;
			Button &m_open;
			Button &m_apply;
	};
}
