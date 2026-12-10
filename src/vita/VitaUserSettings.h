#pragma once

#include <cstdint>

constexpr unsigned VITA_CPU_MHZ_NORMAL = 333;
constexpr unsigned VITA_CPU_MHZ_FAST = 444;
constexpr uint8_t VITA_IMP_MIN = 1;
constexpr uint8_t VITA_IMP_MAX = 18;
constexpr uint8_t VITA_CURSOR_SPEED_MIN = 1;
constexpr uint8_t VITA_CURSOR_SPEED_MAX = 10;
constexpr uint16_t VITA_DISPLAY_WIDTH = 960;
constexpr uint16_t VITA_DISPLAY_HEIGHT = 544;
constexpr uint16_t VITA_BIGGER_TEXT_WIDTH = 848;
constexpr uint16_t VITA_BIGGER_TEXT_HEIGHT = 480;

enum class VitaAction : uint8_t
{
	None, LeftClick, RightClick, ScrollUp, ScrollDown, ScrollLeft, ScrollRight,
	NextMerc, PrevMerc, NextSquad, Menu, EndTurn,
	Crouch, Prone, Stand, StanceUp, StanceDown, Run, ClimbJump, BurstMode, Stealth,
	NextEnemy, PrevEnemy, RangeToTarget, ItemGlow, Help, SwapPlaces,
	QuickSave, QuickLoad, SaveGame, LoadGame,
	Count
};
constexpr int VITA_ACTION_COUNT = int(VitaAction::Count);

enum class VitaButton : uint8_t { Cross, Circle, Triangle, Square, L, R, Start, Select, Up, Down, Left, Right, Count };
constexpr int VITA_BUTTON_COUNT = int(VitaButton::Count);

struct VitaUserSettings
{
	unsigned cpuMhz = VITA_CPU_MHZ_NORMAL;
	bool rearTouch = false;
	uint8_t impMaxCharacters = 1;
	uint8_t cursorSpeed = 5;
	bool swapSticks = false;
	bool biggerText = false;
	VitaAction buttonAction[VITA_BUTTON_COUNT]{};
};

char const* VitaAction_Label(VitaAction action);
char const* VitaButton_Label(VitaButton button);
uint32_t VitaButton_Mask(VitaButton button);
VitaAction VitaAction_Next(VitaAction action, int direction);

VitaUserSettings& VitaUserSettings_Get();
void VitaUserSettings_Save();
void VitaUserSettings_ApplyCpuClock();
void VitaUserSettings_ApplyScreenSize(uint16_t& width, uint16_t& height);
