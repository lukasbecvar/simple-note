#pragma once
#include "ui/Window.h"
#include <string>
#include <vector>

namespace sn::ui
{
	// window without a screen, for screenshots and tests
	class HeadlessHost: public Host
	{
		public:
			void setClipboard(const std::string &newText, const std::string &newHtml) override
			{
				text = newText;
				html = newHtml;
			}

			std::string clipboardText() override { return text; }
			std::string clipboardHtml() override { return html; }
			void setPrimarySelection(const std::string &selection) override { primary = selection; }
			std::string primarySelection() override { return primary; }
			void minimize() override {}
			void toggleMaximized() override { isMaximized = !isMaximized; }
			bool maximized() const override { return isMaximized; }
			void close() override { closed = true; }
			void chooseFolder(const std::string &, std::function<void(const std::string &)> chosen) override { chosen(folder); }
			void chooseFiles(std::function<void(const std::vector<std::string> &)> chosen) override { chosen(files); }
			std::string text;
			std::string html;
			std::string primary;
			std::string folder;
			std::vector<std::string> files;
			bool isMaximized = false;
			bool closed = false;
	};
}
