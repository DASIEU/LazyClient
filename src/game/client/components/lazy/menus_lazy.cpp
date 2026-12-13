#include <base/io.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/components/lazy/lazy.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>
#include <game/version.h>

#include <algorithm>
#include <numeric>

enum
{
	LAZY_TAB_GAME = 0,
	LAZY_TAB_VISUALS,
	LAZY_TAB_CHAT_TRIGGERS,
	LAZY_TAB_MISCELLANEOUS,
	LAZY_TAB_INFO,
	NUM_LAZY_TABS,
};

static constexpr float LazyLineSize = 20.0f;
static constexpr float LazyMargin = 10.0f;
static constexpr float LazyMarginSmall = 5.0f;
static constexpr float LazyHeadlineSize = 18.0f;
static constexpr float LazyHeadlineHeight = 24.0f;

static constexpr const char *LAZY_INVITES_HEADER =
	"# LazyClient team invite list\n"
	"# One entry per line: approve <name>, ask <name> or deny <name>.\n"
	"# Names are case-insensitive. Later entries override earlier ones.\n"
	"# Unknown players who whisper !invite are appended here as ask.\n";

static void LazyInfoIconAt(CUIRect Icon, const char *pText, CUi *pUi, CGameClient *pGameClient)
{
	constexpr float TooltipWidth = 400.0f;
	constexpr float TooltipFade = 0.15f;

	pUi->DoButtonLogic(pText, 0, &Icon, BUTTONFLAG_NONE);
	const bool Hovered = pUi->HotItem() == pText;
	const ColorRGBA Fill = Hovered ? ColorRGBA(0.36f, 0.55f, 0.88f, 0.95f) : ColorRGBA(0.18f, 0.20f, 0.27f, 0.90f);
	Icon.Draw(Fill, IGraphics::CORNER_ALL, Icon.h / 2.0f);
	pUi->DoLabel(&Icon, "i", 11.0f, TEXTALIGN_MC);

	pGameClient->m_Tooltips.DoToolTip(pText, &Icon, pText, TooltipWidth);
	pGameClient->m_Tooltips.SetFadeTime(pText, TooltipFade);
}

// Draw the "i" right after a label, so long explanations sit next to the
// feature name instead of taking a whole row below it.
static void LazyInfoIconAfterText(CUIRect Row, float TextX, float FontSize, const char *pLabel, const char *pText, CUi *pUi, CGameClient *pGameClient)
{
	constexpr float IconSize = 16.0f;
	constexpr float Gap = 6.0f;

	CUIRect Icon;
	Icon.w = Icon.h = IconSize;
	const float LabelWidth = pGameClient->TextRender()->TextWidth(FontSize, pLabel);
	Icon.x = TextX + LabelWidth + Gap;
	Icon.y = Row.y + (Row.h - Icon.h) / 2.0f;
	if(Icon.x + Icon.w > Row.x + Row.w)
		Icon.x = Row.x + Row.w - Icon.w;
	LazyInfoIconAt(Icon, pText, pUi, pGameClient);
}

static void LazySectionTitle(CUIRect *pRect, const char *pTitle, CUi *pUi, CGameClient *pGameClient = nullptr, const char *pInfo = nullptr)
{
	CUIRect Label;
	pRect->HSplitTop(LazyHeadlineHeight, &Label, pRect);
	pUi->DoLabel(&Label, pTitle, LazyHeadlineSize, TEXTALIGN_ML);
	if(pGameClient != nullptr && pInfo != nullptr)
		LazyInfoIconAfterText(Label, Label.x, LazyHeadlineSize, pTitle, pInfo, pUi, pGameClient);
	pRect->HSplitTop(LazyMarginSmall, nullptr, pRect);
}

static void LazyInfoLabel(CUIRect *pRect, const char *pText, CUi *pUi, ITextRender *pTextRender)
{
	CUIRect Label;
	pRect->HSplitTop(16.0f, &Label, pRect);
	pTextRender->TextColor(1.0f, 1.0f, 1.0f, 0.65f);
	pUi->DoLabel(&Label, pText, 12.0f, TEXTALIGN_ML);
	pTextRender->TextColor(pTextRender->DefaultTextColor());
}

// Click-to-listen key binding row for LazyClient actions. The captured key name
// is written to a config string; the caller applies it through the matching
// Bind* method afterwards. Returns true when the binding changed.
static bool LazyKeyBindRow(CUi *pUi, CGameClient *pGameClient, CUIRect *pRect, const char *pLabel, char *pKeyName, size_t KeyNameSize, CButtonContainer *pReaderButton, CButtonContainer *pClearButton)
{
	CUIRect Row, Label, Spacer, Reader;
	pRect->HSplitTop(LazyLineSize, &Row, pRect);
	Row.VSplitLeft(210.0f, &Label, &Row);
	Row.VSplitRight(160.0f, &Spacer, &Reader);

	pUi->DoLabel(&Label, pLabel, 14.0f, TEXTALIGN_ML);

	IInput *pInput = pUi->Input();
	CBindSlot Current(KEY_UNKNOWN, KeyModifier::NONE);
	if(pKeyName[0] != '\0')
	{
		const int Key = pInput->FindKeyByName(pKeyName);
		if(Key != KEY_UNKNOWN)
			Current.m_Key = Key;
	}

	const CKeyBinder::CKeyReaderResult Result = pGameClient->m_KeyBinder.DoKeyReader(pReaderButton, pClearButton, &Reader, Current, false);
	if(Result.m_Bind == Current)
		return false;

	if(Result.m_Bind.m_Key == KEY_UNKNOWN)
		pKeyName[0] = '\0';
	else
		str_copy(pKeyName, pInput->KeyName(Result.m_Bind.m_Key), KeyNameSize);
	return true;
}

int CMenus::DoButton_CheckBoxWithInfo(const void *pId, const char *pText, int *pValue, CUIRect *pRect, float VMargin, const char *pInfo)
{
	CUIRect Row;
	pRect->HSplitTop(VMargin, &Row, pRect);

	CUIRect Check = Row;
	const float FontSize = VMargin * CUi::ms_FontmodHeight;
	const float LabelWidth = TextRender()->TextWidth(FontSize, pText);
	Check.w = std::min(Row.w, VMargin + 5.0f + LabelWidth);

	const int Logic = DoButton_CheckBoxAutoVMarginAndSet(pId, pText, pValue, &Check, VMargin);
	LazyInfoIconAfterText(Row, Row.x + VMargin + 5.0f, FontSize, pText, pInfo, Ui(), GameClient());
	return Logic;
}

// Input offsets are stored in 0.01-tick units. Display them as ticks so the
// slider matches the values used for prediction and BestClient's slider.
static void LazyTickAmountSlider(CUi *pUi, int *pValue, const CUIRect *pRect, const char *pLabel, int Min, int Max)
{
	int Value = std::clamp(*pValue, Min, Max);

	const int Increment = std::max(1, (Max - Min) / 35);
	if(pUi->Input()->ModifierIsPressed() && pUi->Input()->KeyPress(KEY_MOUSE_WHEEL_UP) && pUi->MouseInside(pRect))
		Value = std::clamp(Value + Increment, Min, Max);
	if(pUi->Input()->ModifierIsPressed() && pUi->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN) && pUi->MouseInside(pRect))
		Value = std::clamp(Value - Increment, Min, Max);

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "%s: %.2f ticks", pLabel, Value / 100.0f);

	CUIRect Label, ScrollBar;
	pRect->VSplitMid(&Label, &ScrollBar, std::min(10.0f, pRect->w * 0.05f));
	pUi->DoLabel(&Label, aBuf, Label.h * CUi::ms_FontmodHeight * 0.8f, TEXTALIGN_ML);

	const float Rel = (Value - Min) / (float)(Max - Min);
	const float NewRel = pUi->DoScrollbarH(pValue, &ScrollBar, Rel);
	Value = (int)(Min + NewRel * (Max - Min) + 0.5f);
	*pValue = std::clamp(Value, Min, Max);
}

static void LazyBeginScroll(CUIRect *pRect, CScrollRegion *pScrollRegion, CScrollRegionParams *pParams)
{
	pParams->m_ScrollUnit = 60.0f;
	pParams->m_ForceShowScrollbar = true;
	pParams->m_ScrollbarMargin = 5.0f;
	pScrollRegion->Begin(pRect, pParams);
	CUIRect Inner = *pRect;
	Inner.VSplitRight(5.0f, &Inner, nullptr);
	Inner.VSplitLeft(5.0f, nullptr, &Inner);
	*pRect = Inner;
}

static void LazyEndScroll(CScrollRegion *pScrollRegion, CUIRect ContentBottom)
{
	// Register the consumed content height so the scrollbar can actually
	// reach the lower sections of the LazyClient settings pages.
	ContentBottom.y += 10.0f;
	ContentBottom.h = 1.0f;
	pScrollRegion->AddRect(ContentBottom);
	pScrollRegion->End();
}

