/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_LAZY_LAZY_THEME_H
#define GAME_CLIENT_COMPONENTS_LAZY_LAZY_THEME_H

#include <base/color.h>

#include <engine/graphics.h>

#include <game/client/ui_rect.h>

// Shared LazyClient visual language: deep navy glass surfaces with cyan and
// violet accents. The user's ui_color setting still drives the menu background
// and in-game tint; this layer themes the foreground chrome consistently.
namespace LazyTheme
{
	inline ColorRGBA Mix(ColorRGBA A, ColorRGBA B, float T)
	{
		T = std::clamp(T, 0.0f, 1.0f);
		return ColorRGBA(
			A.r + (B.r - A.r) * T,
			A.g + (B.g - A.g) * T,
			A.b + (B.b - A.b) * T,
			A.a + (B.a - A.a) * T);
	}

	inline ColorRGBA SurfaceDeep(float Alpha = 0.94f) { return ColorRGBA(0.030f, 0.045f, 0.080f, Alpha); }
	inline ColorRGBA Surface(float Alpha = 0.92f) { return ColorRGBA(0.050f, 0.072f, 0.120f, Alpha); }
	inline ColorRGBA SurfaceRaised(float Alpha = 0.94f) { return ColorRGBA(0.075f, 0.105f, 0.165f, Alpha); }
	inline ColorRGBA SurfaceHover(float Alpha = 0.96f) { return ColorRGBA(0.115f, 0.165f, 0.250f, Alpha); }

	inline ColorRGBA PanelTop(float Alpha = 0.92f) { return ColorRGBA(0.085f, 0.115f, 0.180f, Alpha); }
	inline ColorRGBA PanelBottom(float Alpha = 0.92f) { return ColorRGBA(0.038f, 0.055f, 0.095f, Alpha); }
	inline ColorRGBA HeaderTop(float Alpha = 0.96f) { return ColorRGBA(0.095f, 0.135f, 0.210f, Alpha); }
	inline ColorRGBA HeaderBottom(float Alpha = 0.94f) { return ColorRGBA(0.050f, 0.072f, 0.125f, Alpha); }

	inline ColorRGBA AccentCyan(float Alpha = 1.0f) { return ColorRGBA(0.240f, 0.780f, 0.960f, Alpha); }
	inline ColorRGBA AccentViolet(float Alpha = 1.0f) { return ColorRGBA(0.590f, 0.440f, 0.980f, Alpha); }
	inline ColorRGBA AccentCyanSoft(float Alpha = 0.32f) { return ColorRGBA(0.200f, 0.650f, 0.880f, Alpha); }
	inline ColorRGBA AccentVioletSoft(float Alpha = 0.32f) { return ColorRGBA(0.520f, 0.380f, 0.900f, Alpha); }

	inline ColorRGBA Border(float Alpha = 0.42f) { return ColorRGBA(0.330f, 0.560f, 0.780f, Alpha); }
	inline ColorRGBA BorderSoft(float Alpha = 0.22f) { return ColorRGBA(0.420f, 0.640f, 0.850f, Alpha); }
	inline ColorRGBA BorderStrong(float Alpha = 0.70f) { return ColorRGBA(0.350f, 0.760f, 0.960f, Alpha); }

	inline ColorRGBA TextMuted(float Alpha = 0.68f) { return ColorRGBA(0.760f, 0.830f, 0.930f, Alpha); }
	inline ColorRGBA Success(float Alpha = 1.0f) { return ColorRGBA(0.280f, 0.880f, 0.620f, Alpha); }
	inline ColorRGBA Danger(float Alpha = 1.0f) { return ColorRGBA(1.000f, 0.380f, 0.460f, Alpha); }
	inline ColorRGBA Warning(float Alpha = 1.0f) { return ColorRGBA(1.000f, 0.780f, 0.380f, Alpha); }
	inline ColorRGBA Gold(float Alpha = 1.0f) { return ColorRGBA(1.000f, 0.820f, 0.360f, Alpha); }

	inline ColorRGBA TabInactive(float Alpha = 0.42f) { return SurfaceRaised(Alpha); }
	inline ColorRGBA TabHover(float Alpha = 0.88f) { return Mix(SurfaceRaised(0.96f), AccentCyan(1.0f), 0.22f).WithAlpha(Alpha); }
	inline ColorRGBA TabActive(float Alpha = 0.94f) { return Mix(HeaderTop(0.96f), AccentCyanSoft(0.6f), 0.28f).WithAlpha(Alpha); }

