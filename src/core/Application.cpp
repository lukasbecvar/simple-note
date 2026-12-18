#include "core/Application.h"
#include "core/AppController.h"
#include "settings/Settings.h"
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <memory>

namespace sn
{
	void Application::registerQmlTypes(AppController *controller, Settings *settings)
	{
		qmlRegisterSingletonInstance("SimpleNote.Core", 1, 0, "App", controller);
		qmlRegisterSingletonInstance("SimpleNote.Core", 1, 0, "Editor", controller->editor());
		qmlRegisterSingletonInstance("SimpleNote.Core", 1, 0, "AppSettings", settings);
		qmlRegisterUncreatableType<NoteTreeModel>("SimpleNote.Core", 1, 0, "NoteTreeModel", QStringLiteral("Use App.notes"));
	}

	namespace
	{
		QString configFileArgument(int argc, char *argv[])
		{
			const QByteArray option("--config");
			for (int i = 1; i < argc; ++i)
			{
				const QByteArray arg(argv[i]);
				if (arg == option && i + 1 < argc)
				{
					return QString::fromLocal8Bit(argv[i + 1]);
				}
				if (arg.startsWith(option + '='))
				{
					return QString::fromLocal8Bit(arg.mid(option.size() + 1));
				}
			}
			return {};
		}

		void applyUiScale(int argc, char *argv[])
		{
			const QString config = configFileArgument(argc, argv);
			const double scale = config.isEmpty() ? Settings().uiScale() : Settings(config, nullptr).uiScale();
			if (qFuzzyCompare(scale, 1.0))
			{
				return;
			}
			bool ok = false;
			const double inherited = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble(&ok);
			const double factor = ok && inherited > 0.0 ? inherited * scale : scale;
			qputenv("QT_SCALE_FACTOR", QByteArray::number(factor));
		}

		void restart()
		{
			const QString appImage = qEnvironmentVariable("APPIMAGE");
			const QString program = appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage;
			if (!QProcess::startDetached(program, QCoreApplication::arguments().mid(1)))
			{
				qWarning("Could not restart %s", qPrintable(program));
			}
		}
	}

	int Application::run(int argc, char *argv[])
	{
		QGuiApplication::setOrganizationName(QStringLiteral("SimpleNote"));
		QGuiApplication::setApplicationName(QStringLiteral("SimpleNote"));
		applyUiScale(argc, argv);
		QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
		QGuiApplication app(argc, argv);
		QGuiApplication::setApplicationDisplayName(QStringLiteral("Simple Note"));
		QGuiApplication::setApplicationVersion(QStringLiteral(SIMPLENOTE_VERSION));
		QGuiApplication::setDesktopFileName(QStringLiteral("simple-note"));
		QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/simple-note.png")));
		QQuickStyle::setStyle(QStringLiteral("Basic"));
		QCommandLineParser parser;
		parser.setApplicationDescription(QStringLiteral("Minimalist Markdown notes"));
		parser.addHelpOption();
		parser.addVersionOption();
		const QCommandLineOption configOption(QStringLiteral("config"), QStringLiteral("Settings file to use."), QStringLiteral("file"));
		const QCommandLineOption notesOption(QStringLiteral("notes-dir"), QStringLiteral("Notes folder to use."), QStringLiteral("dir"));
		const QCommandLineOption openOption(QStringLiteral("open"), QStringLiteral("Note to open."), QStringLiteral("note"));
		const QCommandLineOption screenshotOption(QStringLiteral("screenshot"), QStringLiteral("Save a screenshot of the window and quit."), QStringLiteral("file"));
		parser.addOptions({configOption, notesOption, openOption, screenshotOption});
		parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Markdown or text files to open, they are edited in place."), QStringLiteral("[file...]"));
		parser.process(app);

		std::unique_ptr<Settings> const settings = parser.isSet(configOption) ? std::make_unique<Settings>(parser.value(configOption), nullptr) : std::make_unique<Settings>();
		AppController controller(settings.get());
		if (parser.isSet(notesOption))
		{
			controller.chooseNotesDirectory(parser.value(notesOption));
		}
		if (parser.isSet(openOption))
		{
			controller.openNote(QDir(controller.notesDirectory()).absoluteFilePath(parser.value(openOption)));
		}
		for (const QString &file : parser.positionalArguments())
		{
			controller.importNote(QFileInfo(file).absoluteFilePath());
		}

		QObject::connect(&app, &QGuiApplication::aboutToQuit, &controller, &AppController::shutdown);
		registerQmlTypes(&controller, settings.get());
		QQmlApplicationEngine engine;
		QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
		engine.loadFromModule("SimpleNote", "Main");
		if (engine.rootObjects().isEmpty())
		{
			return 1;
		}

		if (parser.isSet(screenshotOption))
		{
			const QString file = parser.value(screenshotOption);
			auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
			QTimer::singleShot(1500, &app,
				[window, file]
				{
					if (window && window->grabWindow().save(file))
					{
						qInfo("Screenshot saved to %s", qPrintable(file));
					}
					else
					{
						qWarning("Could not save the screenshot");
					}
					QCoreApplication::quit();
				}
			);
		}
		const int result = app.exec();
		if (result == 0 && controller.restartRequested())
		{
			restart();
		}
		return result;
	}
}
