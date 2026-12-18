// catch2 entry point with a qt application for the tests
#include <QGuiApplication>
#include <catch2/catch_session.hpp>

#ifdef ENABLE_UI_TESTS
#include <QtQml/qqmlextensionplugin.h>
Q_IMPORT_QML_PLUGIN(SimpleNotePlugin)
#include <QQuickStyle>
#endif

int main(int argc, char *argv[])
{
	if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
	{
		qputenv("QT_QPA_PLATFORM", "offscreen");
	}
	QGuiApplication const app(argc, argv);
#ifdef ENABLE_UI_TESTS
	QQuickStyle::setStyle(QStringLiteral("Basic"));
#endif
	QCoreApplication::setOrganizationName(QStringLiteral("SimpleNoteTests"));
	return Catch::Session().run(argc, argv);
}
