#pragma once
#include <string_view>

namespace sn::log
{
	void info(std::string_view module, std::string_view message);
	void warn(std::string_view module, std::string_view message);
}