static void LazyOpenSaveFile(IClient *pClient, IStorage *pStorage, const char *pFile, const char *pHeader = nullptr)
{
	char aPath[IO_MAX_PATH_LENGTH];
	pStorage->GetCompletePath(IStorage::TYPE_SAVE, pFile, aPath, sizeof(aPath));
	if(!pStorage->FileExists(aPath, IStorage::TYPE_ABSOLUTE))
	{
		IOHANDLE File = pStorage->OpenFile(pFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(File)
		{
			if(pHeader != nullptr)
				io_write(File, pHeader, str_length(pHeader));
			io_close(File);
		}
	}
	pClient->ViewFile(aPath);
}

static void LazyGridRow(CUIRect *pRect, CUIRect *pLeft, CUIRect *pRight)
{
	CUIRect Row;
	pRect->HSplitTop(LazyLineSize * 1.5f, &Row, pRect);
	Row.VSplitMid(pLeft, pRight, LazyMarginSmall);
}

void CMenus::RenderSettingsLazy(CUIRect MainView)
{
	CUIRect TabBar, Button;
	MainView.HSplitTop(LazyLineSize, &TabBar, &MainView);

	const float TabWidth = TabBar.w / (float)NUM_LAZY_TABS;
	static CButtonContainer s_aPageTabs[NUM_LAZY_TABS] = {};
	static const char *s_apTabNames[NUM_LAZY_TABS] = {
		"Game",
		"Visuals",
		"Chat triggers",
		"Miscellaneous",
		"Info",
	};

	if(g_Config.m_LcUiSettingsTab < 0 || g_Config.m_LcUiSettingsTab >= NUM_LAZY_TABS)
		g_Config.m_LcUiSettingsTab = LAZY_TAB_GAME;

	for(int Tab = 0; Tab < NUM_LAZY_TABS; ++Tab)
	{
		TabBar.VSplitLeft(TabWidth, &Button, &TabBar);
		const int Corners = Tab == 0 ? IGraphics::CORNER_L : Tab == NUM_LAZY_TABS - 1 ? IGraphics::CORNER_R :
												IGraphics::CORNER_NONE;
		if(DoButton_MenuTab(&s_aPageTabs[Tab], Localize(s_apTabNames[Tab]), g_Config.m_LcUiSettingsTab == Tab, &Button, Corners, nullptr, nullptr, nullptr, nullptr, 4.0f))
			g_Config.m_LcUiSettingsTab = Tab;
	}

	MainView.HSplitTop(LazyMargin, nullptr, &MainView);

	switch(g_Config.m_LcUiSettingsTab)
	{
	case LAZY_TAB_GAME:
		RenderSettingsLazyGame(MainView);
		break;
	case LAZY_TAB_VISUALS:
		RenderSettingsLazyVisuals(MainView);
		break;
	case LAZY_TAB_CHAT_TRIGGERS:
		RenderSettingsLazyChatTriggers(MainView);
		break;
	case LAZY_TAB_MISCELLANEOUS:
		RenderSettingsLazyMiscellaneous(MainView);
		break;
	case LAZY_TAB_INFO:
		RenderSettingsLazyInfo(MainView);
		break;
	default:
		break;
	}
}

void CMenus::RenderSettingsLazyGame(CUIRect MainView)
{
	CUIRect Left, Right, Button, Tabs;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	LazyBeginScroll(&MainView, &s_ScrollRegion, &ScrollParams);

	MainView.VSplitMid(&Left, &Right, 30.0f);
	Left.VSplitLeft(5.0f, nullptr, &Left);
	Right.VSplitRight(5.0f, &Right, nullptr);

	// ---------------------------------------------------------------- Input modes
	LazySectionTitle(&Left, Localize("Input Modes"), Ui(), GameClient(), Localize("Shifts input prediction forward. The higher the amount, the earlier your tee reacts."));
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);

	Left.HSplitTop(LazyLineSize, &Tabs, &Left);
	static const char *s_apInputModes[] = {"Off", "Fast", "Best", "Saiko", "Cloud"};
	static CButtonContainer s_aInputModeButtons[5] = {};
	const float InputModeWidth = Tabs.w / 5.0f;
	for(int Mode = 0; Mode < 5; ++Mode)
	{
		CUIRect Tab;
		Tabs.VSplitLeft(InputModeWidth, &Tab, &Tabs);
		const int Corners = Mode == 0 ? IGraphics::CORNER_L : Mode == 4 ? IGraphics::CORNER_R :
										  IGraphics::CORNER_NONE;
		if(DoButton_MenuTab(&s_aInputModeButtons[Mode], Localize(s_apInputModes[Mode]), g_Config.m_LcInputMode == Mode, &Tab, Corners, nullptr, nullptr, nullptr, nullptr, 4.0f))
			g_Config.m_LcInputMode = Mode;
	}
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);

	if(g_Config.m_LcInputMode == 1)
	{
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcFastInputAmount, &g_Config.m_LcFastInputAmount, &Button, Localize("Fast amount"), 0, 200, &CUi::ms_LinearScrollbarScale, 0, " ms");
	}
	else if(g_Config.m_LcInputMode == 2)
	{
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		LazyTickAmountSlider(Ui(), &g_Config.m_LcBestInputAmount, &Button, Localize("Best amount"), 0, 1000);
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcBestInputSmoothing, &g_Config.m_LcBestInputSmoothing, &Button, Localize("Smoothing"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcBestInputLatencyComp, &g_Config.m_LcBestInputLatencyComp, &Button, Localize("Latency compensation"), 0, 50, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
	else if(g_Config.m_LcInputMode == 3)
	{
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		LazyTickAmountSlider(Ui(), &g_Config.m_LcSaikoInputAmount, &Button, Localize("Saiko amount"), 0, 500);
	}
	else if(g_Config.m_LcInputMode == 4)
	{
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		LazyTickAmountSlider(Ui(), &g_Config.m_LcCloudInputAmount, &Button, Localize("Cloud amount"), 0, 500);
	}

	if(g_Config.m_LcInputMode != 0)
	{
		Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcInputOthers, Localize("Apply to other tees"), &g_Config.m_LcInputOthers, &Left, LazyLineSize);
	}

	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	DoButton_CheckBoxWithInfo(&g_Config.m_ClSubTickAiming, Localize("Sub-tick aiming"), &g_Config.m_ClSubTickAiming, &Left, LazyLineSize, Localize("Sends aim updates between ticks for smoother hooks. Disable it if hooks feel unstable."));
	if(!g_Config.m_ClSubTickAiming)
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcFastInputRepredictHook, Localize("Repredict on mid-tick hook direction change (may lag)"), &g_Config.m_TcFastInputRepredictHook, &Left, LazyLineSize);

	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	Left.HSplitTop(LazyLineSize, &Button, &Left);
	static CButtonContainer s_ResetInputModeButton;
	if(DoButton_Menu(&s_ResetInputModeButton, Localize("Reset input mode settings"), 0, &Button))
	{
		ConfigManager()->Reset("lc_input_mode");
		ConfigManager()->Reset("lc_input_others");
		ConfigManager()->Reset("lc_fast_input_amount");
		ConfigManager()->Reset("lc_best_input_amount");
		ConfigManager()->Reset("lc_best_input_smoothing");
		ConfigManager()->Reset("lc_best_input_latency_comp");
		ConfigManager()->Reset("lc_saiko_input_amount");
		ConfigManager()->Reset("lc_cloud_input_amount");
		ConfigManager()->Reset("cl_sub_tick_aiming");
		ConfigManager()->Reset("tc_fast_input");
		ConfigManager()->Reset("tc_fast_input_others");
		ConfigManager()->Reset("tc_fast_input_repredict_hook");
	}

	// ---------------------------------------------------------------- Gores mode
	Left.HSplitTop(LazyMargin * 1.5f, nullptr, &Left);
	LazySectionTitle(&Left, Localize("Gores Mode"), Ui(), GameClient(), Localize("Holds the gun. Left click switches to the hammer, hits, then switches back after the delay."));
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcGoresMode, Localize("Enable gores mode"), &g_Config.m_LcGoresMode, &Left, LazyLineSize);

	if(g_Config.m_LcGoresMode)
	{
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcGoresIgnoreHeavy, Localize("Ignore shotgun, grenade, laser and ninja"), &g_Config.m_LcGoresIgnoreHeavy, &Left, LazyLineSize);
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcGoresSwitchDelay, &g_Config.m_LcGoresSwitchDelay, &Button, Localize("Switch back delay"), 0, 500, &CUi::ms_LinearScrollbarScale, 0, "ms");
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		static CButtonContainer s_BindGunKeyButton, s_ClearGunKeyButton;
		if(LazyKeyBindRow(Ui(), GameClient(), &Button, Localize("Gun fire key"), g_Config.m_LcGoresGunKey, sizeof(g_Config.m_LcGoresGunKey), &s_BindGunKeyButton, &s_ClearGunKeyButton))
			GameClient()->m_Lazy.BindGunKey();
	}

	// ---------------------------------------------------------------- Dynamic warmup
	Left.HSplitTop(LazyMargin * 1.5f, nullptr, &Left);
	LazySectionTitle(&Left, Localize("Dynamic Warmup"), Ui(), GameClient(), Localize("A set of adaptive drills: click targets, flick to short-lived targets, move your tee into pads, hook the dummy into a ring, or pull the dummy out of a shrinking danger ring. Targets shrink and timers shorten as your streak grows, then relax after a miss. Bind lc_warmup to a key to start or stop it during play. Clicking still fires your weapon, so use it in warmup or on a private server."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcWarmup, Localize("Enable warmup"), &g_Config.m_LcWarmup, &Left, LazyLineSize);
	Left.HSplitTop(LazyLineSize, &Button, &Left);
	static CButtonContainer s_WarmupHostButton;
	if(DoButton_Menu(&s_WarmupHostButton, GameClient()->m_LocalServer.IsServerRunning() ? Localize("Re-host warmup map") : Localize("Host warmup map"), 0, &Button))
		GameClient()->m_Lazy.HostWarmupMap();
	static CLineInput s_WarmupMapInput(g_Config.m_LcWarmupMap, sizeof(g_Config.m_LcWarmupMap));
	DoEditBoxWithLabel(&s_WarmupMapInput, &Button, Localize("Warmup map"), "LazyWarmup", g_Config.m_LcWarmupMap, sizeof(g_Config.m_LcWarmupMap));
	LazyInfoLabel(&Left, Localize("lc_warmup_host starts a local server with this map and connects you. Put the map in data/maps or your downloaded maps folder. The drills continue to work as an overlay on any server, and map-aware mechanics can be added on top of this map."), Ui(), TextRender());
	if(g_Config.m_LcWarmup)
	{
		Left.HSplitTop(LazyLineSize, &Tabs, &Left);
		static const char *s_apWarmupDrills[] = {"Aim", "Flicks", "Movement", "Drag", "Save"};
		static CButtonContainer s_aWarmupDrillButtons[5] = {};
		const float DrillWidth = Tabs.w / 5.0f;
		for(int Drill = 0; Drill < 5; ++Drill)
		{
			CUIRect DrillTab;
			Tabs.VSplitLeft(DrillWidth, &DrillTab, &Tabs);
			const int Corners = Drill == 0 ? IGraphics::CORNER_L : Drill == 4 ? IGraphics::CORNER_R :
											  IGraphics::CORNER_NONE;
			if(DoButton_MenuTab(&s_aWarmupDrillButtons[Drill], Localize(s_apWarmupDrills[Drill]), g_Config.m_LcWarmupMode == Drill, &DrillTab, Corners, nullptr, nullptr, nullptr, nullptr, 4.0f))
				g_Config.m_LcWarmupMode = Drill;
		}
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcWarmupCycle, Localize("Cycle drills automatically"), &g_Config.m_LcWarmupCycle, &Left, LazyLineSize);
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcWarmupRadius, &g_Config.m_LcWarmupRadius, &Button, Localize("Target radius"), 12, 120, &CUi::ms_LinearScrollbarScale, 0, " units");
		Left.HSplitTop(LazyLineSize, &Button, &Left);
		Ui()->DoScrollbarOption(&g_Config.m_LcWarmupLifetime, &g_Config.m_LcWarmupLifetime, &Button, Localize("Target lifetime"), 400, 5000, &CUi::ms_LinearScrollbarScale, 0, " ms");
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcWarmupMoving, Localize("Moving aim/flick targets"), &g_Config.m_LcWarmupMoving, &Left, LazyLineSize);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcWarmupAdaptive, Localize("Adaptive difficulty"), &g_Config.m_LcWarmupAdaptive, &Left, LazyLineSize);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcWarmupStats, Localize("Show drill stats"), &g_Config.m_LcWarmupStats, &Left, LazyLineSize);
		static CButtonContainer s_WarmupColorReset;
		DoLine_ColorPicker(&s_WarmupColorReset, LazyLineSize, 14.0f, 0.0f, &Left, Localize("Target color"), &g_Config.m_LcWarmupColor, color_cast<ColorRGBA>(ColorHSLA(0x4FC3F7FF, true)), true, nullptr, true);
		LazyInfoLabel(&Left, Localize("Drag and Save need a connected dummy. The dummy is whichever local tee you are not controlling."), Ui(), TextRender());
	}
	static CButtonContainer s_WarmupReaderButton, s_WarmupClearButton;
	DoLine_KeyReader(Left, s_WarmupReaderButton, s_WarmupClearButton, Localize("Warmup toggle key"), "lc_warmup");

	// ---------------------------------------------------------------- Right column
	LazySectionTitle(&Right, Localize("Antiping"), Ui(), GameClient(), g_Config.m_LcAntipingMode == 2 ? Localize("Turns antiping on when ping is at or above this value, and off when it is below.") : nullptr);

	Right.HSplitTop(LazyLineSize, &Tabs, &Right);
	static const char *s_apAntipingModes[] = {"Off", "On", "Auto"};
	static CButtonContainer s_aAntipingModeButtons[3] = {};
	const float AntipingModeWidth = Tabs.w / 3.0f;
	for(int Mode = 0; Mode < 3; ++Mode)
	{
		CUIRect Tab;
		Tabs.VSplitLeft(AntipingModeWidth, &Tab, &Tabs);
		const int Corners = Mode == 0 ? IGraphics::CORNER_L : Mode == 2 ? IGraphics::CORNER_R :
										  IGraphics::CORNER_NONE;
		if(DoButton_MenuTab(&s_aAntipingModeButtons[Mode], Localize(s_apAntipingModes[Mode]), g_Config.m_LcAntipingMode == Mode, &Tab, Corners, nullptr, nullptr, nullptr, nullptr, 4.0f))
			g_Config.m_LcAntipingMode = Mode;
	}

	if(g_Config.m_LcAntipingMode == 2)
	{
		Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
		Right.HSplitTop(LazyLineSize, &Button, &Right);
		CUIRect Label, EditBox;
		Button.VSplitLeft(130.0f, &Label, &Button);
		Button.VSplitLeft(80.0f, &EditBox, nullptr);
		Ui()->DoLabel(&Label, Localize("Ping threshold"), 14.0f, TEXTALIGN_ML);

		static CLineInputNumber s_AntipingPing(60);
		if(!s_AntipingPing.IsActive() && s_AntipingPing.GetInteger() != g_Config.m_LcAntipingAutoPing)
			s_AntipingPing.SetInteger(g_Config.m_LcAntipingAutoPing);
		Ui()->DoEditBox(&s_AntipingPing, &EditBox, 12.0f);
		if(!s_AntipingPing.IsEmpty())
		{
			const int Value = std::clamp(s_AntipingPing.GetInteger(), 1, 1000);
			if(Value != g_Config.m_LcAntipingAutoPing)
				g_Config.m_LcAntipingAutoPing = Value;
		}
	}
	else if(g_Config.m_LcAntipingMode == 0)
	{
		LazyInfoLabel(&Right, Localize("Antiping is turned off."), Ui(), TextRender());
	}
	else
	{
		LazyInfoLabel(&Right, Localize("Antiping is always on."), Ui(), TextRender());
	}

	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	DoButton_CheckBoxWithInfo(&g_Config.m_LcAutoMargin, Localize("Automatic prediction margin"), &g_Config.m_LcAutoMargin, &Right, LazyLineSize, Localize("Raises the prediction margin when ping or jitter gets high."));

	Right.HSplitTop(LazyMargin * 1.5f, nullptr, &Right);
	LazySectionTitle(&Right, Localize("Snap Tap"), Ui(), GameClient(), Localize("When both direction keys are held, the last pressed one wins. Taps shorter than a game tick are kept, so they are no longer lost between ticks."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcSnapTap, Localize("Enable snap tap"), &g_Config.m_LcSnapTap, &Right, LazyLineSize);
	if(g_Config.m_LcSnapTap)
	{
		Right.HSplitTop(LazyLineSize, &Button, &Right);
		Ui()->DoScrollbarOption(&g_Config.m_LcSnapTapDelay, &g_Config.m_LcSnapTapDelay, &Button, Localize("Switch delay"), 0, 200, &CUi::ms_LinearScrollbarScale, 0, "ms");
	}

	Right.HSplitTop(LazyMargin * 1.5f, nullptr, &Right);
	LazySectionTitle(&Right, Localize("Aspect Ratio"), Ui(), GameClient(), Localize("Stretches the game to fill the window at the chosen ratio. Reverts after 5 seconds unless confirmed."));
	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);

	static CLineInputNumber s_AspectWidth(16);
	static CLineInputNumber s_AspectHeight(9);
	static int s_LastAspectWidth = -1;
	static int s_LastAspectHeight = -1;
	if(!s_AspectWidth.IsActive() && !s_AspectHeight.IsActive() &&
		(g_Config.m_LcAspectWidth != s_LastAspectWidth || g_Config.m_LcAspectHeight != s_LastAspectHeight))
	{
		s_AspectWidth.SetInteger(g_Config.m_LcAspectWidth);
		s_AspectHeight.SetInteger(g_Config.m_LcAspectHeight);
		s_LastAspectWidth = g_Config.m_LcAspectWidth;
		s_LastAspectHeight = g_Config.m_LcAspectHeight;
	}

	Right.HSplitTop(LazyLineSize, &Button, &Right);
	CUIRect WidthLabel, WidthBox, HeightLabel, HeightBox;
	Button.VSplitLeft(55.0f, &WidthLabel, &Button);
	Button.VSplitLeft(65.0f, &WidthBox, &Button);
	Button.VSplitLeft(10.0f, nullptr, &Button);
	Button.VSplitLeft(55.0f, &HeightLabel, &Button);
	Button.VSplitLeft(65.0f, &HeightBox, &Button);
	Ui()->DoLabel(&WidthLabel, Localize("Width"), 14.0f, TEXTALIGN_ML);
	Ui()->DoLabel(&HeightLabel, Localize("Height"), 14.0f, TEXTALIGN_ML);
	Ui()->DoEditBox(&s_AspectWidth, &WidthBox, 12.0f);
	Ui()->DoEditBox(&s_AspectHeight, &HeightBox, 12.0f);

	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	CUIRect ApplyButton, OffButton;
	Right.HSplitTop(LazyLineSize * 1.5f, &ApplyButton, &Right);
	ApplyButton.VSplitMid(&ApplyButton, &OffButton, 5.0f);
	static CButtonContainer s_ApplyAspectButton, s_OffAspectButton;
	if(DoButton_Menu(&s_ApplyAspectButton, Localize("Apply"), 0, &ApplyButton))
	{
		const int W = s_AspectWidth.GetInteger();
		const int H = s_AspectHeight.GetInteger();
		if(W > 0 && H > 0)
		{
			g_Config.m_LcAspectWidth = std::clamp(W, 1, 10000);
			g_Config.m_LcAspectHeight = std::clamp(H, 1, 10000);
		}
	}
	if(DoButton_Menu(&s_OffAspectButton, Localize("Off"), 0, &OffButton))
	{
		g_Config.m_LcAspectWidth = 0;
		g_Config.m_LcAspectHeight = 0;
	}

	if(g_Config.m_LcAspectWidth > 0 && g_Config.m_LcAspectHeight > 0)
	{
		const int Gcd = std::gcd(g_Config.m_LcAspectWidth, g_Config.m_LcAspectHeight);
		char aRatio[128];
		if(Gcd > 0)
			str_format(aRatio, sizeof(aRatio), Localize("Current: %d:%d (%.3f)"), g_Config.m_LcAspectWidth / Gcd, g_Config.m_LcAspectHeight / Gcd, (float)g_Config.m_LcAspectWidth / (float)g_Config.m_LcAspectHeight);
		else
			str_format(aRatio, sizeof(aRatio), Localize("Current: %d:%d"), g_Config.m_LcAspectWidth, g_Config.m_LcAspectHeight);
		LazyInfoLabel(&Right, aRatio, Ui(), TextRender());
	}
	else
	{
		LazyInfoLabel(&Right, Localize("Off. Enter two positive numbers, for example 16 and 9."), Ui(), TextRender());
	}

	if(GameClient()->m_Lazy.AspectConfirmActive())
	{
		char aConfirm[128];
		str_format(aConfirm, sizeof(aConfirm), Localize("Keep this aspect ratio? Reverting in %d..."), GameClient()->m_Lazy.AspectSecondsLeft());
		LazyInfoLabel(&Right, aConfirm, Ui(), TextRender());
		Right.HSplitTop(LazyMarginSmall, nullptr, &Right);

		CUIRect KeepButton, RevertButton;
		Right.HSplitTop(LazyLineSize * 1.5f, &KeepButton, &Right);
		KeepButton.VSplitMid(&KeepButton, &RevertButton, 5.0f);
		static CButtonContainer s_KeepAspectButton, s_RevertAspectButton;
		if(DoButton_Menu(&s_KeepAspectButton, Localize("Keep"), 0, &KeepButton))
			GameClient()->m_Lazy.KeepAspect();
		if(DoButton_Menu(&s_RevertAspectButton, Localize("Revert"), 0, &RevertButton))
			GameClient()->m_Lazy.RevertAspect();
	}

	CUIRect ContentBottom = Left;
	ContentBottom.y = std::max(Left.y, Right.y);
	LazyEndScroll(&s_ScrollRegion, ContentBottom);
}

