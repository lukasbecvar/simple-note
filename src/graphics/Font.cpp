#include "graphics/Font.h"
#include "base/Log.h"
#include "base/Text.h"
#include "notes/NoteFile.h"
#include "platform/Paths.h"
#include <cmath>
#include <cstdlib>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_SYNTHESIS_H
#include <hb-ft.h>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <fontconfig/fontconfig.h>
#endif

namespace sn::graphics
{
	namespace
	{
		struct FontFile
		{
			std::string path;
			long index = 0;
			bool embolden = false;
			bool slant = false;
			auto operator<=>(const FontFile &) const = default;
		};

		FT_Library library()
		{
			static const FT_Library instance = []
			{
				FT_Library created = nullptr;
				if (FT_Init_FreeType(&created) != 0)
				{
					log::warn("font", "cannot start freetype");
					std::abort();
				}
				return created;
			}();
			return instance;
		}

#ifdef _WIN32
		std::string fontsFolder()
		{
			const char *root = std::getenv("SystemRoot");
			return text::replaceAll(root ? root : "C:/Windows", "\\", "/") + "/Fonts/";
		}

		std::vector<FontFile> findFiles(const FontStyle &style)
		{
			const bool bold = style.weight >= 700;
			const bool half = style.weight >= 600 && !bold;
			std::vector<std::string> names;
			if (style.family == FontFamily::Monospace)
			{
				names = {bold ? "consolab.ttf" : style.italic ? "consolai.ttf" : "consola.ttf", "cour.ttf"};
			}
			else
			{
				names = {bold ? (style.italic ? "segoeuiz.ttf" : "segoeuib.ttf") : half ? (style.italic ? "seguisbi.ttf" : "seguisb.ttf") : style.italic ? "segoeuii.ttf" : "segoeui.ttf", "arial.ttf"};
			}
			for (const char *fallback : {"seguiemj.ttf", "seguisym.ttf", "msyh.ttc", "malgun.ttf", "YuGothR.ttc", "Nirmala.ttc", "LeelawUI.ttf", "arial.ttf"})
			{
				names.emplace_back(fallback);
			}
			std::vector<FontFile> files;
			for (const std::string &name : names)
			{
				if (paths::exists(fontsFolder() + name))
				{
					files.push_back({fontsFolder() + name});
				}
			}
			return files;
		}
#else
		// font chosen in the kde settings
		std::string desktopFont()
		{
			std::string content;
			const std::string file = paths::parent(paths::parent(paths::configFile())) + "/kdeglobals";
			if (!paths::exists(file) || !notes::readFile(notes::pathFromUtf8(file), &content, nullptr))
			{
				return {};
			}
			bool general = false;
			for (const std::string &line : text::split(content, '\n'))
			{
				if (line.starts_with('['))
				{
					general = line == "[General]";
				}
				else if (general && line.starts_with("font="))
				{
					return line.substr(5, line.find(',') - 5);
				}
			}
			return {};
		}

		int fontconfigWeight(int weight)
		{
			return FcWeightFromOpenType(weight);
		}

