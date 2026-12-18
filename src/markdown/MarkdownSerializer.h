#pragma once
#include "markdown/MarkdownDocument.h"
#include <string>
#include <vector>

namespace sn::markdown
{
	struct SerializeOptions
	{
		bool crlf = false;
	};

	[[nodiscard]] std::string serialize(const Document &document, const SerializeOptions &options = {});
	[[nodiscard]] std::string serializeInlines(const std::vector<Span> &spans);
}
