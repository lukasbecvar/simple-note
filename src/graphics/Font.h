#pragma once
#include "graphics/Canvas.h"
#include <memory>
#include <string>

struct hb_font_t;

namespace sn::graphics
{
	enum class FontFamily
	{
		Interface,
		Monospace
	};

	struct FontStyle
	{
		FontFamily family = FontFamily::Interface;
		float size = 14; // logical pixels
		int weight = 400;
		bool italic = false;
		bool operator==(const FontStyle &) const = default;
		auto operator<=>(const FontStyle &) const = default;
	};

	struct Glyph
	{
		Mask mask;
		int left = 0;
		int top = 0; // above the baseline
	};

	// one font file at one pixel size
	class FontFace
	{
		public:
			virtual ~FontFace() = default;
			virtual hb_font_t *shaper() = 0;
			virtual bool hasCharacter(char32_t ch) = 0;
			// horizontal position inside a pixel in quarters
			virtual const Glyph &glyph(unsigned index, int quarter) = 0;
			// pixels
			float ascent = 0;
			float descent = 0;
			// factor from shaper units to pixels
			float unitScale = 1.0f / 64;
	};

	// the font of a style, sizes are multiplied by the scale
	FontFace &fontFor(const FontStyle &style, float scale);
	// a font that has the character, the font of the style when there is none
	FontFace &fallbackFor(const FontStyle &style, float scale, char32_t ch);
}
