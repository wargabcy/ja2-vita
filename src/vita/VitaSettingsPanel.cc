#include "VitaSettingsPanel.h"

#include "VitaUserSettings.h"

#include "Button_System.h"
#include "Cursors.h"
#include "Font.h"
#include "Font_Control.h"
#include "HImage.h"
#include "MouseSystem.h"
#include "UILayout.h"
#include "VObject.h"
#include "VSurface.h"
#include "Video.h"
#include "WordWrap.h"

#include <string_theory/format>

#include <utility>
#include <algorithm>
#include <vector>

namespace
{
constexpr INT16 PANEL_X = 20;
constexpr INT16 PANEL_Y = 30;
constexpr INT16 PANEL_W = 600;
constexpr INT16 PANEL_H = 420;
constexpr INT16 TITLE_Y = 14;
constexpr INT16 HINT_Y = 36;
constexpr INT16 BUTTON_H = 28;
constexpr INT16 PICKER_COLUMNS = 3;
constexpr INT16 PICKER_FIRST_Y = 44;
constexpr INT16 PICKER_ROW_GAP = 30;
constexpr INT16 PICKER_MARGIN = 10;
constexpr INT16 BOTTOM_BUTTON_W = 130;

constexpr INT16 MAIN_LABEL_X = 150;
constexpr INT16 MAIN_VALUE_X = 320;
constexpr INT16 MAIN_VALUE_W = 140;
constexpr INT16 MAIN_FIRST_ROW_Y = 80;
constexpr INT16 MAIN_ROW_GAP = 48;
constexpr INT16 STEPPER_BUTTON_W = 36;
constexpr INT16 STEPPER_GAP = 4;

constexpr INT16 CONTROLS_STICK_ROW_Y = 70;
constexpr INT16 CONTROLS_FIRST_ROW_Y = 120;
constexpr INT16 CONTROLS_ROW_GAP = 40;
constexpr INT16 CONTROLS_COLUMN_X[2] = { 16, 306 };
constexpr INT16 CONTROLS_LABEL_W = 84;
constexpr INT16 CONTROLS_VALUE_W = 180;
constexpr int CONTROLS_ROWS_PER_COLUMN = VITA_BUTTON_COUNT / 2;

constexpr INT8 BUTTON_PRIORITY = MSYS_PRIORITY_HIGHEST;
constexpr INT8 BLOCKER_PRIORITY = MSYS_PRIORITY_HIGHEST - 1;

#define PANEL_FONT FONT12ARIAL
#define TITLE_FONT FONT14ARIAL
#define HINT_FONT FONT10ARIAL

enum class Page { Main, Controls, Picker };

using PickerChosen = void (*)(int choice);

struct Picker
{
	ST::string title;
	std::vector<ST::string> choices;
	PickerChosen onChosen = nullptr;
	Page returnTo = Page::Main;
};

bool g_open = false;
bool g_backgroundDimmed = false;
Page g_page = Page::Main;
VitaSettingsPanelClosed g_onClosed = nullptr;
Picker g_picker;
int g_pickerTargetButton = 0;
MOUSE_REGION g_blocker;
std::vector<GUIButtonRef> g_buttons;

GUIButtonRef g_cpuButton;
GUIButtonRef g_rearButton;
GUIButtonRef g_impValue;
GUIButtonRef g_cursorSpeedValue;
GUIButtonRef g_biggerTextButton;
GUIButtonRef g_stickButton;
GUIButtonRef g_actionValue[VITA_BUTTON_COUNT];

INT16 ScreenX(INT16 x) { return STD_SCREEN_X + PANEL_X + x; }
INT16 ScreenY(INT16 y) { return STD_SCREEN_Y + PANEL_Y + y; }
INT16 MainRowY(int row) { return MAIN_FIRST_ROW_Y + row * MAIN_ROW_GAP; }
INT16 ControlsColumnX(int button) { return CONTROLS_COLUMN_X[button / CONTROLS_ROWS_PER_COLUMN]; }
INT16 ControlsRowY(int button) { return CONTROLS_FIRST_ROW_Y + (button % CONTROLS_ROWS_PER_COLUMN) * CONTROLS_ROW_GAP; }

ST::string CpuText() { return ST::format("{} MHz", VitaUserSettings_Get().cpuMhz); }
ST::string RearText() { return VitaUserSettings_Get().rearTouch ? "On" : "Off"; }
ST::string ImpText() { return ST::format("{}", unsigned(VitaUserSettings_Get().impMaxCharacters)); }
ST::string CursorSpeedText() { return ST::format("{}", unsigned(VitaUserSettings_Get().cursorSpeed)); }
bool BiggerTextRunning() { return SCREEN_WIDTH == VITA_BIGGER_TEXT_WIDTH; }
bool BiggerTextNeedsRestart() { return VitaUserSettings_Get().biggerText != BiggerTextRunning(); }
ST::string BiggerTextText()
{
	ST::string const state = VitaUserSettings_Get().biggerText ? "On" : "Off";
	return BiggerTextNeedsRestart() ? state + " (restart)" : state;
}
ST::string StickText() { return VitaUserSettings_Get().swapSticks ? "Left: scroll, right: cursor" : "Left: cursor, right: scroll"; }
ST::string ActionText(int button) { return VitaAction_Label(VitaUserSettings_Get().buttonAction[button]); }

void RefreshValues()
{
	if (g_page == Page::Picker) return;
	if (g_page == Page::Main)
	{
		g_cpuButton->SpecifyText(CpuText());
		g_rearButton->SpecifyText(RearText());
		g_impValue->SpecifyText(ImpText());
		g_cursorSpeedValue->SpecifyText(CursorSpeedText());
		g_biggerTextButton->SpecifyText(BiggerTextText());
		return;
	}
	g_stickButton->SpecifyText(StickText());
	for (int b = 0; b < VITA_BUTTON_COUNT; ++b) g_actionValue[b]->SpecifyText(ActionText(b));
}

void ChangeAndSave(void (*change)(VitaUserSettings&))
{
	change(VitaUserSettings_Get());
	VitaUserSettings_Save();
	RefreshValues();
}

void ToggleCpu(VitaUserSettings& s)
{
	s.cpuMhz = s.cpuMhz == VITA_CPU_MHZ_FAST ? VITA_CPU_MHZ_NORMAL : VITA_CPU_MHZ_FAST;
	VitaUserSettings_ApplyCpuClock();
}

void ToggleRear(VitaUserSettings& s) { s.rearTouch = !s.rearTouch; }
void ToggleSticks(VitaUserSettings& s) { s.swapSticks = !s.swapSticks; }
void ToggleBiggerText(VitaUserSettings& s) { s.biggerText = !s.biggerText; }

bool Clicked(UINT32 reason) { return reason & MSYS_CALLBACK_REASON_POINTER_UP; }

void ShowPage(Page page);

void CpuCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(ToggleCpu); }
void RearCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(ToggleRear); }
void SticksCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(ToggleSticks); }
void BiggerTextCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(ToggleBiggerText); }
void ControlsCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ShowPage(Page::Controls); }
void BackCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ShowPage(Page::Main); }
void DoneCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) VitaSettingsPanel_Close(); }

