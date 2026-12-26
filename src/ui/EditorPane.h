#pragma once
#include "core/AppController.h"
#include "ui/Controls.h"
#include "ui/Dialogs.h"
#include "ui/TextView.h"
#include <functional>
#include <vector>

namespace sn::ui
{
	class FormatToolbar: public Widget
	{
		public:
			FormatToolbar(Widget *parent, editor::EditorController &editor);
			std::function<void()> acted;
			std::function<void(float x)> linkRequested;
			void updateState();
			void layout() override;
			void paint(Canvas &canvas) override;
			bool clipsChildren() const override { return true; }
			bool wheel(float notches) override;

		private:
			struct Item
			{
				IconButton *button = nullptr; // nothing for a divider
				std::function<bool()> active;
			};

			IconButton &addButton(const std::string &icon, const std::string &tooltip, std::function<void()> action, std::function<bool()> active);
			void addLetter(const std::string &letter, const graphics::TextStyle &style, const std::string &tooltip, std::function<void()> action, std::function<bool()> active);
			editor::EditorController &m_editor;
			std::vector<Item> m_items;
			std::vector<float> m_dividers;
			IconButton *m_link = nullptr;
			float m_scroll = 0;
			float m_contentWidth = 0;
	};

	// the open note was changed or deleted by another program
	class ExternalChangeBanner: public Widget
	{
		public:
			ExternalChangeBanner(Widget *parent, AppController &app);
			void updateState();
			void layout() override;
			void paint(Canvas &canvas) override;

		private:
			AppController &m_app;
			Button &m_theirs;
			Button &m_mine;
	};

	class EditorPane: public Widget
	{
		public:
			EditorPane(Widget *parent, AppController &app);
			std::function<void()> noteRequested;
			void focusTitle();
			void focusEditor();
			LineEdit &title() { return m_title; }
			TextView &text() { return m_text; }
			LinkPopup &linkPopup() { return m_linkPopup; }
			void layout() override;
			void paint(Canvas &canvas) override;

		private:
			void updateNote();
			void commitTitle();
			void requestLink(float buttonX = 0);
			AppController &m_app;
			LineEdit &m_title;
			IconButton &m_pin;
			FormatToolbar &m_toolbar;
			ExternalChangeBanner &m_banner;
			TextView &m_text;
			Button &m_newNote;
			LinkPopup &m_linkPopup;
			std::vector<Connection> m_connections;
	};
}
