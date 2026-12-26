#include "graphics/TextLayout.h"
#include "base/Text.h"
#include <cmath>
#include <hb.h>

namespace sn::graphics
{
	namespace
	{
		constexpr float kTabWidth = 32;
		constexpr char32_t kEllipsis = 0x2026;

		bool isWide(char32_t ch)
		{
			return (ch >= 0x2E80 && ch <= 0x9FFF) || (ch >= 0xAC00 && ch <= 0xD7AF) || (ch >= 0xF900 && ch <= 0xFAFF) || (ch >= 0xFF00 && ch <= 0xFFEF) || (ch >= 0x20000 && ch <= 0x3FFFF);
		}

		bool isBreakingSpace(char32_t ch)
		{
			return ch != 0xA0 && ch != 0x202F && text::isSpace(ch);
		}

		// a new line can start at the offset
		bool canBreakBefore(std::u32string_view text, std::size_t offset)
		{
			const char32_t before = text[offset - 1];
			const char32_t next = text[offset];
			if (isBreakingSpace(next) || text::extendsCharacter(next) || before == 0x200D)
			{
				return false;
			}
			const bool dash = (before == U'-' || before == 0x2013 || before == 0x2014) && offset > 1 && text::isLetterOrNumber(text[offset - 2]) && text::isLetterOrNumber(next);
			return isBreakingSpace(before) || before == 0x200B || dash || isWide(before) || isWide(next);
		}
	}

	TextLayout::TextLayout(std::u32string text, const std::vector<TextSpan> &spans, const Options &options): m_text(std::move(text)), m_scale(options.scale)
	{
		shape(spans);
		breakLines(options);
	}

	TextLayout::TextLayout(std::string_view text, const TextStyle &style, const Options &options): m_text(text::toUtf32(text)), m_scale(options.scale)
	{
		// one more keeps the style of an empty text
		shape({{static_cast<int>(m_text.size()) + 1, style}});
		breakLines(options);
	}

