#ifndef RFK_LOGIC_H
#define RFK_LOGIC_H

#define SFX_NONE 0
#define SFX_STEP 1
#define SFX_PICKUP 2
#define SFX_DEPOSIT 3
#define SFX_DEATH 4
#define SFX_BONUS 5
#define SFX_OVER 6

#include "zclock.h"

extern volatile char jiffy, tm[4];
extern volatile char tick_mask, tick_late;

// The renderer reads the positions and directions of all active actors.
extern char shadow[506];
extern char *pp, *gpos[8];
extern char pdir, gdir[8], nguards;

#define CELL(r, c) (shadow + (unsigned)((r) * 22 + (c)))
#define MAZE_PACKED 45

void logic_main(void);

void ui_splash(void);
void ui_title(void);
void ui_level_start(void);
void ui_bonus(void);
void ui_death_step(char x);
void ui_over(void);
void ui_idle(void);
void ui_count_step(void);
void ui_getin(void);

#pragma compile("logic.c")

#endif
