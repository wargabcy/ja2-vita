#include "VitaInput.h"

#include "Input.h"
#include "UILayout.h"

#include <SDL3/SDL.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>

#include <algorithm>
#include <cstdlib>

namespace {

constexpr float REAR_PAD_SENSITIVITY = 0.75f;
constexpr int   STICK_CENTER         = 128;
constexpr int   STICK_DEADZONE       = 24;
constexpr float STICK_CURSOR_SPEED   = 0.06f;
constexpr int   STICK_SCROLL_THRESHOLD = 64;

struct KeyBinding
{
	SDL_Keycode key;
	SDL_Keymod  mod;
};

enum HeldKey { HELD_SPACE, HELD_SHIFT_SPACE, HELD_ESCAPE, HELD_END_TURN, HELD_UP, HELD_DOWN, HELD_LEFT, HELD_RIGHT, HELD_COUNT };

constexpr KeyBinding KEY_BINDINGS[HELD_COUNT] = {
	{ SDLK_SPACE,  SDL_KMOD_NONE   },
	{ SDLK_SPACE,  SDL_KMOD_LSHIFT },
	{ SDLK_ESCAPE, SDL_KMOD_NONE   },
	{ SDLK_D,      SDL_KMOD_NONE   },
	{ SDLK_UP,     SDL_KMOD_NONE   },
	{ SDLK_DOWN,   SDL_KMOD_NONE   },
	{ SDLK_LEFT,   SDL_KMOD_NONE   },
	{ SDLK_RIGHT,  SDL_KMOD_NONE   },
};

bool  g_initialized = false;
bool  g_keyHeld[HELD_COUNT] = {};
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

void SetKeyHeld(HeldKey which, bool held)
{
	if (g_keyHeld[which] == held) return;
	g_keyHeld[which] = held;
	SendKey(KEY_BINDINGS[which].key, KEY_BINDINGS[which].mod, held);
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

bool MoveCursorWithLeftStick(SceCtrlData const& pad)
{
	int const dx = StickOffset(pad.lx);
	int const dy = StickOffset(pad.ly);
	g_cursorX += dx * STICK_CURSOR_SPEED;
	g_cursorY += dy * STICK_CURSOR_SPEED;
	return dx != 0 || dy != 0;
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

void ScrollMapWithDpadAndRightStick(SceCtrlData const& pad)
{
	int const rx = pad.rx - STICK_CENTER;
	int const ry = pad.ry - STICK_CENTER;
	SetKeyHeld(HELD_UP,    (pad.buttons & SCE_CTRL_UP)    || ry < -STICK_SCROLL_THRESHOLD);
	SetKeyHeld(HELD_DOWN,  (pad.buttons & SCE_CTRL_DOWN)  || ry >  STICK_SCROLL_THRESHOLD);
	SetKeyHeld(HELD_LEFT,  (pad.buttons & SCE_CTRL_LEFT)  || rx < -STICK_SCROLL_THRESHOLD);
	SetKeyHeld(HELD_RIGHT, (pad.buttons & SCE_CTRL_RIGHT) || rx >  STICK_SCROLL_THRESHOLD);
}

}

void VitaInput_Poll()
{
	if (!g_initialized) StartSampling();

	FollowCursorMovedByFrontTouch();

	SceCtrlData pad{};
	sceCtrlPeekBufferPositive(0, &pad, 1);

	bool const rearMoved  = MoveCursorWithRearPad();
	bool const stickMoved = MoveCursorWithLeftStick(pad);
	if (rearMoved || stickMoved)
	{
		ClampCursorToScreen();
		SendMouseMove();
	}

	SetMouseButtonHeld(g_leftHeld,  SDL_BUTTON_LEFT,  pad.buttons & SCE_CTRL_LTRIGGER);
	SetMouseButtonHeld(g_rightHeld, SDL_BUTTON_RIGHT, pad.buttons & SCE_CTRL_RTRIGGER);

	SetKeyHeld(HELD_SPACE,       pad.buttons & SCE_CTRL_CROSS);
	SetKeyHeld(HELD_SHIFT_SPACE, pad.buttons & SCE_CTRL_CIRCLE);
	SetKeyHeld(HELD_ESCAPE,      pad.buttons & SCE_CTRL_START);
	SetKeyHeld(HELD_END_TURN,    pad.buttons & SCE_CTRL_SELECT);

	ScrollMapWithDpadAndRightStick(pad);
}