GUIButtonRef AddButton(ST::string const& text, INT16 x, INT16 y, INT16 w, GUI_CALLBACK click)
{
	GUIButtonRef b = CreateTextButton(text, PANEL_FONT, FONT_MCOLOR_WHITE, DEFAULT_SHADOW, ScreenX(x), ScreenY(y), w, BUTTON_H, BUTTON_PRIORITY, click);
	g_buttons.push_back(b);
	return b;
}

void OpenPicker(ST::string const& title, std::vector<ST::string> choices, PickerChosen onChosen)
{
	g_picker = Picker{ title, std::move(choices), onChosen, g_page };
	ShowPage(Page::Picker);
}

void ActionChosen(int choice)
{
	VitaUserSettings_Get().buttonAction[g_pickerTargetButton] = VitaAction(choice);
	VitaUserSettings_Save();
}

void FewerImp(VitaUserSettings& s) { s.impMaxCharacters = std::max<uint8_t>(VITA_IMP_MIN, s.impMaxCharacters - 1); }
void MoreImp(VitaUserSettings& s)  { s.impMaxCharacters = std::min<uint8_t>(VITA_IMP_MAX, s.impMaxCharacters + 1); }

void ImpFewerCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(FewerImp); }
void ImpMoreCallback(GUI_BUTTON*, UINT32 reason)  { if (Clicked(reason)) ChangeAndSave(MoreImp); }

void SlowerCursor(VitaUserSettings& s) { s.cursorSpeed = std::max<uint8_t>(VITA_CURSOR_SPEED_MIN, s.cursorSpeed - 1); }
void FasterCursor(VitaUserSettings& s) { s.cursorSpeed = std::min<uint8_t>(VITA_CURSOR_SPEED_MAX, s.cursorSpeed + 1); }

void CursorSlowerCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(SlowerCursor); }
void CursorFasterCallback(GUI_BUTTON*, UINT32 reason) { if (Clicked(reason)) ChangeAndSave(FasterCursor); }
void IgnoreClick(GUI_BUTTON*, UINT32) {}

