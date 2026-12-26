#pragma once
#include <string>

namespace sn
{
	// moves a file or folder to the trash of the desktop
	[[nodiscard]] bool moveToTrash(const std::string &path);
}
