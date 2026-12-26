#include "graphics/Icons.h"
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <numbers>
#include <tuple>

namespace sn::graphics
{
	namespace
	{
		constexpr float kViewBox = 24;

		// svg paths on a 24 by 24 grid
		const std::map<std::string, std::string, std::less<>> kPaths{
			{"note", "M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8z M14 3v5h5 M9 13h6 M9 17h4"},
			{"folder", "M3 7.5A2.5 2.5 0 0 1 5.5 5H9l2 2.2h7.5A2.5 2.5 0 0 1 21 9.7v7.8a2.5 2.5 0 0 1-2.5 2.5h-13A2.5 2.5 0 0 1 3 17.5z"},
			{"folderOpen", "M3 17.5V7.5A2.5 2.5 0 0 1 5.5 5H9l2 2.2h6.5A2.5 2.5 0 0 1 20 9.7V11 M3 17.5L5.6 11.8A1.5 1.5 0 0 1 7 11h13.2a1 1 0 0 1 .9 1.4l-2.6 6.1a2.5 2.5 0 0 1-2.3 1.5H5.5A2.5 2.5 0 0 1 3 17.5z"},
			{"folderPlus", "M3 7.5A2.5 2.5 0 0 1 5.5 5H9l2 2.2h7.5A2.5 2.5 0 0 1 21 9.7v7.8a2.5 2.5 0 0 1-2.5 2.5h-13A2.5 2.5 0 0 1 3 17.5z M12 11v6 M9 14h6"},
			{"notePlus", "M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8z M14 3v5h5 M12 11v6 M9 14h6"},
			{"chevronRight", "M9.5 6.5l5.5 5.5-5.5 5.5"},
			{"chevronDown", "M6.5 9.5l5.5 5.5 5.5-5.5"},
			{"plus", "M12 5v14 M5 12h14"},
			{"search", "M17 11a6 6 0 1 1-12 0a6 6 0 1 1 12 0z M20 20l-4.6-4.6"},
			{"settings", "M4 6h9 M17 6h3 M15 4v4 M4 12h3 M11 12h9 M9 10v4 M4 18h11 M19 18h1 M17 16v4"},
			{"minimize", "M6 12h12"},
			{"maximize", "M6.5 6.5h11v11h-11z"},
			{"restore", "M8.5 8.5h9v9h-9z M6 15.5V6h9.5"},
			{"close", "M6.5 6.5l11 11 M17.5 6.5l-11 11"},
			{"listBullet", "M10 6.5h10 M10 12h10 M10 17.5h10 M5 6.5h.01 M5 12h.01 M5 17.5h.01"},
			{"listNumber", "M10.5 6.5h9.5 M10.5 12h9.5 M10.5 17.5h9.5 M4 5l1.5-1v5 M3.8 13.2a1.4 1.4 0 0 1 2.7.5c0 1-2.7 1.8-2.7 3.3h2.8"},
			{"checklist", "M3.5 6.8l1.6 1.6 2.9-3.2 M3.5 16.8l1.6 1.6 2.9-3.2 M11 7h9 M11 17h9"},
			{"quote", "M6 17c1.8-.8 3-2.4 3-4.5V7H5v5h4 M15 17c1.8-.8 3-2.4 3-4.5V7h-4v5h4"},
			{"code", "M9 7.5L4.5 12 9 16.5 M15 7.5l4.5 4.5-4.5 4.5"},
			{"codeBlock", "M5 4.5h14a1.5 1.5 0 0 1 1.5 1.5v12a1.5 1.5 0 0 1-1.5 1.5H5A1.5 1.5 0 0 1 3.5 18V6A1.5 1.5 0 0 1 5 4.5z M10 9.5L7.5 12l2.5 2.5 M14 9.5l2.5 2.5-2.5 2.5"},
			{"link", "M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1.2 1.2 M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1.2-1.2"},
			{"rule", "M3.5 12h17 M8 7h8 M8 17h8"},
			{"trash", "M4.5 7h15 M10 11v6 M14 11v6 M6.5 7l.9 12.1A1 1 0 0 0 8.4 20h7.2a1 1 0 0 0 1-.9L17.5 7 M9 7V4.5h6V7"},
			{"pencil", "M4 20h4.2L19 9.2a2.1 2.1 0 0 0-3-3L5.2 17v3z M14.5 7.5l3 3"},
			{"external", "M14 4h6v6 M20 4l-8.5 8.5 M19 14v4.5a1.5 1.5 0 0 1-1.5 1.5h-12A1.5 1.5 0 0 1 4 18.5v-12A1.5 1.5 0 0 1 5.5 5H10"},
			{"sidebar", "M5 4.5h14a1.5 1.5 0 0 1 1.5 1.5v12a1.5 1.5 0 0 1-1.5 1.5H5A1.5 1.5 0 0 1 3.5 18V6A1.5 1.5 0 0 1 5 4.5z M9.5 4.5v15"},
			{"check", "M5 12.5l4.5 4.5L19 7.5"},
			{"warning", "M12 4l9 16H3z M12 10v4.5 M12 17.5h.01"},
			{"clear", "M5 19h14 M8.5 15.5L16 5 M6 9h9"},
			{"pin", "M12 16.5V21 M9 4h6 M10 4v5.5L6.5 13v3.5h11V13L14 9.5V4"},
			{"import", "M12 3.5v10 M8 9.5l4 4 4-4 M4.5 14v3.5A2.5 2.5 0 0 0 7 20h10a2.5 2.5 0 0 0 2.5-2.5V14"},
			{"noteOpen", "M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8z M14 3v5h5 M12 10.5v6.5 M9.5 14.5L12 17l2.5-2.5"},
		};

