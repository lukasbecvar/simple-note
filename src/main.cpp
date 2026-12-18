#include "core/Application.h"
#include <QtQml/qqmlextensionplugin.h>

// qml module linked statically
Q_IMPORT_QML_PLUGIN(SimpleNotePlugin)

int main(int argc, char *argv[])
{
	return sn::Application::run(argc, argv);
}
