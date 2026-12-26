#include "graphics/Canvas.h"
#include "notes/NoteFile.h"
#include <array>
#include <cmath>

namespace sn::graphics
{
	void Canvas::resize(int width, int height, float scale)
	{
		m_width = std::max(1, width);
		m_height = std::max(1, height);
		m_scale = scale;
		m_pixels.assign(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), 0xFF000000u);
		m_states.clear();
		m_state = {{}, 0, 0, m_width, m_height, 1};
	}

	void Canvas::save()
	{
		m_states.push_back(m_state);
	}

	void Canvas::restore()
	{
		m_state = m_states.back();
		m_states.pop_back();
	}

	void Canvas::translate(float dx, float dy)
	{
		m_state.offset = m_state.offset + Point{dx * m_scale, dy * m_scale};
	}

	Point Canvas::toPixels(Point point) const
	{
		return {point.x * m_scale + m_state.offset.x, point.y * m_scale + m_state.offset.y};
	}

	void Canvas::clip(const Rect &rect)
	{
		const Point from = toPixels(rect.position());
		const Point to = toPixels({rect.right(), rect.bottom()});
		m_state.left = std::max(m_state.left, static_cast<int>(std::lround(from.x)));
		m_state.top = std::max(m_state.top, static_cast<int>(std::lround(from.y)));
		m_state.right = std::min(m_state.right, static_cast<int>(std::lround(to.x)));
		m_state.bottom = std::min(m_state.bottom, static_cast<int>(std::lround(to.y)));
	}

	void Canvas::multiplyOpacity(float opacity)
	{
		m_state.opacity *= opacity;
	}

	Rect Canvas::clipBounds() const
	{
		const auto width = static_cast<float>(std::max(0, m_state.right - m_state.left));
		const auto height = static_cast<float>(std::max(0, m_state.bottom - m_state.top));
		return {(static_cast<float>(m_state.left) - m_state.offset.x) / m_scale, (static_cast<float>(m_state.top) - m_state.offset.y) / m_scale, width / m_scale, height / m_scale};
	}

	void Canvas::blend(std::uint32_t &pixel, Color color, unsigned alpha) const
	{
		if (alpha >= 255)
		{
			pixel = 0xFF000000u | (static_cast<std::uint32_t>(color.red) << 16) | (static_cast<std::uint32_t>(color.green) << 8) | color.blue;
			return;
		}
		const unsigned rest = 255 - alpha;
		const auto mix = [&](unsigned from, unsigned to)
		{
			const unsigned sum = from * alpha + to * rest + 128;
			return (sum + (sum >> 8)) >> 8;
		};
		pixel = 0xFF000000u | (mix(color.red, (pixel >> 16) & 0xFF) << 16) | (mix(color.green, (pixel >> 8) & 0xFF) << 8) | mix(color.blue, pixel & 0xFF);
	}

	void Canvas::fill(const Rect &rect, Color color)
	{
		// edges on whole pixels keep lines sharp
		const Point from = toPixels(rect.position());
		const Point to = toPixels({rect.right(), rect.bottom()});
		const int left = static_cast<int>(std::lround(from.x));
		const int top = static_cast<int>(std::lround(from.y));
		const int right = rect.width > 0 ? std::max(left + 1, static_cast<int>(std::lround(to.x))) : left;
		const int bottom = rect.height > 0 ? std::max(top + 1, static_cast<int>(std::lround(to.y))) : top;
		const auto alpha = static_cast<unsigned>(static_cast<float>(color.alpha) * m_state.opacity + 0.5f);
		if (alpha == 0)
		{
			return;
		}
		for (int y = std::max(top, m_state.top); y < std::min(bottom, m_state.bottom); ++y)
		{
			std::uint32_t *row = m_pixels.data() + static_cast<std::ptrdiff_t>(y) * m_width;
			for (int x = std::max(left, m_state.left); x < std::min(right, m_state.right); ++x)
			{
				blend(row[x], color, alpha);
			}
		}
	}

	void Canvas::drawShape(const Rect &rect, float radius, float strokeWidth, Color color)
	{
		const Point from = toPixels(rect.position());
		const Point to = toPixels({rect.right(), rect.bottom()});
		const float left = std::round(from.x);
		const float top = std::round(from.y);
		const float right = std::round(to.x);
		const float bottom = std::round(to.y);
		const float halfWidth = (right - left) / 2;
		const float halfHeight = (bottom - top) / 2;
		const float corner = std::min({radius * m_scale, halfWidth, halfHeight});
		const float stroke = strokeWidth > 0 ? std::max(1.0f, std::round(strokeWidth * m_scale)) : 0;
		const float opacity = static_cast<float>(color.alpha) * m_state.opacity;
		if (halfWidth <= 0 || halfHeight <= 0 || opacity < 0.5f)
		{
			return;
		}
		// rows and columns outside of the corners are covered completely
		const float edge = std::max(corner, stroke) + 1;
		for (int y = std::max(static_cast<int>(top), m_state.top); y < std::min(static_cast<int>(bottom), m_state.bottom); ++y)
		{
			std::uint32_t *row = m_pixels.data() + static_cast<std::ptrdiff_t>(y) * m_width;
			const float centerY = static_cast<float>(y) + 0.5f;
			const bool middleRow = centerY - top > edge && bottom - centerY > edge;
			const float dy = std::abs(centerY - (top + bottom) / 2) - halfHeight + corner;
			for (int x = std::max(static_cast<int>(left), m_state.left); x < std::min(static_cast<int>(right), m_state.right); ++x)
			{
				const float centerX = static_cast<float>(x) + 0.5f;
				if (middleRow && centerX - left > edge && right - centerX > edge)
				{
					if (stroke > 0)
					{
						x = std::max(x, static_cast<int>(right - edge) - 1);
						continue;
					}
					blend(row[x], color, static_cast<unsigned>(opacity + 0.5f));
					continue;
				}
				// signed distance to the outline, negative inside
				const float dx = std::abs(centerX - (left + right) / 2) - halfWidth + corner;
				const float outside = dx > 0 && dy > 0 ? std::sqrt(dx * dx + dy * dy) : std::max(dx, dy);
				const float distance = outside - corner;
				float coverage = std::clamp(0.5f - distance, 0.0f, 1.0f);
				if (stroke > 0)
				{
					coverage -= std::clamp(0.5f - (distance + stroke), 0.0f, 1.0f);
				}
				if (coverage > 0)
				{
					blend(row[x], color, static_cast<unsigned>(coverage * opacity + 0.5f));
				}
			}
		}
	}

	void Canvas::fillRounded(const Rect &rect, float radius, Color color)
	{
		drawShape(rect, radius, 0, color);
	}

	void Canvas::strokeRounded(const Rect &rect, float radius, float width, Color color)
	{
		drawShape(rect, radius, width, color);
	}

	void Canvas::drawMask(const Mask &mask, int x, int y, Color color)
	{
		const float opacity = static_cast<float>(color.alpha) / 255 * m_state.opacity;
		const int firstRow = std::max(0, m_state.top - y);
		const int lastRow = std::min(mask.height, m_state.bottom - y);
		const int firstColumn = std::max(0, m_state.left - x);
		const int lastColumn = std::min(mask.width, m_state.right - x);
		for (int row = firstRow; row < lastRow; ++row)
		{
			std::uint32_t *target = m_pixels.data() + static_cast<std::ptrdiff_t>(y + row) * m_width + x;
			const std::size_t source = static_cast<std::size_t>(row) * static_cast<std::size_t>(mask.width);
			for (int column = firstColumn; column < lastColumn; ++column)
			{
				const std::size_t at = source + static_cast<std::size_t>(column);
				if (!mask.colors.empty())
				{
					const std::uint32_t pixel = mask.colors[at];
					const unsigned alpha = pixel >> 24;
					if (alpha > 0)
					{
						const auto channel = [&](int shift) { return static_cast<std::uint8_t>(std::min(255u, ((pixel >> shift) & 0xFF) * 255 / alpha)); };
						blend(target[column], {channel(16), channel(8), channel(0), 255}, static_cast<unsigned>(static_cast<float>(alpha) * opacity + 0.5f));
					}
				}
				else if (mask.coverage[at] > 0)
				{
					blend(target[column], color, static_cast<unsigned>(static_cast<float>(mask.coverage[at]) * opacity + 0.5f));
				}
			}
		}
	}

	namespace
	{
		void appendNumber(std::string &out, std::uint32_t value)
		{
			for (const int shift : {24, 16, 8, 0})
			{
				out += static_cast<char>((value >> shift) & 0xFF);
			}
		}

		void appendChunk(std::string &out, const std::string &type, const std::string &data)
		{
			static const std::array<std::uint32_t, 256> table = []
			{
				std::array<std::uint32_t, 256> values{};
				for (std::uint32_t i = 0; i < 256; ++i)
				{
					std::uint32_t value = i;
					for (int bit = 0; bit < 8; ++bit)
					{
						value = value & 1 ? 0xEDB88320u ^ (value >> 1) : value >> 1;
					}
					values[i] = value;
				}
				return values;
			}();
			const std::string content = type + data;
			std::uint32_t crc = 0xFFFFFFFFu;
			for (const char ch : content)
			{
				crc = table[(crc ^ static_cast<unsigned char>(ch)) & 0xFF] ^ (crc >> 8);
			}
			appendNumber(out, static_cast<std::uint32_t>(data.size()));
			out += content;
			appendNumber(out, crc ^ 0xFFFFFFFFu);
		}
	}

	bool Canvas::savePng(const std::string &path) const
	{
		std::string raw;
		for (int y = 0; y < m_height; ++y)
		{
			raw += '\0'; // no filter
			for (int x = 0; x < m_width; ++x)
			{
				const std::uint32_t pixel = m_pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(x)];
				raw += static_cast<char>((pixel >> 16) & 0xFF);
				raw += static_cast<char>((pixel >> 8) & 0xFF);
				raw += static_cast<char>(pixel & 0xFF);
			}
		}
		// zlib stream of stored blocks
		std::string data("\x78\x01", 2);
		constexpr std::size_t kBlock = 65535;
		std::uint32_t a = 1;
		std::uint32_t b = 0;
		for (std::size_t from = 0; from < raw.size(); from += kBlock)
		{
			const std::size_t size = std::min(kBlock, raw.size() - from);
			data += from + size == raw.size() ? '\1' : '\0';
			for (const std::size_t number : {size, ~size})
			{
				data += static_cast<char>(number & 0xFF);
				data += static_cast<char>((number >> 8) & 0xFF);
			}
			data.append(raw, from, size);
		}
		for (const char ch : raw)
		{
			a = (a + static_cast<unsigned char>(ch)) % 65521;
			b = (b + a) % 65521;
		}
		appendNumber(data, (b << 16) | a);

		std::string png("\x89PNG\r\n\x1a\n", 8);
		std::string header;
		appendNumber(header, static_cast<std::uint32_t>(m_width));
		appendNumber(header, static_cast<std::uint32_t>(m_height));
		header += std::string("\x08\x02\x00\x00\x00", 5);
		appendChunk(png, "IHDR", header);
		appendChunk(png, "IDAT", data);
		appendChunk(png, "IEND", {});
		return notes::writeFileAtomic(notes::pathFromUtf8(path), png, nullptr);
	}
}