		struct Segment
		{
			Point from;
			Point to;
		};

		// commands used by the icons: M L H V C A Z and their relative forms
		class PathParser
		{
			public:
				explicit PathParser(const std::string &path): m_at(path.c_str()) {}

				std::vector<Segment> parse()
				{
					char command = 'M';
					while (skipSeparators())
					{
						if (std::isalpha(static_cast<unsigned char>(*m_at)))
						{
							command = *m_at++;
						}
						run(command);
						if (command == 'M' || command == 'm')
						{
							command = command == 'M' ? 'L' : 'l'; // further points are lines
						}
					}
					return m_segments;
				}

			private:
				bool skipSeparators()
				{
					while (*m_at == ' ' || *m_at == ',')
					{
						++m_at;
					}
					return *m_at != '\0';
				}

				float number()
				{
					skipSeparators();
					// strtod depends on the locale
					float sign = 1;
					if (*m_at == '-' || *m_at == '+')
					{
						sign = *m_at++ == '-' ? -1.0f : 1.0f;
					}
					float value = 0;
					while (std::isdigit(static_cast<unsigned char>(*m_at)))
					{
						value = value * 10 + static_cast<float>(*m_at++ - '0');
					}
					if (*m_at == '.')
					{
						++m_at;
						for (float digit = 0.1f; std::isdigit(static_cast<unsigned char>(*m_at)); digit /= 10)
						{
							value += digit * static_cast<float>(*m_at++ - '0');
						}
					}
					return sign * value;
				}

				Point point(bool relative)
				{
					const float x = number();
					const float y = number();
					return relative ? m_current + Point{x, y} : Point{x, y};
				}

				void lineTo(Point to)
				{
					m_segments.push_back({m_current, to});
					m_current = to;
				}

				void run(char command)
				{
					const bool relative = std::islower(static_cast<unsigned char>(command));
					switch (std::toupper(static_cast<unsigned char>(command)))
					{
						case 'M':
							m_current = m_start = point(relative);
							break;
						case 'L':
							lineTo(point(relative));
							break;
						case 'H':
							lineTo({number() + (relative ? m_current.x : 0), m_current.y});
							break;
						case 'V':
							lineTo({m_current.x, number() + (relative ? m_current.y : 0)});
							break;
						case 'C':
							curve(relative);
							break;
						case 'A':
							arc(relative);
							break;
						case 'Z':
							lineTo(m_start);
							break;
						default:
							++m_at; // unknown command
							break;
					}
				}

				void curve(bool relative)
				{
					const Point p0 = m_current;
					const Point p1 = point(relative);
					const Point p2 = point(relative);
					const Point p3 = point(relative);
					constexpr int kSteps = 12;
					for (int i = 1; i <= kSteps; ++i)
					{
						const float t = static_cast<float>(i) / kSteps;
						const float u = 1 - t;
						const float a = u * u * u;
						const float b = 3 * u * u * t;
						const float c = 3 * u * t * t;
						const float d = t * t * t;
						lineTo({a * p0.x + b * p1.x + c * p2.x + d * p3.x, a * p0.y + b * p1.y + c * p2.y + d * p3.y});
					}
				}

