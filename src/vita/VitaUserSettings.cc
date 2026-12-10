#include "VitaUserSettings.h"

#include "Json.h"
#include "Logger.h"

#include <psp2/ctrl.h>
#include <psp2/power.h>

#include <algorithm>
#include <cstdio>
#include <exception>
#include <string>

namespace
{
constexpr char const* SETTINGS_FILE = "ux0:data/ja2/vita.json";

struct ButtonInfo
{
	uint32_t mask;
	char const* key;
	char const* label;
	VitaAction defaultAction;
};

constexpr ButtonInfo BUTTONS[VITA_BUTTON_COUNT] = {
	{ SCE_CTRL_CROSS,    "button_cross",    "Cross",      VitaAction::LeftClick   },
	{ SCE_CTRL_CIRCLE,   "button_circle",   "Circle",     VitaAction::RightClick  },
	{ SCE_CTRL_TRIANGLE, "button_triangle", "Triangle",   VitaAction::StanceUp    },
	{ SCE_CTRL_SQUARE,   "button_square",   "Square",     VitaAction::StanceDown  },
	{ SCE_CTRL_LTRIGGER, "button_l",        "L",          VitaAction::PrevMerc    },
	{ SCE_CTRL_RTRIGGER, "button_r",        "R",          VitaAction::NextMerc    },
	{ SCE_CTRL_START,    "button_start",    "Start",      VitaAction::Menu        },
	{ SCE_CTRL_SELECT,   "button_select",   "Select",     VitaAction::EndTurn     },
	{ SCE_CTRL_UP,       "button_up",       "D-pad up",   VitaAction::Run         },
	{ SCE_CTRL_DOWN,     "button_down",     "D-pad down", VitaAction::Stealth     },
	{ SCE_CTRL_LEFT,     "button_left",     "D-pad left", VitaAction::QuickLoad   },
	{ SCE_CTRL_RIGHT,    "button_right",    "D-pad right",VitaAction::QuickSave   },
};

struct ActionInfo
{
	char const* id;
	char const* label;
};

constexpr ActionInfo ACTIONS[VITA_ACTION_COUNT] = {
	{ "none",            "-"               },
	{ "left_click",      "Left click"      },
	{ "right_click",     "Right click"     },
	{ "scroll_up",       "Scroll up"       },
	{ "scroll_down",     "Scroll down"     },
	{ "scroll_left",     "Scroll left"     },
	{ "scroll_right",    "Scroll right"    },
	{ "next_merc",       "Next merc"       },
	{ "prev_merc",       "Previous merc"   },
	{ "next_squad",      "Next squad"      },
	{ "menu",            "Menu (Esc)"      },
	{ "end_turn",        "End turn"        },
	{ "crouch",          "Crouch"          },
	{ "prone",           "Prone"           },
	{ "stand",           "Stand"           },
	{ "stance_up",       "Raise stance"    },
	{ "stance_down",     "Lower stance"    },
	{ "run",             "Run"             },
	{ "climb_jump",      "Climb / jump"    },
	{ "burst_mode",      "Burst mode"      },
	{ "stealth",         "Stealth mode"    },
	{ "next_enemy",      "Next enemy"      },
	{ "prev_enemy",      "Previous enemy"  },
	{ "range_to_target", "Range to target" },
	{ "item_glow",       "Item glow"       },
	{ "help",            "Help"            },
	{ "swap_places",     "Swap places"     },
	{ "quick_save",      "Quick save"      },
	{ "quick_load",      "Quick load"      },
	{ "save_game",       "Save game"       },
	{ "load_game",       "Load game"       },
};

VitaAction ActionById(ST::string const& id, VitaAction fallback)
{
	for (int i = 0; i < VITA_ACTION_COUNT; ++i)
	{
		if (id == ACTIONS[i].id) return VitaAction(i);
	}
	return fallback;
}

void SetDefaultBindings(VitaUserSettings& s)
{
	for (int i = 0; i < VITA_BUTTON_COUNT; ++i) s.buttonAction[i] = BUTTONS[i].defaultAction;
}

void LoadBindings(JsonObject const& obj, VitaUserSettings& s)
{
	s.swapSticks = obj.getOptionalBool("swap_sticks", s.swapSticks);
	for (int i = 0; i < VITA_BUTTON_COUNT; ++i)
	{
		s.buttonAction[i] = ActionById(obj.getOptionalString(BUTTONS[i].key, ACTIONS[int(s.buttonAction[i])].id), s.buttonAction[i]);
	}
}

std::string ReadWholeFile(char const* path)
{
	std::string content;
	FILE* f = fopen(path, "rb");
	if (!f) return content;
	char buf[1024];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) content.append(buf, n);
	fclose(f);
	return content;
}

