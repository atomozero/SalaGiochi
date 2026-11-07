/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */
#ifndef GAMEPAD_H
#define GAMEPAD_H


#include <OS.h>

#include <atomic>


class BJoystick;


/*!	The first game controller found, read on a thread of its own.

	Buttons() returns its state as a mask of RETRO_DEVICE_ID_JOYPAD_* bits,
	by position as the RetroPad has them (its B at the bottom, A on the
	right, Y on the left, X on top), which is how the cores expect them:
	on an Xbox pad the A button is the RetroPad B. Analog() gives the sticks
	as RETRO_DEVICE_ANALOG wants them.
*/
class Gamepad {
public:
	enum {
		kLeftStick = 0,
		kRightStick = 1
	};

								Gamepad();
								~Gamepad();

			uint32				Buttons() const { return fButtons; }
			int16				Analog(int32 stick, int32 axis) const;

			// what confirms and goes back in the menus: the bottom and
			// the right button on a modern pad, A and B on an old one
			uint32				ConfirmButton() const { return fConfirm; }
			uint32				BackButton() const { return fBack; }

private:
	static	status_t			_ThreadEntry(void* data);
			void				_Run();
			bool				_Open();
			void				_Read();

			BJoystick*			fJoystick;
			bool				fModern;
			std::atomic<uint32>	fButtons;
			std::atomic<int16>	fAnalog[4];
			std::atomic<uint32>	fConfirm;
			std::atomic<uint32>	fBack;
			uint32				fStickDirections;
			std::atomic<bool>	fQuit;
			thread_id			fThread;
};


#endif	// GAMEPAD_H