void CMenus::RenderSettingsLazyVisuals(CUIRect MainView)
{
	CUIRect Button;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	LazyBeginScroll(&MainView, &s_ScrollRegion, &ScrollParams);

	LazySectionTitle(&MainView, Localize("Real Hitbox"), Ui(), GameClient(), Localize("Draws a small static dot at the center of the view, which is where your active tee's hitbox is centered with the default camera. It stays smooth instead of following the tee's per-frame render position, like BestClient's real-hitbox dot."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcHitboxDot, Localize("Show real hitbox dot"), &g_Config.m_LcHitboxDot, &MainView, LazyLineSize);
	if(g_Config.m_LcHitboxDot)
	{
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcHitboxDotSize, &g_Config.m_LcHitboxDotSize, &Button, Localize("Dot radius"), 1, 6, &CUi::ms_LinearScrollbarScale, 0, " units");
		static CButtonContainer s_HitboxColorReset;
		DoLine_ColorPicker(&s_HitboxColorReset, LazyLineSize, 14.0f, 0.0f, &MainView, Localize("Real hitbox color"), &g_Config.m_LcHitboxColor, color_cast<ColorRGBA>(ColorHSLA(0xFFFFFFFF, true)), true, nullptr, true);
	}

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Client Logos"), Ui(), GameClient(), Localize("Shows a small logo before player names. LazyClient also tags its own skin so compatible clients can show it. The BestClient public list is fetched over the network to show its logo; disable it to stay fully local."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcClientLogos, Localize("Show client logos"), &g_Config.m_LcClientLogos, &MainView, LazyLineSize);
	if(g_Config.m_LcClientLogos)
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcBestClientPublicList, Localize("Use BestClient public list (network)"), &g_Config.m_LcBestClientPublicList, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Chat"), Ui(), GameClient(), Localize("Sets how opaque chat messages are. The chat input stays fully visible while you type. Fading messages still fade out normally from the selected opacity."));
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcChatOpacity, &g_Config.m_LcChatOpacity, &Button, Localize("Message opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Scoreboard"), Ui());
	DoButton_CheckBoxWithInfo(&g_Config.m_LcFriendHeartScoreboard, Localize("Friend heart"), &g_Config.m_LcFriendHeartScoreboard, &MainView, LazyLineSize, Localize("Shows a heart before friends in the scoreboard."));

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Votes"), Ui(), GameClient(), Localize("Match the required yes percentage to the server's sv_vote_yes_percentage setting. The vote list shows the remaining yes votes."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcBetterVotes, Localize("Better vote display"), &g_Config.m_LcBetterVotes, &MainView, LazyLineSize);
	if(g_Config.m_LcBetterVotes)
	{
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcVotePassPercentage, &g_Config.m_LcVotePassPercentage, &Button, Localize("Required yes percentage"), 1, 99, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
	else
	{
		LazyInfoLabel(&MainView, Localize("Vote percentages, the pass threshold and remaining yes votes are hidden."), Ui(), TextRender());
	}

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Swap Requests"), Ui(), GameClient(), Localize("Shows a 30 second countdown while a /swap request is pending. Multiple requests are stacked; finished, canceled and timed out requests disappear automatically."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcSwapTimer, Localize("Show swap request timers"), &g_Config.m_LcSwapTimer, &MainView, LazyLineSize);
	if(g_Config.m_LcSwapTimer)
	{
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		static CUi::SDropDownState s_SwapTimerModeDropDownState;
		static CScrollRegion s_SwapTimerModeDropDownScrollRegion;
		s_SwapTimerModeDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_SwapTimerModeDropDownScrollRegion;
		const char *apSwapTimerModes[] = {Localize("All players"), Localize("My team"), Localize("Only mine")};
		const int NewSwapTimerMode = Ui()->DoDropDown(&Button, std::clamp(g_Config.m_LcSwapTimerMode, 0, 2), apSwapTimerModes, 3, s_SwapTimerModeDropDownState);
		if(NewSwapTimerMode != g_Config.m_LcSwapTimerMode)
			g_Config.m_LcSwapTimerMode = NewSwapTimerMode;
	}
	else
	{
		LazyInfoLabel(&MainView, Localize("Swap request countdowns are hidden."), Ui(), TextRender());
	}

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	const char *pZeroGravInfo = nullptr;
	if(g_Config.m_LcZeroGravPredict)
	{
		pZeroGravInfo = g_Config.m_LcZeroGravMode == 0 ?
					Localize("The predictor is always on. It warns only while holding the opposite key against a wall hook and staying inside the hold area for two seconds. The warning stays visible for 0.2 s after the current prediction disappears. The anti-speedrun guard hides it while you move faster than the speed threshold. Works for your tee, a followed player, and the tee nearest the camera in freeview.") :
					Localize("The bound key only turns the predictor on and off. When it is on, the hold-area, anti-speedrun, warning time and display rules are exactly the same as Prediction mode. The predictor starts off when Forced is selected.");
	}
	LazySectionTitle(&MainView, Localize("Hooked Freeze Predictor"), Ui(), GameClient(), pZeroGravInfo);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcZeroGravPredict, Localize("Predict freeze tiles"), &g_Config.m_LcZeroGravPredict, &MainView, LazyLineSize);
	if(g_Config.m_LcZeroGravPredict)
	{
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		static CUi::SDropDownState s_ZeroGravModeDropDownState;
		static CScrollRegion s_ZeroGravModeDropDownScrollRegion;
		s_ZeroGravModeDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_ZeroGravModeDropDownScrollRegion;
		const char *apZeroGravModes[] = {Localize("Prediction"), Localize("Forced")};
		const int NewZeroGravMode = Ui()->DoDropDown(&Button, g_Config.m_LcZeroGravMode, apZeroGravModes, 2, s_ZeroGravModeDropDownState);
		if(NewZeroGravMode != g_Config.m_LcZeroGravMode)
			g_Config.m_LcZeroGravMode = NewZeroGravMode;

		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravStartDelay, &g_Config.m_LcZeroGravStartDelay, &Button, Localize("Start delay"), 0, 5, &CUi::ms_LinearScrollbarScale, 0, "s");

		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravPredictTime, &g_Config.m_LcZeroGravPredictTime, &Button, Localize("Warning time"), 1, 10, &CUi::ms_LinearScrollbarScale, 0, "s");

		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravHoldTiles, &g_Config.m_LcZeroGravHoldTiles, &Button, Localize("Hold area radius"), 1, 16, &CUi::ms_LinearScrollbarScale, 0, " tiles");

		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcZeroGravSpeedrunGuard, Localize("Anti-speedrun guard"), &g_Config.m_LcZeroGravSpeedrunGuard, &MainView, LazyLineSize);
		if(g_Config.m_LcZeroGravSpeedrunGuard)
		{
			MainView.HSplitTop(LazyLineSize, &Button, &MainView);
			Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravSpeedrunSpeed, &g_Config.m_LcZeroGravSpeedrunSpeed, &Button, Localize("Speedrun guard speed"), 5, 60, &CUi::ms_LinearScrollbarScale, 0, " tiles/s");
		}

		if(g_Config.m_LcZeroGravMode != 0)
		{
			MainView.HSplitTop(LazyLineSize, &Button, &MainView);
			static CButtonContainer s_BindForcedKeyButton, s_ClearForcedKeyButton;
			if(LazyKeyBindRow(Ui(), GameClient(), &Button, Localize("Forced mode key"), g_Config.m_LcZeroGravForcedKey, sizeof(g_Config.m_LcZeroGravForcedKey), &s_BindForcedKeyButton, &s_ClearForcedKeyButton))
				GameClient()->m_Lazy.BindZeroGravKey();
		}

		MainView.HSplitTop(LazyMargin, nullptr, &MainView);
		LazySectionTitle(&MainView, Localize("Warning Appearance"), Ui(), GameClient(), Localize("Move and stretch the warning independently on each axis. Offsets are in pixels; scale changes how many screen pixels one overlay pixel uses."));
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravOffsetX, &g_Config.m_LcZeroGravOffsetX, &Button, Localize("Horizontal offset"), -300, 300, &CUi::ms_LinearScrollbarScale, 0, " px");
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravOffsetY, &g_Config.m_LcZeroGravOffsetY, &Button, Localize("Vertical offset"), -200, 200, &CUi::ms_LinearScrollbarScale, 0, " px");
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravScaleX, &g_Config.m_LcZeroGravScaleX, &Button, Localize("Horizontal scale"), 50, 300, &CUi::ms_LinearScrollbarScale, 0, "%");
		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_LcZeroGravScaleY, &g_Config.m_LcZeroGravScaleY, &Button, Localize("Vertical scale"), 50, 300, &CUi::ms_LinearScrollbarScale, 0, "%");

		MainView.HSplitTop(LazyLineSize, &Button, &MainView);
		static CLineInput s_ZeroGravTextInput(g_Config.m_LcZeroGravText, sizeof(g_Config.m_LcZeroGravText));
		DoEditBoxWithLabel(&s_ZeroGravTextInput, &Button, Localize("Custom warning text"), Localize("Freeze in"), g_Config.m_LcZeroGravText, sizeof(g_Config.m_LcZeroGravText));

		static CButtonContainer s_ZeroGravTextColorReset, s_ZeroGravBgColorReset;
		DoLine_ColorPicker(&s_ZeroGravTextColorReset, LazyLineSize, 14.0f, 0.0f, &MainView, Localize("Warning text color"), &g_Config.m_LcZeroGravTextColor, color_cast<ColorRGBA>(ColorHSLA(0x0EFFF0, false)), true, nullptr, false);
		DoLine_ColorPicker(&s_ZeroGravBgColorReset, LazyLineSize, 14.0f, 0.0f, &MainView, Localize("Warning background color"), &g_Config.m_LcZeroGravBgColor, color_cast<ColorRGBA>(ColorHSLA(0xDB01E54A, true)), true, nullptr, true);
	}
	else
	{
		LazyInfoLabel(&MainView, Localize("No hooked freeze warning is shown."), Ui(), TextRender());
	}

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("ALED Predictor"), Ui(), GameClient(), Localize("ALED lets a thrown tee pass through a one-tile freeze wall and be unfrozen by a hammer hit right after it leaves the freeze. The green ghost marks where it becomes hittable and the orange ghost marks the last point still inside the other tee's hammer range."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcAledPredictor, Localize("Show ALED windows"), &g_Config.m_LcAledPredictor, &MainView, LazyLineSize);
	if(!g_Config.m_LcAledPredictor)
		LazyInfoLabel(&MainView, Localize("ALED ghosts and hammer windows are hidden."), Ui(), TextRender());

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Telemetry"), Ui(), GameClient(), Localize("Choose which values the overlay shows. The overlay is local-only in the top-right. Packet loss is estimated from missing vital network chunks and resend requests over the last few seconds."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetry, Localize("Show telemetry overlay"), &g_Config.m_LcTelemetry, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryFps, Localize("FPS"), &g_Config.m_LcTelemetryFps, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryFpsAvg, Localize("Average FPS"), &g_Config.m_LcTelemetryFpsAvg, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryFps1Pct, Localize("1% low FPS"), &g_Config.m_LcTelemetryFps1Pct, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryFps01Pct, Localize("0.1% low FPS"), &g_Config.m_LcTelemetryFps01Pct, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryFrametime, Localize("Frame time"), &g_Config.m_LcTelemetryFrametime, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryPing, Localize("Ping"), &g_Config.m_LcTelemetryPing, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryJitter, Localize("Ping jitter"), &g_Config.m_LcTelemetryJitter, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryLoss, Localize("Packet loss"), &g_Config.m_LcTelemetryLoss, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetryPrediction, Localize("Prediction time"), &g_Config.m_LcTelemetryPrediction, &MainView, LazyLineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcTelemetrySnaps, Localize("Snapshots per second"), &g_Config.m_LcTelemetrySnaps, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyMargin, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Telemetry Appearance"), Ui());
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcTelemetryOffsetX, &g_Config.m_LcTelemetryOffsetX, &Button, Localize("Horizontal offset"), -300, 300, &CUi::ms_LinearScrollbarScale, 0, " px");
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcTelemetryOffsetY, &g_Config.m_LcTelemetryOffsetY, &Button, Localize("Vertical offset"), -200, 200, &CUi::ms_LinearScrollbarScale, 0, " px");
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcTelemetryScaleX, &g_Config.m_LcTelemetryScaleX, &Button, Localize("Horizontal scale"), 50, 300, &CUi::ms_LinearScrollbarScale, 0, "%");
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcTelemetryScaleY, &g_Config.m_LcTelemetryScaleY, &Button, Localize("Vertical scale"), 50, 300, &CUi::ms_LinearScrollbarScale, 0, "%");

	static CButtonContainer s_TelemetryTextColorReset, s_TelemetryBgColorReset;
	DoLine_ColorPicker(&s_TelemetryTextColorReset, LazyLineSize, 14.0f, 0.0f, &MainView, Localize("Telemetry text color"), &g_Config.m_LcTelemetryTextColor, color_cast<ColorRGBA>(ColorHSLA(0x95FFF2, false)), true, nullptr, false);
	DoLine_ColorPicker(&s_TelemetryBgColorReset, LazyLineSize, 14.0f, 0.0f, &MainView, Localize("Telemetry background color"), &g_Config.m_LcTelemetryBgColor, color_cast<ColorRGBA>(ColorHSLA(0xB89C550B, true)), true, nullptr, true);

	LazyEndScroll(&s_ScrollRegion, MainView);
}

