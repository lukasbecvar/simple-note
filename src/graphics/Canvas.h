#pragma once
#include "graphics/Geometry.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sn::graphics
{
	// coverage of a glyph or an icon, or a color image with premultiplied alpha
	struct Mask
	{
		int width = 0;
		int height = 0;
		std::vector<std::uint8_t> coverage;
		std::vector<std::uint32_t> colors; // 0xAARRGGBB
	};

	/**
	  software renderer
	  coordinates are logical units, the scale turns them into pixels
	 */
	class Canvas
	{
		public:
			void resize(int width, int height, float scale);
			int width() const { return m_width; }
			int height() const { return m_height; }
			float scale() const { return m_scale; }
			// 0xFFRRGGBB, rows without padding
			const std::vector<std::uint32_t> &pixels() const { return m_pixels; }

			void save();
			void restore();
			void translate(float dx, float dy);
			void clip(const Rect &rect);
			void multiplyOpacity(float opacity);
			// visible part of the current coordinate system
			Rect clipBounds() const;

			void fill(const Rect &rect, Color color);
			void fillRounded(const Rect &rect, float radius, Color color);
			void strokeRounded(const Rect &rect, float radius, float width, Color color);
			// position in pixels
			void drawMask(const Mask &mask, int x, int y, Color color);
			// position in pixels of a logical point
			Point toPixels(Point point) const;
			[[nodiscard]] bool savePng(const std::string &path) const;

		private:
			struct State
			{
				Point offset; // pixels
				int left = 0;
				int top = 0;
				int right = 0;
				int bottom = 0;
				float opacity = 1;
			};

			void blend(std::uint32_t &pixel, Color color, unsigned alpha) const;
			void drawShape(const Rect &rect, float radius, float strokeWidth, Color color);
			int m_width = 0;
			int m_height = 0;
			float m_scale = 1;
			std::vector<std::uint32_t> m_pixels;
			State m_state;
			std::vector<State> m_states;
	};
}
