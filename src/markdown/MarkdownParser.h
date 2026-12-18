#pragma once
#include "markdown/MarkdownDocument.h"
#include <string_view>

namespace sn::markdown
{
	[[nodiscard]] Document parse(std::string_view markdown);
}