	void TextLayout::shape(const std::vector<TextSpan> &spans)
	{
		const std::size_t count = m_text.size();
		m_advances.assign(count, 0);
		m_ascents.assign(count + 1, 0);
		m_descents.assign(count + 1, 0);
		for (const TextSpan &span : spans)
		{
			m_styles.push_back(span.style);
			m_styleOf.insert(m_styleOf.end(), static_cast<std::size_t>(std::max(0, span.length)), m_styles.size() - 1);
		}
		if (m_styles.empty())
		{
			m_styles.emplace_back();
		}
		m_styleOf.resize(count + 1, m_styles.size() - 1);

		std::vector<FontFace *> faces(count + 1);
		for (std::size_t i = 0; i <= count; ++i)
		{
			const FontStyle &font = m_styles[m_styleOf[i]].font;
			const bool continues = i > 0 && i < count && m_styleOf[i] == m_styleOf[i - 1];
			if (continues && (text::extendsCharacter(m_text[i]) || m_text[i - 1] == 0x200D))
			{
				faces[i] = faces[i - 1];
			}
			else
			{
				faces[i] = continues && m_styleOf[i] == m_styleOf[i - 1] && m_text[i] == m_text[i - 1] ? faces[i - 1] : &fontFor(font, m_scale);
				if (i < count && m_text[i] >= 0x20 && !faces[i]->hasCharacter(m_text[i]))
				{
					faces[i] = &fallbackFor(font, m_scale, m_text[i]);
				}
			}
			// other fonts do not change the height of a line
			const FontFace &main = fontFor(font, m_scale);
			m_ascents[i] = main.ascent / m_scale;
			m_descents[i] = main.descent / m_scale;
		}

		hb_buffer_t *buffer = hb_buffer_create();
		for (std::size_t from = 0; from < count;)
		{
			std::size_t to = from + 1;
			const auto isControl = [&](std::size_t i) { return m_text[i] < 0x20; };
			while (to < count && !isControl(from) && !isControl(to) && faces[to] == faces[from] && m_styleOf[to] == m_styleOf[from])
			{
				++to;
			}
			if (isControl(from))
			{
				from = to;
				continue;
			}
			hb_buffer_reset(buffer);
			hb_buffer_add_codepoints(buffer, reinterpret_cast<const hb_codepoint_t *>(m_text.data()), static_cast<int>(count), static_cast<unsigned>(from), static_cast<int>(to - from));
			hb_buffer_guess_segment_properties(buffer);
			hb_shape(faces[from]->shaper(), buffer, nullptr, 0);
			unsigned glyphCount = 0;
			const hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(buffer, &glyphCount);
			const hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer, &glyphCount);
			const float unit = faces[from]->unitScale / m_scale;
			const float spacing = m_styles[m_styleOf[from]].letterSpacing;
			const bool backward = HB_DIRECTION_IS_BACKWARD(hb_buffer_get_direction(buffer));
			std::vector<PlacedGlyph> run;
			for (unsigned i = 0; i < glyphCount; ++i)
			{
				const std::size_t cluster = infos[i].cluster;
				// x is relative to the start of its cluster until the lines are known
				const bool sameCluster = i > 0 && infos[i - 1].cluster == infos[i].cluster;
				const float inCluster = sameCluster ? m_advances[cluster] : 0;
				run.push_back({faces[from], infos[i].codepoint, inCluster + static_cast<float>(positions[i].x_offset) * unit, -static_cast<float>(positions[i].y_offset) * unit, static_cast<int>(cluster)});
				m_advances[cluster] += static_cast<float>(positions[i].x_advance) * unit;
				if (!sameCluster)
				{
					m_advances[cluster] += spacing;
				}
			}
			if (backward)
			{
				std::stable_sort(run.begin(), run.end(), [](const PlacedGlyph &a, const PlacedGlyph &b) { return a.offset < b.offset; });
			}
			m_glyphs.insert(m_glyphs.end(), run.begin(), run.end());
			from = to;
		}
		hb_buffer_destroy(buffer);
	}

	void TextLayout::breakLines(const Options &options)
	{
		const std::size_t count = m_text.size();
		const float limit = options.width < 0 ? 1e9f : options.width;
		m_carets.assign(count + 1, 0);
		std::size_t glyph = 0;
		std::size_t start = 0;
		float y = 0;
		while (true)
		{
			float x = 0;
			std::size_t end = start;
			std::size_t breakAt = 0;
			while (end < count && m_text[end] != U'\n')
			{
				if (m_text[end] == U'\t')
				{
					m_advances[end] = (std::floor(x / kTabWidth + 0.001f) + 1) * kTabWidth - x;
				}
				if (end > start && canBreakBefore(m_text, end))
				{
					breakAt = end;
				}
				// spaces may hang over the edge
				if (x + m_advances[end] > limit + 0.01f && end > start && !isBreakingSpace(m_text[end]))
				{
					end = breakAt > start ? breakAt : end;
					break;
				}
				x += m_advances[end];
				++end;
			}
			const bool newline = end < count && m_text[end] == U'\n';
			Line line;
			line.start = static_cast<int>(start);
			line.end = static_cast<int>(end);
			float ascent = m_ascents[start];
			float descent = m_descents[start];
			float caret = 0;
			for (std::size_t i = start; i < end; ++i)
			{
				ascent = std::max(ascent, m_ascents[i]);
				descent = std::max(descent, m_descents[i]);
				m_carets[i] = caret;
				caret += m_advances[i];
				// width without spaces at the end
				line.width = isBreakingSpace(m_text[i]) ? line.width : caret;
			}
			if (end == count || newline)
			{
				m_carets[end] = caret;
			}
			// parts of a ligature share its width
			for (std::size_t i = start; i < end;)
			{
				std::size_t next = i + 1;
				while (next < end && m_advances[next] == 0 && !text::extendsCharacter(m_text[next]) && !text::extendsCharacter(m_text[i]))
				{
					++next;
				}
				for (std::size_t part = i + 1; part < next; ++part)
				{
					m_carets[part] = m_carets[i] + m_advances[i] * static_cast<float>(part - i) / static_cast<float>(next - i);
				}
				i = next;
			}
			const float natural = ascent + descent;
			line.height = natural * options.lineHeight;
			line.baseline = ascent + (line.height - natural);
			line.y = y;
			line.x = options.center && options.width > 0 ? std::max(0.0f, (options.width - line.width) / 2) : 0;
			line.firstGlyph = glyph;
			while (glyph < m_glyphs.size() && m_glyphs[glyph].offset < static_cast<int>(end))
			{
				glyph++;
			}
			line.lastGlyph = glyph;
			y += line.height;
			m_width = std::max(m_width, line.width);
			m_lines.push_back(line);
			if (end >= count)
			{
				break;
			}
			start = newline ? end + 1 : end;
		}
		// x of a glyph becomes relative to its line
		for (PlacedGlyph &placed : m_glyphs)
		{
			placed.x += m_carets[static_cast<std::size_t>(placed.offset)];
		}
		m_height = y;
	}

	int TextLayout::lineAt(int offset) const
	{
		for (std::size_t i = m_lines.size(); i-- > 1;)
		{
			if (offset >= m_lines[i].start)
			{
				return static_cast<int>(i);
			}
		}
		return 0;
	}

	Rect TextLayout::caret(int offset) const
	{
		if (m_lines.empty())
		{
			return {};
		}
		const Line &line = m_lines[static_cast<std::size_t>(lineAt(offset))];
		const std::size_t at = std::min(static_cast<std::size_t>(std::max(0, offset)), m_text.size());
		return {line.x + m_carets[at], line.y, 0, line.height};
	}

	int TextLayout::offsetInLine(int index, float x) const
	{
		const Line &line = m_lines[static_cast<std::size_t>(index)];
		int best = line.start;
		float nearest = 1e9f;
		// the end of a wrapped line belongs to the next one
		const bool wrapped = static_cast<std::size_t>(line.end) < m_text.size() && m_text[static_cast<std::size_t>(line.end)] != U'\n';
		for (int offset = line.start; offset <= line.end - (wrapped ? 1 : 0); ++offset)
		{
			const auto at = static_cast<std::size_t>(offset);
			if (at < m_text.size() && offset > line.start && (text::extendsCharacter(m_text[at]) || m_text[at - 1] == 0x200D))
			{
				continue;
			}
			const float distance = std::abs(line.x + m_carets[at] - x);
			if (distance < nearest)
			{
				nearest = distance;
				best = offset;
			}
		}
		return best;
	}

	int TextLayout::offsetAt(Point point) const
	{
		if (m_lines.empty())
		{
			return 0;
		}
		std::size_t line = 0;
		while (line + 1 < m_lines.size() && point.y >= m_lines[line].y + m_lines[line].height)
		{
			++line;
		}
		return offsetInLine(static_cast<int>(line), point.x);
	}

	std::vector<Rect> TextLayout::areas(int from, int to) const
	{
		std::vector<Rect> result;
		for (const Line &line : m_lines)
		{
			const int begin = std::max(from, line.start);
			const int end = std::min(to, line.end);
			if (begin >= end)
			{
				continue;
			}
			const float left = m_carets[static_cast<std::size_t>(begin)];
			// the caret behind a wrapped line is on the next line
			float right = m_carets[static_cast<std::size_t>(end - 1)] + m_advances[static_cast<std::size_t>(end - 1)];
			if (end < line.end)
			{
				right = m_carets[static_cast<std::size_t>(end)];
			}
			result.push_back({line.x + left, line.y, right - left, line.height});
		}
		return result;
	}

	void TextLayout::draw(Canvas &canvas, Point position) const
	{
		const Rect visible = canvas.clipBounds();
		for (const Line &line : m_lines)
		{
			const float top = position.y + line.y;
			if (top > visible.bottom() || top + line.height < visible.y)
			{
				continue;
			}
			// backgrounds, underlines and strikes follow runs of one style
			for (int from = line.start; from < line.end;)
			{
				int to = from + 1;
				while (to < line.end && m_styleOf[static_cast<std::size_t>(to)] == m_styleOf[static_cast<std::size_t>(from)])
				{
					++to;
				}
				const TextStyle &style = m_styles[m_styleOf[static_cast<std::size_t>(from)]];
				const auto last = static_cast<std::size_t>(to - 1);
				const float left = position.x + line.x + m_carets[static_cast<std::size_t>(from)];
				const float width = m_carets[last] + m_advances[last] - m_carets[static_cast<std::size_t>(from)];
				const float baseline = top + line.baseline;
				const float thickness = std::max(1.0f, style.font.size / 15);
				if (style.background.alpha > 0)
				{
					const float ascent = m_ascents[static_cast<std::size_t>(from)];
					canvas.fillRounded({left, baseline - ascent, width, ascent + m_descents[static_cast<std::size_t>(from)]}, 3, style.background);
				}
				if (style.underline)
				{
					canvas.fill({left, baseline + style.font.size * 0.12f, width, thickness}, style.color);
				}
				if (style.strike)
				{
					canvas.fill({left, baseline - style.font.size * 0.28f, width, thickness}, style.color);
				}
				from = to;
			}
			const Point origin = canvas.toPixels({position.x + line.x, top + line.baseline});
			const float baseline = std::round(origin.y);
			for (std::size_t i = line.firstGlyph; i < line.lastGlyph; ++i)
			{
				const PlacedGlyph &placed = m_glyphs[i];
				const float x = origin.x + placed.x * canvas.scale();
				const auto quarters = static_cast<int>(std::floor(x * 4 + 0.5f));
				const int whole = static_cast<int>(std::floor(static_cast<float>(quarters) / 4));
				const Glyph &glyph = placed.face->glyph(placed.index, quarters - whole * 4);
				const int y = static_cast<int>(std::lround(baseline + placed.y * canvas.scale()));
				canvas.drawMask(glyph.mask, whole + glyph.left, y - glyph.top, m_styles[m_styleOf[static_cast<std::size_t>(placed.offset)]].color);
			}
		}
	}

	std::string elided(std::string_view text, const TextStyle &style, float width, Elide mode, float scale)
	{
		const auto textWidth = [&](std::string_view part) { return TextLayout(part, style, {.scale = scale}).width(); };
		if (mode == Elide::None || textWidth(text) <= width + 0.5f)
		{
			return std::string(text);
		}
		const std::u32string all = text::toUtf32(text);
		const auto shortened = [&](std::size_t kept)
		{
			const std::size_t head = mode == Elide::Middle ? (kept + 1) / 2 : kept;
			return text::toUtf8(all.substr(0, head) + kEllipsis + all.substr(all.size() - (kept - head)));
		};
		std::size_t fits = 0;
		std::size_t tooLong = all.size();
		while (fits + 1 < tooLong)
		{
			const std::size_t middle = (fits + tooLong) / 2;
			(textWidth(shortened(middle)) <= width ? fits : tooLong) = middle;
		}
		return shortened(fits);
	}
}
