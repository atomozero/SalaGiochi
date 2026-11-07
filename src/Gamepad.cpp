/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */


#include "Gamepad.h"

#include <math.h>
#include <stdlib.h>

#include <Joystick.h>

#include "libretro.h"


static inline uint32
bit(uint32 id)
{
	return 1U << id;
}


// A pad with two sticks and two analog triggers is laid out as the Xbox
// one (and the HID gamepads after it): A B X Y, LB RB, View Menu, then the
// clicks of the sticks. The RetroPad goes by position: the bottom button
// is its B, the right one its A.
static const uint32 kModernButtons[] = {
	RETRO_DEVICE_ID_JOYPAD_B,		// A, bottom
	RETRO_DEVICE_ID_JOYPAD_A,		// B, right
	RETRO_DEVICE_ID_JOYPAD_Y,		// X, left
	RETRO_DEVICE_ID_JOYPAD_X,		// Y, top
	RETRO_DEVICE_ID_JOYPAD_L,		// LB
	RETRO_DEVICE_ID_JOYPAD_R,		// RB
	RETRO_DEVICE_ID_JOYPAD_SELECT,	// View
	RETRO_DEVICE_ID_JOYPAD_START,	// Menu
	RETRO_DEVICE_ID_JOYPAD_L3,		// left stick pressed
	RETRO_DEVICE_ID_JOYPAD_R3,		// right stick pressed
};

// Cheap pads differ; this order fits most SNES style ones.
static const uint32 kClassicButtons[] = {
	RETRO_DEVICE_ID_JOYPAD_A,
	RETRO_DEVICE_ID_JOYPAD_B,
	RETRO_DEVICE_ID_JOYPAD_X,
	RETRO_DEVICE_ID_JOYPAD_Y,
	RETRO_DEVICE_ID_JOYPAD_L,
	RETRO_DEVICE_ID_JOYPAD_R,
	RETRO_DEVICE_ID_JOYPAD_SELECT,
	RETRO_DEVICE_ID_JOYPAD_START,
	RETRO_DEVICE_ID_JOYPAD_SELECT,
	RETRO_DEVICE_ID_JOYPAD_START,
};

// a stick has to go this far to count as a direction, and come back under
// the second value to let it go, so that it does not flicker on the edge
static const float kDirectionOn = 0.5f;
static const float kDirectionOff = 0.35f;
// what a resting stick may read
static const float kDeadZone = 0.18f;
// a trigger at rest reads -32768, pressed fully 32767
static const int16 kTriggerOn = 0;


Gamepad::Gamepad()
	:
	fJoystick(NULL),
	fModern(false),
	fButtons(0),
	fConfirm(RETRO_DEVICE_ID_JOYPAD_A),
	fBack(RETRO_DEVICE_ID_JOYPAD_B),
	fStickDirections(0),
	fQuit(false),
	fThread(-1)
{
	for (int32 i = 0; i < 4; i++)
		fAnalog[i] = 0;
	fThread = spawn_thread(_ThreadEntry, "gamepad", B_DISPLAY_PRIORITY,
		this);
	if (fThread >= 0)
		resume_thread(fThread);
}


Gamepad::~Gamepad()
{
	fQuit = true;
	if (fThread >= 0) {
		status_t result;
		wait_for_thread(fThread, &result);
	}
	delete fJoystick;
}


int16
Gamepad::Analog(int32 stick, int32 axis) const
{
	if (stick < 0 || stick > 1 || axis < 0 || axis > 1)
		return 0;
	return fAnalog[stick * 2 + axis];
}


status_t
Gamepad::_ThreadEntry(void* data)
{
	((Gamepad*)data)->_Run();
	return B_OK;
}


bool
Gamepad::_Open()
{
	BJoystick* joystick = new BJoystick;
	int32 count = joystick->CountDevices();
	for (int32 i = 0; i < count; i++) {
		char name[B_OS_NAME_LENGTH];
		if (joystick->GetDeviceName(i, name, sizeof(name)) != B_OK)
			continue;
		if (joystick->Open(name, true) >= B_OK) {
			fJoystick = joystick;
			fModern = joystick->CountAxes() >= 6
				&& joystick->CountButtons() >= 8;
			fConfirm = fModern ? RETRO_DEVICE_ID_JOYPAD_B
				: RETRO_DEVICE_ID_JOYPAD_A;
			fBack = fModern ? RETRO_DEVICE_ID_JOYPAD_A
				: RETRO_DEVICE_ID_JOYPAD_B;
			fStickDirections = 0;
			return true;
		}
	}
	delete joystick;
	return false;
}