struct SPasswordPopupContext
{
	CMenus *m_pMenus = nullptr;
	int m_Selected = -1;
	bool m_Reveal = false;
	char m_aServer[64] = {};
	char m_aUsername[96] = {};
	char m_aPassword[128] = {};
	char m_aCommand[160] = {};
	CLineInput m_ServerInput;
	CLineInput m_UsernameInput;
	CLineInput m_PasswordInput;
	CLineInput m_CommandInput;

	void LoadEntry(const CLazyClient::SPasswordEntry &Entry)
	{
		char aTemp[160];
		str_copy(aTemp, Entry.m_aServer, sizeof(aTemp));
		m_ServerInput.SetBuffer(m_aServer, sizeof(m_aServer));
		m_ServerInput.Set(aTemp);
		str_copy(aTemp, Entry.m_aUsername, sizeof(aTemp));
		m_UsernameInput.SetBuffer(m_aUsername, sizeof(m_aUsername));
		m_UsernameInput.Set(aTemp);
		str_copy(aTemp, Entry.m_aPassword, sizeof(aTemp));
		m_PasswordInput.SetBuffer(m_aPassword, sizeof(m_aPassword));
		m_PasswordInput.Set(aTemp);
		str_copy(aTemp, Entry.m_aCommand, sizeof(aTemp));
		m_CommandInput.SetBuffer(m_aCommand, sizeof(m_aCommand));
		m_CommandInput.Set(aTemp);
	}
};

