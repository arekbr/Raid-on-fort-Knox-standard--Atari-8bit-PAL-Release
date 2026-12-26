#ifndef RFK_ZCLOCK_H
#define RFK_ZCLOCK_H

#include <atari/types.h>

void zc_start(void);
void zc_sample(void);
bool zc_due(void);
void zc_adv(void);
void zc_tick(void);

void zc_sweep_begin(void);
void zc_sweep_next(void);
bool zc_sweep_reached(void);

#pragma compile("zclock.c")

#endif