void
Gamepad::_Run()
{
	bigtime_t lastLook = 0;
	while (!fQuit) {
		if (fJoystick == NULL) {
			// look for a controller plugged in now and then
			fButtons = 0;
			for (int32 i = 0; i < 4; i++)
				fAnalog[i] = 0;
			if (system_time() - lastLook > 2000000) {
				lastLook = system_time();
				if (_Open())
					continue;
			}
			snooze(100000);
			continue;
		}

		if (fJoystick->Update() != B_OK) {
			delete fJoystick;
			fJoystick = NULL;
			continue;
		}

		_Read();
		snooze(8000);
	}
}


/*!	A stick with its dead zone taken out, round rather than square, and
	scaled back to the whole range outside it.
*/
static void
stick_value(int16 rawX, int16 rawY, float* _x, float* _y)
{
	float x = rawX / 32768.0f;
	float y = rawY / 32768.0f;
	float length = sqrtf(x * x + y * y);
	if (length < kDeadZone) {
		*_x = *_y = 0;
		return;
	}
	float scale = fminf(1.0f, (length - kDeadZone) / (1.0f - kDeadZone))
		/ length;
	*_x = x * scale;
	*_y = y * scale;
}


static int16
to_analog(float value)
{
	return (int16)fmaxf(-32767.0f, fminf(32767.0f, value * 32767.0f));
}


void
Gamepad::_Read()
{
	const uint32* map = fModern ? kModernButtons : kClassicButtons;
	const int32 mapCount = fModern ? B_COUNT_OF(kModernButtons)
		: B_COUNT_OF(kClassicButtons);

	uint32 buttons = 0;
	uint32 values = fJoystick->ButtonValues();
	int32 buttonCount = fJoystick->CountButtons();
	for (int32 i = 0; i < buttonCount && i < mapCount; i++) {
		if ((values & (1U << i)) != 0)
			buttons |= bit(map[i]);
	}

	int16 axes[16] = {};
	int32 axisCount = fJoystick->CountAxes();
	if (axisCount > 16)
		axisCount = 16;
	if (axisCount >= 2 && fJoystick->GetAxisValues(axes) != B_OK)
		axisCount = 0;

	float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
	if (axisCount >= 2)
		stick_value(axes[0], axes[1], &leftX, &leftY);
	if (fModern && axisCount >= 4)
		stick_value(axes[2], axes[3], &rightX, &rightY);
	fAnalog[0] = to_analog(leftX);
	fAnalog[1] = to_analog(leftY);
	fAnalog[2] = to_analog(rightX);
	fAnalog[3] = to_analog(rightY);

	// the left stick is the cross too
	struct { float value; bool negative; uint32 id; } directions[] = {
		{ leftX, true, RETRO_DEVICE_ID_JOYPAD_LEFT },
		{ leftX, false, RETRO_DEVICE_ID_JOYPAD_RIGHT },
		{ leftY, true, RETRO_DEVICE_ID_JOYPAD_UP },
		{ leftY, false, RETRO_DEVICE_ID_JOYPAD_DOWN },
	};
	for (const auto& direction : directions) {
		float amount = direction.negative ? -direction.value : direction.value;
		bool wasOn = (fStickDirections & bit(direction.id)) != 0;
		if (amount > (wasOn ? kDirectionOff : kDirectionOn))
			fStickDirections |= bit(direction.id);
		else
			fStickDirections &= ~bit(direction.id);
	}
	buttons |= fStickDirections;

	// the analog triggers are L2 and R2
	if (fModern && axisCount >= 6) {
		if (axes[4] > kTriggerOn)
			buttons |= bit(RETRO_DEVICE_ID_JOYPAD_L2);
		if (axes[5] > kTriggerOn)
			buttons |= bit(RETRO_DEVICE_ID_JOYPAD_R2);
	}

	uint8 hats[4] = {};
	if (fJoystick->CountHats() > 0 && fJoystick->GetHatValues(hats) == B_OK) {
		// 1 is up, then clockwise in steps of 45 degrees
		static const uint32 kUp = bit(RETRO_DEVICE_ID_JOYPAD_UP);
		static const uint32 kDown = bit(RETRO_DEVICE_ID_JOYPAD_DOWN);
		static const uint32 kLeft = bit(RETRO_DEVICE_ID_JOYPAD_LEFT);
		static const uint32 kRight = bit(RETRO_DEVICE_ID_JOYPAD_RIGHT);
		static const uint32 kHat[] = { 0, kUp, kUp | kRight, kRight,
			kDown | kRight, kDown, kDown | kLeft, kLeft, kUp | kLeft };
		if (hats[0] < B_COUNT_OF(kHat))
			buttons |= kHat[hats[0]];
	}

	fButtons = buttons;
}