CUi::EPopupMenuFunctionResult CMenus::PopupAutoPassword(void *pContext, CUIRect View, bool Active)
{
	SPasswordPopupContext *pCtx = (SPasswordPopupContext *)pContext;
	CMenus *pMenus = pCtx->m_pMenus;
	CLazyClient &Lazy = pMenus->GameClient()->m_Lazy;
	const std::vector<CLazyClient::SPasswordEntry> &vEntries = Lazy.PasswordEntries();
	if(pCtx->m_Selected >= (int)vEntries.size())
		pCtx->m_Selected = (int)vEntries.size() - 1;

	CUIRect Title, Info, Header, ListArea, StarRow, ButtonRow;
	View.HSplitTop(20.0f, &Title, &View);
	pMenus->Ui()->DoLabel(&Title, Localize("Auto password"), 16.0f, TEXTALIGN_ML);

	View.HSplitTop(16.0f, &Info, &View);
	pMenus->TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.6f);
	pMenus->Ui()->DoLabel(&Info, Localize("Matches the server name or address, then sends the command. Changes are saved automatically."), 11.0f, TEXTALIGN_ML);
	pMenus->TextRender()->TextColor(pMenus->TextRender()->DefaultTextColor());

	View.HSplitTop(6.0f, nullptr, &View);
	View.HSplitTop(15.0f, &Header, &View);
	{
		CUIRect ColServer, ColUsername, ColPassword;
		Header.VSplitLeft(Header.w * 0.38f, &ColServer, &Header);
		Header.VSplitLeft(Header.w * 0.42f, &ColUsername, &ColPassword);
		pMenus->TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.65f);
		pMenus->Ui()->DoLabel(&ColServer, Localize("Server"), 11.0f, TEXTALIGN_ML);
		pMenus->Ui()->DoLabel(&ColUsername, Localize("Username"), 11.0f, TEXTALIGN_ML);
		pMenus->Ui()->DoLabel(&ColPassword, Localize("Password"), 11.0f, TEXTALIGN_ML);
		pMenus->TextRender()->TextColor(pMenus->TextRender()->DefaultTextColor());
	}

	View.HSplitTop(170.0f, &ListArea, &View);
	static CScrollRegion s_ListScroll;
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = 30.0f;
	ScrollParams.m_ForceShowScrollbar = true;
	ScrollParams.m_ScrollbarMargin = 4.0f;
	LazyBeginScroll(&ListArea, &s_ListScroll, &ScrollParams);

	CUIRect Inner = ListArea;
	if(vEntries.empty())
	{
		CUIRect Empty;
		Inner.HSplitTop(20.0f, &Empty, &Inner);
		pMenus->TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.55f);
		pMenus->Ui()->DoLabel(&Empty, Localize("No servers yet. Press Add to create one."), 12.0f, TEXTALIGN_ML);
		pMenus->TextRender()->TextColor(pMenus->TextRender()->DefaultTextColor());
	}

	const int NumEntries = (int)vEntries.size();
	for(int i = 0; i < NumEntries; i++)
	{
		const CLazyClient::SPasswordEntry &Entry = vEntries[i];
		CUIRect Row;
		Inner.HSplitTop(19.0f, &Row, &Inner);
		s_ListScroll.AddRect(Row);

		const bool Clicked = pMenus->Ui()->DoButtonLogic(&Entry, 0, &Row, BUTTONFLAG_LEFT);
		const bool Hovered = pMenus->Ui()->HotItem() == &Entry;
		if(i == pCtx->m_Selected)
			Row.Draw(ColorRGBA(0.36f, 0.55f, 0.88f, 0.35f), IGraphics::CORNER_ALL, 2.0f);
		else if(Hovered)
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f), IGraphics::CORNER_ALL, 2.0f);

		if(Clicked)
		{
			pCtx->m_Selected = i;
			pCtx->LoadEntry(Entry);
		}

		CUIRect ColServer, ColUsername, ColPassword;
		Row.VSplitLeft(Row.w * 0.38f, &ColServer, &Row);
		Row.VSplitLeft(Row.w * 0.42f, &ColUsername, &ColPassword);
		ColServer.HMargin(1.0f, &ColServer);
		ColUsername.HMargin(1.0f, &ColUsername);
		ColPassword.HMargin(1.0f, &ColPassword);
		pMenus->Ui()->DoLabel(&ColServer, Entry.m_aServer[0] != '\0' ? Entry.m_aServer : Localize("(no server)"), 11.0f, TEXTALIGN_ML);
		pMenus->Ui()->DoLabel(&ColUsername, Entry.m_aUsername[0] != '\0' ? Entry.m_aUsername : Localize("(none)"), 11.0f, TEXTALIGN_ML);
		pMenus->Ui()->DoLabel(&ColPassword, pCtx->m_Reveal ? Entry.m_aPassword : "********", 11.0f, TEXTALIGN_ML);
	}

	CUIRect ContentBottom = Inner;
	LazyEndScroll(&s_ListScroll, ContentBottom);

	View.HSplitTop(4.0f, nullptr, &View);
	View.HSplitTop(26.0f, &StarRow, &View);
	{
		CUIRect StarButton = StarRow;
		StarButton.w = std::min(240.0f, StarRow.w);
		StarButton.x = StarRow.x + (StarRow.w - StarButton.w) / 2.0f;
		static CButtonContainer s_RevealButton;
		if(pMenus->DoButton_Menu(&s_RevealButton, pCtx->m_Reveal ? Localize("★ Hide passwords") : Localize("☆ Show passwords"), 0, &StarButton))
			pCtx->m_Reveal = !pCtx->m_Reveal;
	}

	View.HSplitTop(6.0f, nullptr, &View);
	View.HSplitBottom(24.0f, &View, &ButtonRow);
	View.HSplitBottom(6.0f, &View, nullptr);

	CUIRect AddButton, RemoveButton, LoginButton;
	ButtonRow.VSplitLeft(ButtonRow.w / 3.0f - 3.0f, &AddButton, &ButtonRow);
	ButtonRow.VSplitLeft(6.0f, nullptr, &ButtonRow);
	ButtonRow.VSplitLeft(ButtonRow.w / 2.0f - 3.0f, &RemoveButton, &ButtonRow);
	ButtonRow.VSplitLeft(6.0f, nullptr, &ButtonRow);
	LoginButton = ButtonRow;

	static CButtonContainer s_AddButton, s_RemoveButton, s_LoginButton;
	const bool HasSelection = pCtx->m_Selected >= 0 && pCtx->m_Selected < NumEntries;
	if(pMenus->DoButton_Menu(&s_AddButton, Localize("Add"), 0, &AddButton))
	{
		Lazy.AddPasswordEntry();
		pCtx->m_Selected = (int)Lazy.PasswordEntries().size() - 1;
		pCtx->LoadEntry(Lazy.PasswordEntries()[pCtx->m_Selected]);
	}
	if(pMenus->DoButton_Menu(&s_RemoveButton, Localize("Remove"), HasSelection ? 0 : 1, &RemoveButton) && HasSelection)
	{
		Lazy.RemovePasswordEntry(pCtx->m_Selected);
		pCtx->m_Selected = std::min(pCtx->m_Selected, (int)Lazy.PasswordEntries().size() - 1);
		if(pCtx->m_Selected >= 0)
			pCtx->LoadEntry(Lazy.PasswordEntries()[pCtx->m_Selected]);
	}
	if(pMenus->DoButton_Menu(&s_LoginButton, Localize("Log in now"), 0, &LoginButton))
		Lazy.SendAutoPasswordNow();

	if(pCtx->m_Selected >= 0 && pCtx->m_Selected < (int)Lazy.PasswordEntries().size())
	{
		CUIRect Row;
		bool Changed = false;
		const float RowHeight = 23.0f;
		View.HSplitTop(RowHeight, &Row, &View);
		Changed |= pMenus->DoEditBoxWithLabel(&pCtx->m_ServerInput, &Row, Localize("Server name or address"), "kog", pCtx->m_aServer, sizeof(pCtx->m_aServer));
		View.HSplitTop(3.0f, nullptr, &View);
		View.HSplitTop(RowHeight, &Row, &View);
		Changed |= pMenus->DoEditBoxWithLabel(&pCtx->m_UsernameInput, &Row, Localize("Username (optional)"), "account name", pCtx->m_aUsername, sizeof(pCtx->m_aUsername));
		View.HSplitTop(3.0f, nullptr, &View);
		View.HSplitTop(RowHeight, &Row, &View);
		pCtx->m_PasswordInput.SetHidden(!pCtx->m_Reveal);
		Changed |= pMenus->DoEditBoxWithLabel(&pCtx->m_PasswordInput, &Row, Localize("Password or token"), "secret", pCtx->m_aPassword, sizeof(pCtx->m_aPassword));
		View.HSplitTop(3.0f, nullptr, &View);
		View.HSplitTop(RowHeight, &Row, &View);
		Changed |= pMenus->DoEditBoxWithLabel(&pCtx->m_CommandInput, &Row, Localize("Login command"), "/login %u %p", pCtx->m_aCommand, sizeof(pCtx->m_aCommand));
		if(Changed)
		{
			CLazyClient::SPasswordEntry Entry;
			str_copy(Entry.m_aServer, pCtx->m_aServer, sizeof(Entry.m_aServer));
			str_copy(Entry.m_aUsername, pCtx->m_aUsername, sizeof(Entry.m_aUsername));
			str_copy(Entry.m_aPassword, pCtx->m_aPassword, sizeof(Entry.m_aPassword));
			str_copy(Entry.m_aCommand, pCtx->m_aCommand, sizeof(Entry.m_aCommand));
			Lazy.UpdatePasswordEntry(pCtx->m_Selected, Entry);
		}
	}

	return CUi::POPUP_KEEP_OPEN;
}