		std::vector<FontFile> findFiles(const FontStyle &style)
		{
			static const std::string desktop = desktopFont();
			FcPattern *pattern = FcPatternCreate();
			const auto addFamily = [&](const std::string &name) { FcPatternAddString(pattern, FC_FAMILY, reinterpret_cast<const FcChar8 *>(name.c_str())); };
			if (style.family == FontFamily::Monospace)
			{
				addFamily("monospace");
			}
			else
			{
				if (!desktop.empty())
				{
					addFamily(desktop);
				}
				addFamily("system-ui");
				addFamily("sans-serif");
			}
			FcPatternAddInteger(pattern, FC_WEIGHT, fontconfigWeight(style.weight));
			FcPatternAddInteger(pattern, FC_SLANT, style.italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
			FcPatternAddBool(pattern, FC_SCALABLE, FcTrue);
			FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
			FcDefaultSubstitute(pattern);
			FcResult result = FcResultMatch;
			FcFontSet *found = FcFontSort(nullptr, pattern, FcTrue, nullptr, &result);
			std::vector<FontFile> files;
			for (int i = 0; found && i < found->nfont; ++i)
			{
				FcPattern *font = FcFontRenderPrepare(nullptr, pattern, found->fonts[i]);
				FcChar8 *path = nullptr;
				int index = 0;
				int weight = FC_WEIGHT_REGULAR;
				int slant = FC_SLANT_ROMAN;
				FcBool variable = FcFalse;
				FcPatternGetBool(found->fonts[i], FC_VARIABLE, 0, &variable);
				if (!variable && FcPatternGetString(font, FC_FILE, 0, &path) == FcResultMatch)
				{
					FcPatternGetInteger(font, FC_INDEX, 0, &index);
					FcPatternGetInteger(found->fonts[i], FC_WEIGHT, 0, &weight);
					FcPatternGetInteger(found->fonts[i], FC_SLANT, 0, &slant);
					const bool embolden = style.weight >= 600 && weight < FC_WEIGHT_DEMIBOLD;
					files.push_back({reinterpret_cast<const char *>(path), index, embolden, style.italic && slant == FC_SLANT_ROMAN});
				}
				FcPatternDestroy(font);
			}
			if (found)
			{
				FcFontSetDestroy(found);
			}
			FcPatternDestroy(pattern);
			return files;
		}
#endif

		class Face final : public FontFace
		{
			public:
				Face(FT_Face face, const FontFile &file, float size): m_face(face), m_file(file)
				{
					if (FT_IS_SCALABLE(face))
					{
						FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(std::lround(size * 64)), 72, 72);
					}
					else
					{
						// bitmap fonts, mostly emoji, are scaled from the closest size
						int best = 0;
						for (int i = 1; i < face->num_fixed_sizes; ++i)
						{
							best = face->available_sizes[i].y_ppem > face->available_sizes[best].y_ppem ? i : best;
						}
						FT_Select_Size(face, best);
						m_bitmapScale = size * 64 / static_cast<float>(face->available_sizes[best].y_ppem);
					}
					m_font = hb_ft_font_create_referenced(face);
					hb_ft_font_set_load_flags(m_font, kLoadFlags);
					unitScale = m_bitmapScale / 64;
					ascent = static_cast<float>(face->size->metrics.ascender) * unitScale;
					descent = -static_cast<float>(face->size->metrics.descender) * unitScale;
				}

				~Face() override
				{
					hb_font_destroy(m_font);
					FT_Done_Face(m_face);
				}

				Face(const Face &) = delete;
				Face &operator=(const Face &) = delete;
				hb_font_t *shaper() override { return m_font; }
				bool hasCharacter(char32_t ch) override { return FT_Get_Char_Index(m_face, ch) != 0; }

				const Glyph &glyph(unsigned index, int quarter) override
				{
					const std::pair key(index, quarter);
					const auto known = m_glyphs.find(key);
					return known != m_glyphs.end() ? known->second : m_glyphs.emplace(key, render(index, quarter)).first->second;
				}

			private:
				static constexpr int kLoadFlags = FT_LOAD_NO_HINTING | FT_LOAD_COLOR;

				Glyph render(unsigned index, int quarter)
				{
					Glyph result;
					if (FT_Load_Glyph(m_face, index, kLoadFlags) != 0)
					{
						return result;
					}
					FT_GlyphSlot slot = m_face->glyph;
					if (slot->format == FT_GLYPH_FORMAT_OUTLINE)
					{
						if (m_file.embolden)
						{
							FT_GlyphSlot_Embolden(slot);
						}
						if (m_file.slant)
						{
							FT_GlyphSlot_Oblique(slot);
						}
						FT_Outline_Translate(&slot->outline, quarter * 16, 0);
					}
					if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0)
					{
						return result;
					}
					const FT_Bitmap &bitmap = slot->bitmap;
					result.left = slot->bitmap_left;
					result.top = slot->bitmap_top;
					result.mask.width = static_cast<int>(bitmap.width);
					result.mask.height = static_cast<int>(bitmap.rows);
					const bool color = bitmap.pixel_mode == FT_PIXEL_MODE_BGRA;
					for (unsigned y = 0; y < bitmap.rows; ++y)
					{
						const unsigned char *row = bitmap.buffer + static_cast<std::ptrdiff_t>(y) * bitmap.pitch;
						for (unsigned x = 0; x < bitmap.width; ++x)
						{
							if (color)
							{
								const unsigned char *pixel = row + std::size_t{4} * x;
								result.mask.colors.push_back((std::uint32_t{pixel[3]} << 24) | (std::uint32_t{pixel[2]} << 16) | (std::uint32_t{pixel[1]} << 8) | pixel[0]);
							}
							else if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
							{
								result.mask.coverage.push_back(row[x / 8] & (0x80 >> (x % 8)) ? 255 : 0);
							}
							else
							{
								result.mask.coverage.push_back(row[x]);
							}
						}
					}
					if (color && m_bitmapScale != 1)
					{
						shrink(result);
					}
					return result;
				}