unsigned ValidCpuMhz(unsigned mhz)
{
	return mhz == VITA_CPU_MHZ_NORMAL ? VITA_CPU_MHZ_NORMAL : VITA_CPU_MHZ_FAST;
}

VitaUserSettings LoadFromFile()
{
	VitaUserSettings s;
	SetDefaultBindings(s);
	std::string const content = ReadWholeFile(SETTINGS_FILE);
	if (content.empty()) return s;
	try
	{
		JsonObject const obj = JsonValue::deserialize(ST::string(content)).toObject();
		s.cpuMhz = ValidCpuMhz(obj.getOptionalUInt("cpu_mhz", s.cpuMhz));
		s.rearTouch = obj.getOptionalBool("rear_touch", s.rearTouch);
		s.impMaxCharacters = uint8_t(std::clamp<unsigned>(obj.getOptionalUInt("imp_max_characters", s.impMaxCharacters), VITA_IMP_MIN, VITA_IMP_MAX));
		s.cursorSpeed = uint8_t(std::clamp<unsigned>(obj.getOptionalUInt("cursor_speed", s.cursorSpeed), VITA_CURSOR_SPEED_MIN, VITA_CURSOR_SPEED_MAX));
		s.biggerText = obj.getOptionalBool("bigger_text", s.biggerText);
		LoadBindings(obj, s);
	}
	catch (std::exception const& e)
	{
		SLOGW("Ignoring unreadable {}: {}", SETTINGS_FILE, e.what());
	}
	return s;
}

void SetArmClock(unsigned mhz)
{
	scePowerSetArmClockFrequency(int(mhz));
}
}

VitaUserSettings& VitaUserSettings_Get()
{
	static VitaUserSettings settings = [] {
		VitaUserSettings loaded = LoadFromFile();
		SetArmClock(loaded.cpuMhz);
		return loaded;
	}();
	return settings;
}

void VitaUserSettings_Save()
{
	VitaUserSettings const& s = VitaUserSettings_Get();
	JsonObject obj;
	obj.set("cpu_mhz", JsonValue(s.cpuMhz));
	obj.set("rear_touch", JsonValue(s.rearTouch));
	obj.set("imp_max_characters", JsonValue(unsigned(s.impMaxCharacters)));
	obj.set("cursor_speed", JsonValue(unsigned(s.cursorSpeed)));
	obj.set("swap_sticks", JsonValue(s.swapSticks));
	obj.set("bigger_text", JsonValue(s.biggerText));
	for (int i = 0; i < VITA_BUTTON_COUNT; ++i) obj.set(BUTTONS[i].key, JsonValue(ACTIONS[int(s.buttonAction[i])].id));
	ST::string const text = obj.toValue().serialize(true);
	FILE* f = fopen(SETTINGS_FILE, "wb");
	if (!f)
	{
		SLOGW("Could not write {}", SETTINGS_FILE);
		return;
	}
	fwrite(text.c_str(), 1, text.size(), f);
	fclose(f);
}

void VitaUserSettings_ApplyCpuClock()
{
	SetArmClock(VitaUserSettings_Get().cpuMhz);
}

void VitaUserSettings_ApplyScreenSize(uint16_t& width, uint16_t& height)
{
	if (!VitaUserSettings_Get().biggerText) return;
	width = VITA_BIGGER_TEXT_WIDTH;
	height = VITA_BIGGER_TEXT_HEIGHT;
}

char const* VitaAction_Label(VitaAction action)
{
	return ACTIONS[int(action)].label;
}

char const* VitaButton_Label(VitaButton button)
{
	return BUTTONS[int(button)].label;
}

uint32_t VitaButton_Mask(VitaButton button)
{
	return BUTTONS[int(button)].mask;
}

VitaAction VitaAction_Next(VitaAction action, int direction)
{
	return VitaAction((int(action) + direction + VITA_ACTION_COUNT) % VITA_ACTION_COUNT);
}