				// circular arcs only
				void arc(bool relative)
				{
					float radius = number();
					number();
					number();
					const bool large = flag();
					const bool sweep = flag();
					const Point from = m_current;
					const Point to = point(relative);
					const Point half{(from.x - to.x) / 2, (from.y - to.y) / 2};
					const float squared = half.x * half.x + half.y * half.y;
					if (squared <= 0)
					{
						return;
					}
					radius = std::max(radius, std::sqrt(squared));
					const float factor = std::sqrt(std::max(0.0f, radius * radius / squared - 1)) * (large == sweep ? -1.0f : 1.0f);
					const Point center{(from.x + to.x) / 2 + factor * half.y, (from.y + to.y) / 2 - factor * half.x};
					const float start = std::atan2(from.y - center.y, from.x - center.x);
					float angle = std::atan2(to.y - center.y, to.x - center.x) - start;
					constexpr float kFull = 2 * std::numbers::pi_v<float>;
					if (sweep && angle < 0)
					{
						angle += kFull;
					}
					else if (!sweep && angle > 0)
					{
						angle -= kFull;
					}
					const int steps = std::max(2, static_cast<int>(std::ceil(std::abs(angle) / 0.2f)));
					for (int i = 1; i < steps; ++i)
					{
						const float at = start + angle * static_cast<float>(i) / static_cast<float>(steps);
						lineTo({center.x + radius * std::cos(at), center.y + radius * std::sin(at)});
					}
					lineTo(to);
				}

				// flags may be written without a separator behind them
				bool flag()
				{
					skipSeparators();
					return *m_at++ == '1';
				}

				const char *m_at = nullptr;
				Point m_current;
				Point m_start;
				std::vector<Segment> m_segments;
		};

		float distance(const Point &point, const Segment &segment)
		{
			const Point direction = segment.to - segment.from;
			const Point offset = point - segment.from;
			const float length = direction.x * direction.x + direction.y * direction.y;
			const float t = length > 0 ? std::clamp((offset.x * direction.x + offset.y * direction.y) / length, 0.0f, 1.0f) : 0.0f;
			return std::hypot(offset.x - t * direction.x, offset.y - t * direction.y);
		}

		// lines with round caps and joins
		Mask strokePath(const std::string &path, float size, float strokeWidth)
		{
			const std::vector<Segment> segments = PathParser(path).parse();
			const int pixels = static_cast<int>(std::ceil(size)) + 2;
			const float scale = size / kViewBox;
			Mask mask;
			mask.width = mask.height = pixels;
			mask.coverage.resize(static_cast<std::size_t>(pixels) * static_cast<std::size_t>(pixels));
			for (int y = 0; y < pixels; ++y)
			{
				for (int x = 0; x < pixels; ++x)
				{
					const Point point{(static_cast<float>(x) - 0.5f) / scale, (static_cast<float>(y) - 0.5f) / scale};
					float nearest = kViewBox;
					for (const Segment &segment : segments)
					{
						nearest = std::min(nearest, distance(point, segment));
					}
					const float coverage = std::clamp(strokeWidth / 2 - nearest * scale + 0.5f, 0.0f, 1.0f);
					mask.coverage[static_cast<std::size_t>(y) * static_cast<std::size_t>(pixels) + static_cast<std::size_t>(x)] = static_cast<std::uint8_t>(coverage * 255 + 0.5f);
				}
			}
			return mask;
		}
	}

	void drawIcon(Canvas &canvas, std::string_view name, Point center, float size, Color color, float strokeWidth)
	{
		static std::map<std::tuple<std::string, int, int>, Mask, std::less<>> cache;
		const auto path = kPaths.find(name);
		if (path == kPaths.end())
		{
			return;
		}
		const float pixels = size * canvas.scale();
		const float stroke = strokeWidth * canvas.scale();
		const std::tuple key(path->first, static_cast<int>(std::lround(pixels * 16)), static_cast<int>(std::lround(stroke * 16)));
		auto known = cache.find(key);
		if (known == cache.end())
		{
			known = cache.emplace(key, strokePath(path->second, pixels, stroke)).first;
		}
		const Point at = canvas.toPixels(center);
		canvas.drawMask(known->second, static_cast<int>(std::lround(at.x - pixels / 2)) - 1, static_cast<int>(std::lround(at.y - pixels / 2)) - 1, color);
	}
}
