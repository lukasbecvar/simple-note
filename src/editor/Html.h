#pragma once
#include "markdown/MarkdownDocument.h"
#include <string>
#include <string_view>

// formatted text on the clipboard
namespace sn::editor
{
	std::string toHtml(const markdown::Document &document);
	// text and simple formatting of a page, no blocks when there is nothing to use
	markdown::Document fromHtml(std::string_view html);
}
