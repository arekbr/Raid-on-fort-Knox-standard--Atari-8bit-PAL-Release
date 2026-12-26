#ifndef RFK_SCREEN_H
#define RFK_SCREEN_H

#include <atari/types.h>

#define SCR_ROWS	23
#define SCR_X0		9

extern char shadow[506];

extern volatile byte rofk_gs_st;

void screen_init(void);

#pragma compile("screen.c")

#include <atari/gscreen.h>

#endif
