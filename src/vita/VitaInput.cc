#include "VitaInput.h"

#include "Input.h"
#include "UILayout.h"
#include "VitaUserSettings.h"

#include <SDL3/SDL.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>

#include <algorithm>
#include <cstdlib>

namespace {

constexpr float REAR_PAD_SENSITIVITY = 0.75f;
constexpr int   STICK_CENTER         = 128;
constexpr int   STICK_DEADZONE       = 24;
constexpr float STICK_CURSOR_SPEED_PER_LEVEL = 0.012f;
constexpr int   STICK_SCROLL_THRESHOLD = 64;

struct KeyBinding
{
	SDL_Keycode key;
	SDL_Keymod  mod;
};

constexpr KeyBinding NO_KEY{ SDLK_UNKNOWN, SDL_KMOD_NONE };

constexpr KeyBinding ACTION_KEYS[VITA_ACTION_COUNT] = {
	NO_KEY,                              // None
	NO_KEY,                              // LeftClick
	NO_KEY,                              // RightClick
	{ SDLK_UP,       SDL_KMOD_NONE   },  // ScrollUp
	{ SDLK_DOWN,     SDL_KMOD_NONE   },  // ScrollDown
	{ SDLK_LEFT,     SDL_KMOD_NONE   },  // ScrollLeft
	{ SDLK_RIGHT,    SDL_KMOD_NONE   },  // ScrollRight
	{ SDLK_SPACE,    SDL_KMOD_NONE   },  // NextMerc
	{ SDLK_SPACE,    SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT },  // PrevMerc
	{ SDLK_SPACE,    SDL_KMOD_LSHIFT },  // NextSquad
	{ SDLK_ESCAPE,   SDL_KMOD_NONE   },  // Menu
	{ SDLK_D,        SDL_KMOD_NONE   },  // EndTurn
	{ SDLK_C,        SDL_KMOD_NONE   },  // Crouch
	{ SDLK_P,        SDL_KMOD_NONE   },  // Prone
	{ SDLK_S,        SDL_KMOD_NONE   },  // Stand
	{ SDLK_PAGEUP,   SDL_KMOD_NONE   },  // StanceUp
	{ SDLK_PAGEDOWN, SDL_KMOD_NONE   },  // StanceDown
	{ SDLK_R,        SDL_KMOD_NONE   },  // Run
	{ SDLK_J,        SDL_KMOD_NONE   },  // ClimbJump
	{ SDLK_B,        SDL_KMOD_NONE   },  // BurstMode
	{ SDLK_Z,        SDL_KMOD_NONE   },  // Stealth
	{ SDLK_E,        SDL_KMOD_NONE   },  // NextEnemy
	{ SDLK_E,        SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT },  // PrevEnemy
	{ SDLK_F,        SDL_KMOD_NONE   },  // RangeToTarget
	{ SDLK_I,        SDL_KMOD_NONE   },  // ItemGlow
	{ SDLK_H,        SDL_KMOD_NONE   },  // Help
	{ SDLK_X,        SDL_KMOD_NONE   },  // SwapPlaces
	{ SDLK_S,        SDL_KMOD_LALT   },  // QuickSave
	{ SDLK_L,        SDL_KMOD_LALT   },  // QuickLoad
	{ SDLK_S,        SDL_KMOD_LCTRL  },  // SaveGame
	{ SDLK_L,        SDL_KMOD_LCTRL  },  // LoadGame
};

bool  g_initialized = false;
bool  g_keyHeld[VITA_ACTION_COUNT] = {};
bool  g_leftHeld = false;
bool  g_rightHeld = false;
bool  g_rearTouching = false;
int   g_rearLastX = 0;
int   g_rearLastY = 0;
float g_cursorX = 0;
float g_cursorY = 0;

[[gnu::constructor]] void KeepSdlFromTurningRearTouchIntoTaps()
{
	SDL_SetHint(SDL_HINT_VITA_ENABLE_BACK_TOUCH, "0");
}

void StartSampling()
{
	sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
	sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
	g_initialized = true;
}

void SendKey(SDL_Keycode key, SDL_Keymod mod, bool down)
{
	SDL_KeyboardEvent event{};
	event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	event.key  = key;
	event.mod  = mod;
	event.down = down;
	if (down) KeyDown(&event); else KeyUp(&event);
}

void SetKeyHeld(VitaAction action, bool held)
{
	int const i = int(action);
	if (g_keyHeld[i] == held) return;
	g_keyHeld[i] = held;
	SendKey(ACTION_KEYS[i].key, ACTION_KEYS[i].mod, held);
}

void SendMouseMove()
{
	SDL_MouseMotionEvent event{};
	event.type  = SDL_EVENT_MOUSE_MOTION;
	event.which = 1;
	event.x     = g_cursorX;
	event.y     = g_cursorY;
	MouseMove(&event);
}

void SetMouseButtonHeld(bool& state, Uint8 button, bool held)
{
	if (state == held) return;
	state = held;
	SDL_MouseButtonEvent event{};
	event.type   = held ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	event.which  = 1;
	event.button = button;
	event.down   = held;
	event.clicks = 1;
	event.x      = g_cursorX;
	event.y      = g_cursorY;
	if (held) MouseButtonDown(&event); else MouseButtonUp(&event);
}

int StickOffset(unsigned char raw)
{
	int const offset = raw - STICK_CENTER;
	return std::abs(offset) < STICK_DEADZONE ? 0 : offset;
}

bool MoveCursorWithRearPad()
{
	SceTouchData touch{};
	sceTouchPeek(SCE_TOUCH_PORT_BACK, &touch, 1);
	if (touch.reportNum == 0)
	{
		g_rearTouching = false;
		return false;
	}
	int const x = touch.report[0].x;
	int const y = touch.report[0].y;
	bool moved = false;
	if (g_rearTouching)
	{
		g_cursorX += (x - g_rearLastX) * REAR_PAD_SENSITIVITY;
		g_cursorY += (y - g_rearLastY) * REAR_PAD_SENSITIVITY;
		moved = x != g_rearLastX || y != g_rearLastY;
	}
	g_rearTouching = true;
	g_rearLastX = x;
	g_rearLastY = y;
	return moved;
}

void FollowCursorMovedByFrontTouch()
{
	if (int(g_cursorX) != gusMouseXPos) g_cursorX = gusMouseXPos;
	if (int(g_cursorY) != gusMouseYPos) g_cursorY = gusMouseYPos;
}

void ClampCursorToScreen()
{
	g_cursorX = std::clamp(g_cursorX, 0.0f, float(SCREEN_WIDTH - 1));
	g_cursorY = std::clamp(g_cursorY, 0.0f, float(SCREEN_HEIGHT - 1));
}

struct Stick
{
	unsigned char x;
	unsigned char y;
};

Stick CursorStick(SceCtrlData const& pad)
{
	return VitaUserSettings_Get().swapSticks ? Stick{ pad.rx, pad.ry } : Stick{ pad.lx, pad.ly };
}

Stick ScrollStick(SceCtrlData const& pad)
{
	return VitaUserSettings_Get().swapSticks ? Stick{ pad.lx, pad.ly } : Stick{ pad.rx, pad.ry };
}

bool MoveCursorWithStick(SceCtrlData const& pad)
{
	Stick const stick = CursorStick(pad);
	int const dx = StickOffset(stick.x);
	int const dy = StickOffset(stick.y);
	float const speed = STICK_CURSOR_SPEED_PER_LEVEL * VitaUserSettings_Get().cursorSpeed;
	g_cursorX += dx * speed;
	g_cursorY += dy * speed;
	return dx != 0 || dy != 0;
}

void AddButtonActions(SceCtrlData const& pad, bool (&held)[VITA_ACTION_COUNT])
{
	VitaUserSettings const& settings = VitaUserSettings_Get();
	for (int b = 0; b < VITA_BUTTON_COUNT; ++b)
	{
		if (pad.buttons & VitaButton_Mask(VitaButton(b))) held[int(settings.buttonAction[b])] = true;
	}
}

void AddScrollStickActions(SceCtrlData const& pad, bool (&held)[VITA_ACTION_COUNT])
{
	Stick const stick = ScrollStick(pad);
	int const sx = stick.x - STICK_CENTER;
	int const sy = stick.y - STICK_CENTER;
	if (sy < -STICK_SCROLL_THRESHOLD) held[int(VitaAction::ScrollUp)]    = true;
	if (sy >  STICK_SCROLL_THRESHOLD) held[int(VitaAction::ScrollDown)]  = true;
	if (sx < -STICK_SCROLL_THRESHOLD) held[int(VitaAction::ScrollLeft)]  = true;
	if (sx >  STICK_SCROLL_THRESHOLD) held[int(VitaAction::ScrollRight)] = true;
}

bool IsKeyAction(VitaAction action)
{
	return action != VitaAction::None && action != VitaAction::LeftClick && action != VitaAction::RightClick;
}

void DispatchActions(bool const (&held)[VITA_ACTION_COUNT])
{
	SetMouseButtonHeld(g_leftHeld,  SDL_BUTTON_LEFT,  held[int(VitaAction::LeftClick)]);
	SetMouseButtonHeld(g_rightHeld, SDL_BUTTON_RIGHT, held[int(VitaAction::RightClick)]);
	for (int a = 0; a < VITA_ACTION_COUNT; ++a)
	{
		if (IsKeyAction(VitaAction(a))) SetKeyHeld(VitaAction(a), held[a]);
	}
}

}

void VitaInput_Poll()
{
	if (!g_initialized) StartSampling();

	FollowCursorMovedByFrontTouch();

	SceCtrlData pad{};
	sceCtrlPeekBufferPositive(0, &pad, 1);

	bool const rearMoved  = VitaUserSettings_Get().rearTouch && MoveCursorWithRearPad();
	bool const stickMoved = MoveCursorWithStick(pad);
	if (rearMoved || stickMoved)
	{
		ClampCursorToScreen();
		SendMouseMove();
	}

	bool held[VITA_ACTION_COUNT] = {};
	AddButtonActions(pad, held);
	AddScrollStickActions(pad, held);
	DispatchActions(held);
}