void CMenus::RenderSettingsLazyChatTriggers(CUIRect MainView)
{
	CUIRect Button;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	LazyBeginScroll(&MainView, &s_ScrollRegion, &ScrollParams);

	LazySectionTitle(&MainView, Localize("Team Invites"), Ui(), GameClient(), Localize("When a player whispers !invite, the client checks lazy_invites.txt next to settings_lazy.cfg: approve invites them automatically, ask shows a chat notice, deny ignores them. Players not in the file are treated as ask and added to it. Console: lc_invite_approve <name>, lc_invite_ask <name>, lc_invite_deny <name>."));
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_LcInviteManager, Localize("Handle !invite whispers"), &g_Config.m_LcInviteManager, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	static CButtonContainer s_OpenInviteListButton;
	MainView.HSplitTop(LazyLineSize * 1.5f, &Button, &MainView);
	if(DoButton_Menu(&s_OpenInviteListButton, Localize("Open invite list"), 0, &Button))
		LazyOpenSaveFile(Client(), Storage(), CLazyClient::INVITES_FILE, LAZY_INVITES_HEADER);

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Team Save / Load"), Ui(), GameClient(), Localize("Type /st (or /saveteam) to remember your current team number and every player in it. Type /lt (or /loadteam) to join that team again and invite the saved players. The team number and player list are kept in memory only and are never written to disk. If you are in a team or playing when you load, the client asks in chat: type yes to kill and load, or no to cancel. Joining still follows the server rules, so a locked team needs an invite first."));
	LazyInfoLabel(&MainView, Localize("Use /st to save and /lt to load. Stored in memory only."), Ui(), TextRender());

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Auto GG"), Ui(), GameClient(), Localize("Sends a message when your own race time is received, which happens only after your whole team finishes. Crossing the finish line early does not trigger it. Choose team or all chat and edit the message below. The message is sent once per finished run."));
	static CButtonContainer s_AutoGGCheckbox;
	DoButton_CheckBoxAutoVMarginAndSet(&s_AutoGGCheckbox, Localize("Send GG after the team finishes"), &g_Config.m_LcAutoGG, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	static CButtonContainer s_AutoGGChatButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	if(DoButton_Menu(&s_AutoGGChatButton, g_Config.m_LcAutoGGChat ? Localize("Chat: all") : Localize("Chat: team"), 0, &Button))
		g_Config.m_LcAutoGGChat = g_Config.m_LcAutoGGChat ? 0 : 1;

	static CLineInput s_AutoGGMessageInput(g_Config.m_LcAutoGGMessage, sizeof(g_Config.m_LcAutoGGMessage));
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	DoEditBoxWithLabel(&s_AutoGGMessageInput, &Button, Localize("Message"), Localize("gg"), g_Config.m_LcAutoGGMessage, sizeof(g_Config.m_LcAutoGGMessage));

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Whisper Reply"), Ui(), GameClient(), Localize("Type /r <message> in chat to answer the last player who whispered you with /w automatically. The reply is sent as a whisper, so you do not have to type the name again."));
	LazyInfoLabel(&MainView, Localize("Type /r <message> to reply to the last whisper."), Ui(), TextRender());

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Auto Greeting"), Ui(), GameClient(), Localize("Replies once when another player greets you by name (for example \"hi DASI\") or whispers a greeting to you. Plain public greetings that do not mention your name are ignored. The reply can stay in the same chat, mention the player, or be sent as a whisper. Messages are separated by | and one is picked at random. Each player can only get one reply per minute."));
	static CButtonContainer s_AutoHiCheckbox;
	DoButton_CheckBoxAutoVMarginAndSet(&s_AutoHiCheckbox, Localize("Reply to greetings"), &g_Config.m_LcAutoHi, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	static CButtonContainer s_AutoHiModeButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	const char *pAutoHiMode;
	switch(g_Config.m_LcAutoHiMode)
	{
	case 1: pAutoHiMode = Localize("Mode: reply + mention"); break;
	case 2: pAutoHiMode = Localize("Mode: whisper"); break;
	default: pAutoHiMode = Localize("Mode: reply"); break;
	}
	if(DoButton_Menu(&s_AutoHiModeButton, pAutoHiMode, 0, &Button))
		g_Config.m_LcAutoHiMode = (g_Config.m_LcAutoHiMode + 1) % 3;

	static CLineInput s_AutoHiMessagesInput(g_Config.m_LcAutoHiMessages, sizeof(g_Config.m_LcAutoHiMessages));
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	DoEditBoxWithLabel(&s_AutoHiMessagesInput, &Button, Localize("Replies (separated by |)"), Localize("hi|hello|hey"), g_Config.m_LcAutoHiMessages, sizeof(g_Config.m_LcAutoHiMessages));

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Auto Password"), Ui(), GameClient(), Localize("Stores one login per server in lazy_passwords.txt, next to settings_lazy.cfg. When you join a server whose name or address contains the stored server text, the client sends the login command once. If the server says you are already logged in, nothing is sent. Use %u for the username and %p for the password in the command. Open the table with the Auto password button; passwords are hidden until you click the star in the middle of the window."));
	static CButtonContainer s_AutoPasswordCheckbox, s_OpenPasswordButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	DoButton_CheckBoxAutoVMarginAndSet(&s_AutoPasswordCheckbox, Localize("Log in automatically"), &g_Config.m_LcAutoPassword, &Button, LazyLineSize);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcAutoPasswordDelay, &g_Config.m_LcAutoPasswordDelay, &Button, Localize("Login delay"), 0, 60, &CUi::ms_LinearScrollbarScale, 0, " s");

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize * 1.5f, &Button, &MainView);
	if(DoButton_Menu(&s_OpenPasswordButton, Localize("Auto password"), 0, &Button))
	{
		static SPopupMenuId s_PasswordPopupId;
		static SPasswordPopupContext s_PasswordPopupContext;
		if(Ui()->IsPopupOpen(&s_PasswordPopupId))
		{
			Ui()->ClosePopupMenu(&s_PasswordPopupId);
		}
		else
		{
			GameClient()->m_Lazy.ReloadPasswords(true);
			s_PasswordPopupContext.m_pMenus = this;
			s_PasswordPopupContext.m_Selected = GameClient()->m_Lazy.PasswordEntries().empty() ? -1 : 0;
			s_PasswordPopupContext.m_Reveal = false;
			if(s_PasswordPopupContext.m_Selected >= 0)
				s_PasswordPopupContext.LoadEntry(GameClient()->m_Lazy.PasswordEntries()[0]);
			const CUIRect *pScreen = Ui()->Screen();
			const float Width = std::min(620.0f, pScreen->w - 20.0f);
			const float Height = std::min(470.0f, pScreen->h - 20.0f);
			Ui()->DoPopupMenu(&s_PasswordPopupId, (pScreen->w - Width) / 2.0f, (pScreen->h - Height) / 2.0f, Width, Height, &s_PasswordPopupContext, PopupAutoPassword);
		}
	}
	LazyInfoLabel(&MainView, Localize("Credentials are stored separately in lazy_passwords.txt with owner-only permissions."), Ui(), TextRender());

	LazyEndScroll(&s_ScrollRegion, MainView);
}