GUIButtonRef AddStepper(ST::string const& text, INT16 y, GUI_CALLBACK minus, GUI_CALLBACK plus)
{
	AddButton("-", MAIN_VALUE_X, y, STEPPER_BUTTON_W, minus);
	GUIButtonRef value = AddButton(text, MAIN_VALUE_X + STEPPER_BUTTON_W + STEPPER_GAP, y,
			MAIN_VALUE_W - 2 * (STEPPER_BUTTON_W + STEPPER_GAP), IgnoreClick);
	AddButton("+", MAIN_VALUE_X + MAIN_VALUE_W - STEPPER_BUTTON_W, y, STEPPER_BUTTON_W, plus);
	return value;
}

void ActionFieldCallback(GUI_BUTTON* btn, UINT32 reason)
{
	if (!Clicked(reason)) return;
	g_pickerTargetButton = btn->GetUserData();
	std::vector<ST::string> choices;
	for (int a = 0; a < VITA_ACTION_COUNT; ++a) choices.push_back(VitaAction_Label(VitaAction(a)));
	OpenPicker(VitaButton_Label(VitaButton(g_pickerTargetButton)), std::move(choices), ActionChosen);
}

void PickerChoiceCallback(GUI_BUTTON* btn, UINT32 reason)
{
	if (!Clicked(reason)) return;
	g_picker.onChosen(btn->GetUserData());
	ShowPage(g_picker.returnTo);
}

void PickerCancelCallback(GUI_BUTTON*, UINT32 reason)
{
	if (Clicked(reason)) ShowPage(g_picker.returnTo);
}

void AddBottomButton(ST::string const& text, int slot, int slots, GUI_CALLBACK click)
{
	INT16 const gap = (PANEL_W - slots * BOTTOM_BUTTON_W) / (slots + 1);
	AddButton(text, gap + slot * (BOTTOM_BUTTON_W + gap), PANEL_H - BUTTON_H - 14, BOTTOM_BUTTON_W, click);
}

void CreateMainPage()
{
	g_cpuButton  = AddButton(CpuText(),  MAIN_VALUE_X, MainRowY(0), MAIN_VALUE_W, CpuCallback);
	g_rearButton = AddButton(RearText(), MAIN_VALUE_X, MainRowY(1), MAIN_VALUE_W, RearCallback);
	g_impValue         = AddStepper(ImpText(),         MainRowY(2), ImpFewerCallback,     ImpMoreCallback);
	g_cursorSpeedValue = AddStepper(CursorSpeedText(), MainRowY(3), CursorSlowerCallback, CursorFasterCallback);
	g_biggerTextButton = AddButton(BiggerTextText(), MAIN_VALUE_X, MainRowY(4), MAIN_VALUE_W, BiggerTextCallback);
	AddButton("Controls...", MAIN_VALUE_X, MainRowY(5), MAIN_VALUE_W, ControlsCallback);
	AddBottomButton("Done", 0, 1, DoneCallback);
}

void CreateControlsPage()
{
	g_stickButton = AddButton(StickText(), MAIN_VALUE_X - 60, CONTROLS_STICK_ROW_Y, MAIN_VALUE_W + 120, SticksCallback);
	for (int b = 0; b < VITA_BUTTON_COUNT; ++b)
	{
		g_actionValue[b] = AddButton(ActionText(b), ControlsColumnX(b) + CONTROLS_LABEL_W, ControlsRowY(b), CONTROLS_VALUE_W, ActionFieldCallback);
		g_actionValue[b]->SetUserData(b);
	}
	AddBottomButton("Back", 0, 2, BackCallback);
	AddBottomButton("Done", 1, 2, DoneCallback);
}

void CreatePickerPage()
{
	INT16 const w = (PANEL_W - (PICKER_COLUMNS + 1) * PICKER_MARGIN) / PICKER_COLUMNS;
	int const slots = int(g_picker.choices.size()) + 1;
	int const rows = (slots + PICKER_COLUMNS - 1) / PICKER_COLUMNS;
	auto slotX = [&](int slot) { return INT16(PICKER_MARGIN + (slot / rows) * (w + PICKER_MARGIN)); };
	auto slotY = [&](int slot) { return INT16(PICKER_FIRST_Y + (slot % rows) * PICKER_ROW_GAP); };
	for (int c = 0; c < int(g_picker.choices.size()); ++c)
	{
		AddButton(g_picker.choices[c], slotX(c), slotY(c), w, PickerChoiceCallback)->SetUserData(c);
	}
	int const cancel = slots - 1;
	AddButton("Cancel", slotX(cancel), slotY(cancel), w, PickerCancelCallback);
}

void RemovePageButtons()
{
	for (GUIButtonRef& b : g_buttons) RemoveButton(b);
	g_buttons.clear();
}

