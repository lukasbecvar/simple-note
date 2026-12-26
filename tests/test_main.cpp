// catch2 entry point, keeps the tests away from the user's files
#include "TemporaryFolder.h"
#include <catch2/catch_session.hpp>
#include <cstdlib>

int main(int argc, char *argv[])
{
	const sn::TemporaryFolder home;
#ifndef _WIN32
	// settings and the trash go to a temporary home
	setenv("HOME", home.path().c_str(), 1);
	unsetenv("XDG_DATA_HOME");
	unsetenv("XDG_CONFIG_HOME");
#endif
	return Catch::Session().run(argc, argv);
}
