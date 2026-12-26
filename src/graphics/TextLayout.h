#pragma once
#include "graphics/Canvas.h"
#include "graphics/Font.h"
#include <string>
#include <string_view>
#include <vector>

namespace sn::graphics
{
	struct TextStyle
	{
		FontStyle font;
		Color color;
		Color background{0, 0, 0, 0};
		bool underline = false;
		bool strike = false;
		float letterSpacing = 0;
		bool operator==(const TextStyle &) const = default;
	};

	struct TextSpan
	{
		int length = 0;
		TextStyle style;
	};

	enum class Elide
	{
		None,
		Right,
		Middle
	};

	/**
	  shaped text broken into lines
	  all sizes are logical, offsets count characters
	 */
	class TextLayout
	{
		public:
			struct Options
			{
				float width = -1; // unlimited when negative
				float lineHeight = 1; // multiple of the natural height
				float scale = 1;
				bool center = false;
			};

			struct Line
			{
				int start = 0;
				int end = 0; // without the line break
				float x = 0;
				float y = 0;
				float width = 0;
				float height = 0;
				float baseline = 0; // from the top of the line
				std::size_t firstGlyph = 0;
				std::size_t lastGlyph = 0;
			};

			TextLayout() = default;
			TextLayout(std::u32string text, const std::vector<TextSpan> &spans, const Options &options);
			TextLayout(std::string_view text, const TextStyle &style, const Options &options);
			float width() const { return m_width; }
			float height() const { return m_height; }
			const std::vector<Line> &lines() const { return m_lines; }
			int lineAt(int offset) const;
			// caret position, the height is the height of the text
			Rect caret(int offset) const;
			int offsetAt(Point point) const;
			int offsetInLine(int line, float x) const;
			// areas covered by a range of text
			std::vector<Rect> areas(int from, int to) const;
			void draw(Canvas &canvas, Point position) const;

		private:
			struct PlacedGlyph
			{
				FontFace *face = nullptr;
				unsigned index = 0;
				float x = 0;
				float y = 0;
				int offset = 0;
			};

			void shape(const std::vector<TextSpan> &spans);
			void breakLines(const Options &options);
			std::u32string m_text;
			std::vector<TextStyle> m_styles;
			std::vector<std::size_t> m_styleOf; // for every character
			std::vector<PlacedGlyph> m_glyphs;
			std::vector<float> m_advances; // for every character
			std::vector<float> m_ascents;
			std::vector<float> m_descents;
			std::vector<float> m_carets; // for every character and the end
			std::vector<Line> m_lines;
			float m_scale = 1;
			float m_width = 0;
			float m_height = 0;
	};

	// text shortened with an ellipsis to fit the width
	std::string elided(std::string_view text, const TextStyle &style, float width, Elide mode, float scale);
}
