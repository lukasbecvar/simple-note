#pragma once
#include "graphics/Canvas.h"
#include <string_view>

namespace sn::graphics
{
	void drawIcon(Canvas &canvas, std::string_view name, Point center, float size, Color color, float strokeWidth = 1.6f);
}
