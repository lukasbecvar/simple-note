#pragma once
#include "graphics/TextLayout.h"

namespace sn::ui::theme
{
	using graphics::Color;
	constexpr Color kBackground = Color::rgb(0x181818);
	constexpr Color kSidebar = Color::rgb(0x202020);
	constexpr Color kSurface = Color::rgb(0x282828);
	constexpr Color kSurfaceRaised = Color::rgb(0x2c2c2c);
	constexpr Color kText = Color::rgb(0xE5E5E5);
	constexpr Color kTextSecondary = Color::rgb(0x999999);
	constexpr Color kTextMuted = Color::rgb(0x6b6b6b);
	constexpr Color kAccent = Color::rgb(0xD6A85C);
	constexpr Color kAccentSoft = kAccent.withOpacity(0.14f);
	constexpr Color kOnAccent = Color::rgb(0x1b1b1b);
	constexpr Color kBorder = Color::rgb(0x303030);
	constexpr Color kHover = Color::white(0.045f);
	constexpr Color kPressed = Color::white(0.08f);
	constexpr Color kSelection = kAccent.withOpacity(0.30f);
	constexpr Color kDanger = Color::rgb(0xE5735F);
	constexpr Color kDangerStrong = Color::rgb(0xC4483A);
	constexpr Color kCodeBackground = Color::rgb(0x262626);
	constexpr Color kCodeText = Color::rgb(0xE8C98F);
	constexpr Color kQuoteBar = Color::rgb(0x4a4136);
	constexpr float kFontSize = 14;
	constexpr float kFontSizeSmall = 13;
	constexpr float kFontSizeTitle = 26;
	constexpr float kEditorFontSize = 16;
	constexpr float kTitleBarHeight = 38;
	constexpr float kStatusBarHeight = 26;
	constexpr float kRadius = 6;
	constexpr float kRadiusSmall = 4;
	constexpr float kEditorMaxWidth = 1140;
	constexpr int kFast = 90; // milliseconds
	constexpr int kNormal = 150;

	inline graphics::TextStyle textStyle(float size, Color color, int weight = 400, float letterSpacing = 0)
	{
		graphics::TextStyle style;
		style.font.size = size;
		style.font.weight = weight;
		style.color = color;
		style.letterSpacing = letterSpacing;
		return style;
	}
}
