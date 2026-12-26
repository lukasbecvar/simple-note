#include "base/Log.h"
#include <iostream>

namespace sn::log
{
	void info(std::string_view module, std::string_view message)
	{
		std::cout << '[' << module << "] " << message << std::endl;
	}

	void warn(std::string_view module, std::string_view message)
	{
		std::cerr << '[' << module << "] " << message << std::endl;
	}
}
