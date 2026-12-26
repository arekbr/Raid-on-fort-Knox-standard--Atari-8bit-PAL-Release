#ifndef RFK_VSND_POKEY_H
#define RFK_VSND_POKEY_H

#include <atari/types.h>

extern volatile char vsnd[5];

void vp_init(void);
void vp_sync(void);

#pragma compile("vsnd_pokey.c")

#endif
