#pragma once
#include <algorithm>
#include <cstdint>

namespace sn::graphics
{
	struct Point
	{
		float x = 0;
		float y = 0;
		Point operator+(const Point &other) const { return {x + other.x, y + other.y}; }
		Point operator-(const Point &other) const { return {x - other.x, y - other.y}; }
		bool operator==(const Point &) const = default;
	};

	struct Rect
	{
		float x = 0;
		float y = 0;
		float width = 0;
		float height = 0;
		float right() const { return x + width; }
		float bottom() const { return y + height; }
		Point position() const { return {x, y}; }
		Point center() const { return {x + width / 2, y + height / 2}; }
		bool contains(const Point &point) const { return point.x >= x && point.y >= y && point.x < right() && point.y < bottom(); }
		Rect moved(float dx, float dy) const { return {x + dx, y + dy, width, height}; }
		Rect grown(float amount) const { return {x - amount, y - amount, width + 2 * amount, height + 2 * amount}; }
		bool operator==(const Rect &) const = default;

		Rect intersected(const Rect &other) const
		{
			const float left = std::max(x, other.x);
			const float top = std::max(y, other.y);
			return {left, top, std::max(0.0f, std::min(right(), other.right()) - left), std::max(0.0f, std::min(bottom(), other.bottom()) - top)};
		}
	};

	struct Color
	{
		std::uint8_t red = 0;
		std::uint8_t green = 0;
		std::uint8_t blue = 0;
		std::uint8_t alpha = 255;
		bool operator==(const Color &) const = default;
		static constexpr Color rgb(std::uint32_t value) { return {static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value), 255}; }
		static constexpr Color white(float opacity) { return {255, 255, 255, static_cast<std::uint8_t>(opacity * 255 + 0.5f)}; }
		static constexpr Color black(float opacity) { return {0, 0, 0, static_cast<std::uint8_t>(opacity * 255 + 0.5f)}; }
		constexpr Color withOpacity(float opacity) const { return {red, green, blue, static_cast<std::uint8_t>(opacity * 255 + 0.5f)}; }

		// factor above 1 is lighter, below 1 darker
		constexpr Color scaled(float factor) const
		{
			const auto channel = [factor](std::uint8_t value) { return static_cast<std::uint8_t>(std::clamp(static_cast<float>(value) * factor, 0.0f, 255.0f)); };
			return {channel(red), channel(green), channel(blue), alpha};
		}
	};
}