void CMenus::RenderSettingsLazyMiscellaneous(CUIRect MainView)
{
	CUIRect Button;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	LazyBeginScroll(&MainView, &s_ScrollRegion, &ScrollParams);

	LazySectionTitle(&MainView, Localize("HUD Editor"), Ui(), GameClient(), Localize("Move and hide HUD elements without editing sliders. Open the editor in-game, drag a module with the left mouse button, right-click it for offsets and colors, Shift+left-click to hide or show it, and right-click empty space to save or discard. The existing per-overlay offset and scale sliders keep working underneath."));
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);

	static CButtonContainer s_OpenHudEditorButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	if(DoButton_Menu(&s_OpenHudEditorButton, Localize("Open GUI editor"), 0, &Button))
		GameClient()->m_Lazy.OpenHudEditor();
	LazyInfoLabel(&MainView, Localize("The editor can also be toggled with lc_hud_editor and reset with lc_hud_reset."), Ui(), TextRender());

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Better Zooming"), Ui(), GameClient(), Localize("lc_zoom_in and lc_zoom_out change the zoom by the configured number of levels instead of one level like +zoom/-zoom. A step of 3 takes the level from 10 to 7 while zooming out. Bind them to keys below or with the bind command; a key can only run one of the two commands."));
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);

	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcZoomStep, &g_Config.m_LcZoomStep, &Button, Localize("Zoom step"), 1, 20, &CUi::ms_LinearScrollbarScale, 0, " levels");

	static CButtonContainer s_ZoomInBindButton, s_ZoomInClearButton, s_ZoomOutBindButton, s_ZoomOutClearButton;
	auto ZoomBindRow = [this](CUIRect *pRect, bool ZoomIn) {
		if(ZoomIn)
		{
			if(LazyKeyBindRow(Ui(), GameClient(), pRect, Localize("Zoom in key"), g_Config.m_LcZoomInKey, sizeof(g_Config.m_LcZoomInKey), &s_ZoomInBindButton, &s_ZoomInClearButton))
				GameClient()->m_Lazy.BindZoomKey(true);
		}
		else
		{
			if(LazyKeyBindRow(Ui(), GameClient(), pRect, Localize("Zoom out key"), g_Config.m_LcZoomOutKey, sizeof(g_Config.m_LcZoomOutKey), &s_ZoomOutBindButton, &s_ZoomOutClearButton))
				GameClient()->m_Lazy.BindZoomKey(false);
		}
	};
	ZoomBindRow(&MainView, true);
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	ZoomBindRow(&MainView, false);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	static CButtonContainer s_ResetZoomButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	if(DoButton_Menu(&s_ResetZoomButton, Localize("Reset zoom bindings"), 0, &Button))
	{
		g_Config.m_LcZoomStep = 3;
		g_Config.m_LcZoomInKey[0] = '\0';
		g_Config.m_LcZoomOutKey[0] = '\0';
		GameClient()->m_Lazy.BindZoomKey(true);
		GameClient()->m_Lazy.BindZoomKey(false);
	}

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Auto Team Lock"), Ui(), GameClient(), Localize("Locks your team automatically a while after you join it by sending /lock, so you and your team cannot be joined by others mid-run. The locked state is remembered until you change team, leave or are removed from it, so /lock is not sent again while the team is already locked. The delay counts from the moment you join; set it long enough for your teammates to join (1-60 seconds)."));
	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);

	static CButtonContainer s_AutoTeamLockCheckbox, s_LockTeamNowButton;
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	DoButton_CheckBoxAutoVMarginAndSet(&s_AutoTeamLockCheckbox, Localize("Auto team lock"), &g_Config.m_LcAutoTeamLock, &Button, LazyLineSize);

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcAutoTeamLockDelay, &g_Config.m_LcAutoTeamLockDelay, &Button, Localize("Lock delay"), 1, 60, &CUi::ms_LinearScrollbarScale, 0, " s");

	MainView.HSplitTop(LazyMarginSmall, nullptr, &MainView);
	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	if(DoButton_Menu(&s_LockTeamNowButton, Localize("Lock team now"), 0, &Button))
		GameClient()->m_Lazy.LockTeamNow();
	LazyInfoLabel(&MainView, Localize("lc_team_lock does the same from the console or a bind."), Ui(), TextRender());

	MainView.HSplitTop(LazyMargin * 1.5f, nullptr, &MainView);
	LazySectionTitle(&MainView, Localize("Auto Kill While Frozen"), Ui(), GameClient(), Localize("Only active while you are the only player in your team, frozen, standing in a freeze tile, and not moving. Sliding, leaving the freeze tile or unfreezing restarts the timer, and the kill is sent once per freeze."));
	static CButtonContainer s_AutoKillFrozenCheckbox;
	DoButton_CheckBoxAutoVMarginAndSet(&s_AutoKillFrozenCheckbox, Localize("Kill when alone and frozen"), &g_Config.m_LcAutoKillFrozen, &MainView, LazyLineSize);

	MainView.HSplitTop(LazyLineSize, &Button, &MainView);
	Ui()->DoScrollbarOption(&g_Config.m_LcAutoKillFrozenTime, &g_Config.m_LcAutoKillFrozenTime, &Button, Localize("Kill after"), 1, 30, &CUi::ms_LinearScrollbarScale, 0, " s");

	CUIRect ContentBottom = MainView;
	LazyEndScroll(&s_ScrollRegion, ContentBottom);
}

