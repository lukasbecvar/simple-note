#include "core/Application.h"
#include "base/Log.h"
#include "core/AppController.h"
#include "platform/Paths.h"
#include "platform/SdlHost.h"
#include "settings/Settings.h"
#include "ui/HeadlessHost.h"
#include "ui/MainWindow.h"
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#include "notes/NoteFile.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace sn
{
	namespace
	{
		constexpr const char *kHelp = R"(Usage: simple-note [options] [file...]
Minimalist Markdown notes

Options:
  -h, --help           Show this help.
  -v, --version        Show the version.
  --config <file>      Settings file to use.
  --notes-dir <dir>    Notes folder to use.
  --open <note>        Note to open.
  --screenshot <file>  Save a screenshot of the window and quit.

Arguments:
  file                 Markdown or text files to open, they are edited in place.
)";

		struct Options
		{
			std::string config;
			std::string notesFolder;
			std::string note;
			std::string screenshot;
			std::vector<std::string> files;
			bool help = false;
			bool version = false;
			std::string error;
		};

		std::vector<std::string> arguments([[maybe_unused]] int argc, [[maybe_unused]] char *argv[])
		{
			std::vector<std::string> result;
#ifdef _WIN32
			// the narrow arguments cannot hold every file name
			int count = 0;
			LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &count);
			for (int i = 1; i < count; ++i)
			{
				result.push_back(notes::pathToUtf8(std::filesystem::path(wide[i])));
			}
			LocalFree(wide);
#else
			for (int i = 1; i < argc; ++i)
			{
				result.emplace_back(argv[i]);
			}
#endif
			return result;
		}

		Options parse(const std::vector<std::string> &arguments)
		{
			Options options;
			bool onlyFiles = false;
			for (std::size_t i = 0; i < arguments.size(); ++i)
			{
				const std::string &argument = arguments[i];
				if (onlyFiles || !argument.starts_with('-') || argument == "-")
				{
					options.files.push_back(argument);
					continue;
				}
				if (argument == "--")
				{
					onlyFiles = true;
					continue;
				}
				const std::size_t equals = argument.find('=');
				const std::string name = argument.substr(0, equals);
				options.help = options.help || name == "-h" || name == "--help";
				options.version = options.version || name == "-v" || name == "--version";
				if (options.help || options.version)
				{
					continue;
				}
				std::string *value = name == "--config" ? &options.config : name == "--notes-dir" ? &options.notesFolder : name == "--open" ? &options.note : name == "--screenshot" ? &options.screenshot : nullptr;
				if (!value)
				{
					options.error = "unknown option " + name;
					return options;
				}
				if (equals != std::string::npos)
				{
					*value = argument.substr(equals + 1);
				}
				else if (i + 1 < arguments.size())
				{
					*value = arguments[++i];
				}
				else
				{
					options.error = name + " needs a value";
					return options;
				}
			}
			return options;
		}

		int saveScreenshot(AppController &controller, const std::string &file)
		{
			ui::HeadlessHost host;
			ui::MainWindow window(host, controller);
			const auto scale = static_cast<float>(controller.settings()->uiScale());
			window.resize(static_cast<int>(1120 * scale), static_cast<int>(740 * scale), scale);
			EventLoop::instance().processFor(100);
			if (!window.render().savePng(file))
			{
				log::warn("app", "cannot save the screenshot to " + file);
				return 1;
			}
			log::info("app", "screenshot saved to " + file);
			return 0;
		}
	}

	int Application::run(int argc, char *argv[])
	{
		const Options options = parse(arguments(argc, argv));
		if (!options.error.empty())
		{
			std::cerr << "simple-note: " << options.error << "\n" << kHelp;
			return 2;
		}
		if (options.help || options.version)
		{
			std::cout << (options.help ? kHelp : "Simple Note " SIMPLENOTE_VERSION "\n");
			return 0;
		}

		const auto settings = options.config.empty() ? std::make_unique<Settings>() : std::make_unique<Settings>(options.config);
		AppController controller(settings.get());
		if (!options.notesFolder.empty())
		{
			controller.chooseNotesDirectory(options.notesFolder);
		}
		if (!options.note.empty())
		{
			controller.openNote(paths::join(controller.notesDirectory(), options.note));
		}
		for (const std::string &file : options.files)
		{
			controller.importNote(paths::clean(file));
		}
		if (!options.screenshot.empty())
		{
			return saveScreenshot(controller, options.screenshot);
		}
		SdlHost host(controller);
		return host.run();
	}
}