	inline bool IsNeutral(ColorRGBA Color)
	{
		const float MaxC = std::max({Color.r, Color.g, Color.b});
		const float MinC = std::min({Color.r, Color.g, Color.b});
		return MaxC - MinC < 0.14f;
	}

	inline ColorRGBA ThemedButtonColor(ColorRGBA Requested, bool Checked, bool Hot)
	{
		if(Checked)
			return Mix(HeaderTop(0.98f), AccentViolet(1.0f), 0.24f);
		if(IsNeutral(Requested))
		{
			const float Alpha = std::clamp(std::max(Requested.a, 0.86f), 0.0f, 0.98f);
			ColorRGBA Base = Mix(SurfaceRaised(Alpha), PanelBottom(Alpha), 0.55f);
			if(Hot)
				Base = Mix(Base, AccentCyan(Alpha), 0.20f);
			return Base;
		}
		// Saturated overrides keep their semantic meaning (status indicators,
		// delete actions, etc.), tinted into the same glassy surface.
		const ColorRGBA Hue = Requested.WithAlpha(1.0f);
		ColorRGBA Base = Mix(Surface(0.94f), Hue, 0.32f);
		if(Hot)
			Base = Mix(Base, Hue, 0.16f);
		Base.a = std::clamp(std::max(Requested.a + 0.55f, 0.88f), 0.0f, 0.98f);
		return Base;
	}

	inline void DrawPanel(const CUIRect &Rect, float Rounding = 10.0f, int Corners = IGraphics::CORNER_ALL, float Alpha = 1.0f)
	{
		CUIRect BorderRect = Rect;
		BorderRect.Margin(-1.0f, &BorderRect);
		BorderRect.Draw(Border(0.42f * Alpha), Corners, Rounding + 1.0f);
		const ColorRGBA Top = PanelTop(0.94f * Alpha);
		const ColorRGBA Bottom = PanelBottom(0.94f * Alpha);
		Rect.Draw4(Top, Top, Bottom, Bottom, Corners, Rounding);
	}

	inline void DrawPanelFlat(const CUIRect &Rect, float Rounding = 8.0f, int Corners = IGraphics::CORNER_ALL, float Alpha = 1.0f, bool Raised = false)
	{
		CUIRect BorderRect = Rect;
		BorderRect.Margin(-1.0f, &BorderRect);
		BorderRect.Draw(Border(0.28f * Alpha), Corners, Rounding + 1.0f);
		Rect.Draw(Raised ? SurfaceRaised(0.92f * Alpha) : Surface(0.92f * Alpha), Corners, Rounding);
	}

	inline void DrawHeader(const CUIRect &Rect, int Corners = IGraphics::CORNER_T, float Rounding = 10.0f, float Alpha = 1.0f)
	{
		const ColorRGBA Top = HeaderTop(0.96f * Alpha);
		const ColorRGBA Bottom = HeaderBottom(0.95f * Alpha);
		Rect.Draw4(Top, Top, Bottom, Bottom, Corners, Rounding);
	}

	inline void DrawAccentBar(const CUIRect &Rect, float Rounding = 4.0f, float Alpha = 1.0f)
	{
		Rect.Draw4(AccentCyan(Alpha), AccentCyan(Alpha), AccentViolet(Alpha), AccentViolet(Alpha), IGraphics::CORNER_ALL, Rounding);
	}

	inline void DrawDivider(const CUIRect &Rect, float Alpha = 0.30f)
	{
		Rect.Draw(BorderSoft(Alpha), IGraphics::CORNER_NONE, 0.0f);
	}

	inline void DrawPill(const CUIRect &Rect, bool Checked, bool Hot, float Rounding = 5.0f, float Alpha = 1.0f)
	{
		ColorRGBA Fill = ThemedButtonColor(ColorRGBA(1, 1, 1, 0.5f), Checked, Hot);
		Fill.a *= Alpha;
		CUIRect BorderRect = Rect;
		BorderRect.Margin(-1.0f, &BorderRect);
		BorderRect.Draw((Checked ? AccentCyan(0.55f) : Border(0.34f)).WithMultipliedAlpha(Alpha), IGraphics::CORNER_ALL, Rounding + 1.0f);
		Rect.Draw(Fill, IGraphics::CORNER_ALL, Rounding);
	}
}

#endif // GAME_CLIENT_COMPONENTS_LAZY_LAZY_THEME_H
