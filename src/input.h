#ifndef RFK_INPUT_H
#define RFK_INPUT_H

#include <atari/types.h>

extern volatile char joystick, keycode;

#define INPUT_KEY_NONE		64

#define INPUT_KEY_C			0x12
#define INPUT_KEY_P			0x0a
#define INPUT_KEY_L			0x00
#define INPUT_KEY_SEMI		0x02
#define INPUT_KEY_PERIOD	0x22
#define INPUT_KEY_SPACE		0x21

extern volatile byte input_ev;
extern byte input_title;

void input_poll(void);

#pragma compile("input.c")

#endif