				// averages the pixels of a color glyph
				void shrink(Glyph &glyph) const
				{
					const Mask source = std::move(glyph.mask);
					glyph.mask = {};
					glyph.mask.width = std::max(1, static_cast<int>(std::lround(static_cast<float>(source.width) * m_bitmapScale)));
					glyph.mask.height = std::max(1, static_cast<int>(std::lround(static_cast<float>(source.height) * m_bitmapScale)));
					glyph.left = static_cast<int>(std::lround(static_cast<float>(glyph.left) * m_bitmapScale));
					glyph.top = static_cast<int>(std::lround(static_cast<float>(glyph.top) * m_bitmapScale));
					for (int y = 0; y < glyph.mask.height; ++y)
					{
						const int top = y * source.height / glyph.mask.height;
						const int bottom = std::max(top + 1, (y + 1) * source.height / glyph.mask.height);
						for (int x = 0; x < glyph.mask.width; ++x)
						{
							const int left = x * source.width / glyph.mask.width;
							const int right = std::max(left + 1, (x + 1) * source.width / glyph.mask.width);
							unsigned sums[4] = {};
							for (int sy = top; sy < bottom; ++sy)
							{
								for (int sx = left; sx < right; ++sx)
								{
									const std::uint32_t pixel = source.colors[static_cast<std::size_t>(sy) * static_cast<std::size_t>(source.width) + static_cast<std::size_t>(sx)];
									for (unsigned channel = 0; channel < 4; ++channel)
									{
										sums[channel] += (pixel >> (8 * channel)) & 0xFF;
									}
								}
							}
							const auto count = static_cast<unsigned>((bottom - top) * (right - left));
							glyph.mask.colors.push_back(((sums[3] / count) << 24) | ((sums[2] / count) << 16) | ((sums[1] / count) << 8) | (sums[0] / count));
						}
					}
				}

				FT_Face m_face = nullptr;
				FontFile m_file;
				hb_font_t *m_font = nullptr;
				float m_bitmapScale = 1;
				std::map<std::pair<unsigned, int>, Glyph> m_glyphs;
		};

		// opened fonts by file and size, never empty entries for broken files
		Face *openFace(const FontFile &file, float size)
		{
			static std::map<std::pair<FontFile, int>, std::unique_ptr<Face>> faces;
			const std::pair key(file, static_cast<int>(std::lround(size * 64)));
			auto known = faces.find(key);
			if (known == faces.end())
			{
				FT_Face face = nullptr;
				const bool usable = FT_New_Face(library(), file.path.c_str(), file.index, &face) == 0 && (FT_IS_SCALABLE(face) || face->num_fixed_sizes > 0);
				known = faces.emplace(key, usable ? std::make_unique<Face>(face, file, size) : nullptr).first;
			}
			return known->second.get();
		}

		const std::vector<FontFile> &filesFor(FontStyle style)
		{
			static std::map<FontStyle, std::vector<FontFile>> cache;
			style.size = 0;
			auto known = cache.find(style);
			if (known == cache.end())
			{
				known = cache.emplace(style, findFiles(style)).first;
			}
			return known->second;
		}
	}

	FontFace &fontFor(const FontStyle &style, float scale)
	{
		for (const FontFile &file : filesFor(style))
		{
			if (Face *face = openFace(file, style.size * scale))
			{
				return *face;
			}
		}
		log::warn("font", "no usable font is installed");
		std::exit(1);
	}

	FontFace &fallbackFor(const FontStyle &style, float scale, char32_t ch)
	{
		using Key = std::tuple<FontFamily, int, bool, char32_t>;
		static std::map<Key, std::optional<FontFile>> cache;
		const Key key(style.family, style.weight, style.italic, ch);
		auto known = cache.find(key);
		if (known == cache.end())
		{
			std::optional<FontFile> match;
			for (const FontFile &file : filesFor(style))
			{
				Face *face = openFace(file, style.size * scale);
				if (face && face->hasCharacter(ch))
				{
					match = file;
					break;
				}
			}
			known = cache.emplace(key, match).first;
		}
		Face *face = known->second ? openFace(*known->second, style.size * scale) : nullptr;
		return face ? *face : fontFor(style, scale);
	}
}