void ShowPage(Page page)
{
	RemovePageButtons();
	g_page = page;
	switch (page)
	{
		case Page::Main:     CreateMainPage();     break;
		case Page::Controls: CreateControlsPage(); break;
		case Page::Picker:   CreatePickerPage();   break;
	}
}

void DrawLabel(ST::string const& text, INT16 x, INT16 y)
{
	INT16 const textY = y + (BUTTON_H - GetFontHeight(PANEL_FONT)) / 2;
	DrawTextToScreen(text, ScreenX(x), ScreenY(textY), 0, PANEL_FONT, FONT_MCOLOR_WHITE, FONT_MCOLOR_BLACK, LEFT_JUSTIFIED);
}

void DrawHint(ST::string const& text)
{
	DisplayWrappedString(ScreenX(10), ScreenY(HINT_Y), PANEL_W - 20, 1, HINT_FONT, FONT_MCOLOR_LTGRAY, text, FONT_MCOLOR_BLACK, CENTER_JUSTIFIED);
}

void DrawMainPageText()
{
	DrawHint("Changes apply immediately, except Bigger text, which applies after restarting the game.");
	DrawLabel("CPU clock", MAIN_LABEL_X, MainRowY(0));
	DrawLabel("Rear touch pad", MAIN_LABEL_X, MainRowY(1));
	DrawLabel("I.M.P. mercs", MAIN_LABEL_X, MainRowY(2));
	DrawLabel("Stick cursor speed", MAIN_LABEL_X, MainRowY(3));
	DrawLabel("Bigger text", MAIN_LABEL_X, MainRowY(4));
	DrawLabel("Buttons and sticks", MAIN_LABEL_X, MainRowY(5));
}

void DrawControlsPageText()
{
	DrawHint("Changes apply immediately. Tap a field to choose what that Vita button does.");
	DrawLabel("Sticks", MAIN_LABEL_X - 60, CONTROLS_STICK_ROW_Y);
	for (int b = 0; b < VITA_BUTTON_COUNT; ++b) DrawLabel(VitaButton_Label(VitaButton(b)), ControlsColumnX(b), ControlsRowY(b));
}

ST::string PageTitle()
{
	switch (g_page)
	{
		case Page::Main:     return "Vita settings";
		case Page::Controls: return "Vita controls";
		case Page::Picker:   return g_picker.title;
	}
	return {};
}

void DimOptionsScreenOnce()
{
	if (g_backgroundDimmed) return;
	FRAME_BUFFER->ShadowRect(STD_SCREEN_X, STD_SCREEN_Y, STD_SCREEN_X + 640, STD_SCREEN_Y + 480);
	InvalidateRegion(STD_SCREEN_X, STD_SCREEN_Y, STD_SCREEN_X + 640, STD_SCREEN_Y + 480);
	g_backgroundDimmed = true;
}
}

void VitaSettingsPanel_Open(VitaSettingsPanelClosed onClosed)
{
	if (g_open) return;
	g_open = true;
	g_backgroundDimmed = false;
	g_onClosed = onClosed;
	MSYS_DefineRegion(&g_blocker, STD_SCREEN_X, STD_SCREEN_Y, STD_SCREEN_X + 640, STD_SCREEN_Y + 480,
		BLOCKER_PRIORITY, CURSOR_NORMAL, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK);
	ShowPage(Page::Main);
}

void VitaSettingsPanel_Close()
{
	if (!g_open) return;
	g_open = false;
	RemovePageButtons();
	MSYS_RemoveRegion(&g_blocker);
	if (g_onClosed) g_onClosed();
}

bool VitaSettingsPanel_IsOpen()
{
	return g_open;
}

void VitaSettingsPanel_Render()
{
	if (!g_open) return;
	DimOptionsScreenOnce();
	UINT16 const border = Get16BPPColor(FROMRGB(160, 150, 110));
	UINT16 const fill = Get16BPPColor(FROMRGB(30, 30, 26));
	ColorFillVideoSurfaceArea(FRAME_BUFFER, ScreenX(0), ScreenY(0), ScreenX(PANEL_W), ScreenY(PANEL_H), border);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, ScreenX(2), ScreenY(2), ScreenX(PANEL_W - 2), ScreenY(PANEL_H - 2), fill);
	DrawTextToScreen(PageTitle(), ScreenX(0), ScreenY(TITLE_Y), PANEL_W, TITLE_FONT, FONT_MCOLOR_LTYELLOW, FONT_MCOLOR_BLACK, CENTER_JUSTIFIED);
	if (g_page == Page::Main) DrawMainPageText();
	if (g_page == Page::Controls) DrawControlsPageText();
	InvalidateRegion(ScreenX(0), ScreenY(0), ScreenX(PANEL_W), ScreenY(PANEL_H));
}
