#pragma once

namespace sn
{
	class AppController;
	class Settings;

	class Application
	{
		public:
			static int run(int argc, char *argv[]);
			static void registerQmlTypes(AppController *controller, Settings *settings);
	};
}