void CMenus::RenderSettingsLazyInfo(CUIRect MainView)
{
	CUIRect Left, Right, Button, Label, A, B;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	LazyBeginScroll(&MainView, &s_ScrollRegion, &ScrollParams);

	MainView.VSplitMid(&Left, &Right, 30.0f);
	Left.VSplitLeft(5.0f, nullptr, &Left);
	Right.VSplitRight(5.0f, &Right, nullptr);

	LazySectionTitle(&Left, Localize("LazyClient"), Ui());
	Left.HSplitTop(20.0f, &Label, &Left);
	char aVersion[128];
	str_format(aVersion, sizeof(aVersion), "%s %s", CLIENT_NAME, CLIENT_RELEASE_VERSION);
	Ui()->DoLabel(&Label, aVersion, 16.0f, TEXTALIGN_ML);
	Left.HSplitTop(18.0f, &Label, &Left);
	str_format(aVersion, sizeof(aVersion), "DDNet %s", GAME_RELEASE_VERSION);
	Ui()->DoLabel(&Label, aVersion, 12.0f, TEXTALIGN_ML);
	Left.HSplitTop(18.0f, &Label, &Left);
	str_format(aVersion, sizeof(aVersion), "TClient compatibility %s", TCLIENT_VERSION);
	Ui()->DoLabel(&Label, aVersion, 12.0f, TEXTALIGN_ML);
	if(GIT_SHORTREV_HASH != nullptr && GIT_SHORTREV_HASH[0] != '\0')
	{
		Left.HSplitTop(18.0f, &Label, &Left);
		str_format(aVersion, sizeof(aVersion), "Build %s", GIT_SHORTREV_HASH);
		Ui()->DoLabel(&Label, aVersion, 12.0f, TEXTALIGN_ML);
	}

	Left.HSplitTop(LazyMargin * 1.5f, nullptr, &Left);
	LazyInfoLabel(&Left, Localize("A gores-focused DDNet/TClient fork. Local-first, fair-play, and built for the grind."), Ui(), TextRender());
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	LazyInfoLabel(&Left, Localize("Not affiliated with DDNet, TClient, or King of Gores."), Ui(), TextRender());

	Left.HSplitTop(LazyMargin * 1.5f, nullptr, &Left);
	LazySectionTitle(&Left, Localize("Links"), Ui());
	static CButtonContainer s_GithubButton, s_DDNetButton, s_TClientButton, s_KoGButton;
	LazyGridRow(&Left, &A, &B);
	if(DoButton_Menu(&s_GithubButton, Localize("LazyClient GitHub"), 0, &A))
		Client()->ViewLink("https://github.com/DASIEU/LazyClient");
	if(DoButton_Menu(&s_DDNetButton, Localize("DDNet"), 0, &B))
		Client()->ViewLink("https://ddnet.org/");
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	LazyGridRow(&Left, &A, &B);
	if(DoButton_Menu(&s_TClientButton, Localize("TClient"), 0, &A))
		Client()->ViewLink("https://tclient.app/");
	if(DoButton_Menu(&s_KoGButton, Localize("King of Gores"), 0, &B))
		Client()->ViewLink("https://kog.tw/");

	Left.HSplitTop(LazyMargin * 1.5f, nullptr, &Left);
	LazySectionTitle(&Left, Localize("Updates"), Ui());
	LazyInfoLabel(&Left, Localize("Release builds are published on GitHub. LazyClient does not update itself."), Ui(), TextRender());
	Left.HSplitTop(LazyMarginSmall, nullptr, &Left);
	static CButtonContainer s_ReleasesButton;
	Left.HSplitTop(LazyLineSize * 1.5f, &Button, &Left);
	if(DoButton_Menu(&s_ReleasesButton, Localize("Open GitHub Releases"), 0, &Button))
		Client()->ViewLink("https://github.com/DASIEU/LazyClient/releases");

	LazySectionTitle(&Right, Localize("Config Files"), Ui());
	LazyInfoLabel(&Right, Localize("LazyClient uses the DDNet data folder and keeps each client's settings separate. Missing files are created when opened."), Ui(), TextRender());
	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	static CButtonContainer s_DDNetConfig, s_TClientConfig, s_LazyConfig, s_InviteListConfig;
	LazyGridRow(&Right, &A, &B);
	if(DoButton_Menu(&s_DDNetConfig, Localize("DDNet Settings"), 0, &A))
		LazyOpenSaveFile(Client(), Storage(), "settings_ddnet.cfg");
	if(DoButton_Menu(&s_TClientConfig, Localize("TClient Settings"), 0, &B))
		LazyOpenSaveFile(Client(), Storage(), "settings_tclient.cfg");
	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	LazyGridRow(&Right, &A, &B);
	if(DoButton_Menu(&s_LazyConfig, Localize("LazyClient Settings"), 0, &A))
		LazyOpenSaveFile(Client(), Storage(), "settings_lazy.cfg");
	if(DoButton_Menu(&s_InviteListConfig, Localize("Invite List"), 0, &B))
		LazyOpenSaveFile(Client(), Storage(), CLazyClient::INVITES_FILE, LAZY_INVITES_HEADER);

	Right.HSplitTop(LazyMargin * 1.5f, nullptr, &Right);
	LazySectionTitle(&Right, Localize("Credits"), Ui());
	LazyInfoLabel(&Right, Localize("TClient by Tater and contributors."), Ui(), TextRender());
	LazyInfoLabel(&Right, Localize("DDNet by Dennis Felsing and contributors."), Ui(), TextRender());
	LazyInfoLabel(&Right, Localize("DDRace by the DDRace developers."), Ui(), TextRender());
	LazyInfoLabel(&Right, Localize("Teeworlds by Magnus Auvinen and contributors."), Ui(), TextRender());
	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	LazyInfoLabel(&Right, Localize("LazyClient code and design by DASI."), Ui(), TextRender());

	Right.HSplitTop(LazyMargin * 1.5f, nullptr, &Right);
	LazySectionTitle(&Right, Localize("License"), Ui());
	LazyInfoLabel(&Right, Localize("LazyClient is an altered version of TClient, which is a fork of DDNet."), Ui(), TextRender());
	LazyInfoLabel(&Right, Localize("The original zlib license and third-party notices are preserved."), Ui(), TextRender());
	Right.HSplitTop(LazyMarginSmall, nullptr, &Right);
	static CButtonContainer s_LicenseButton;
	Right.HSplitTop(LazyLineSize * 1.5f, &Button, &Right);
	if(DoButton_Menu(&s_LicenseButton, Localize("Open License"), 0, &Button))
	{
		char aPath[IO_MAX_PATH_LENGTH];
		Storage()->GetBinaryPath("license.txt", aPath, sizeof(aPath));
		if(Storage()->FileExists(aPath, IStorage::TYPE_ABSOLUTE))
			Client()->ViewFile(aPath);
		else
			Client()->ViewLink("https://github.com/DASIEU/LazyClient/blob/master/license.txt");
	}

	CUIRect ContentBottom = Left;
	ContentBottom.y = std::max(Left.y, Right.y);
	LazyEndScroll(&s_ScrollRegion, ContentBottom);
}
