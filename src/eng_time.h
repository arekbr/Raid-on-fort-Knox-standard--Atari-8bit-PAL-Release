#ifndef RFK_ENG_TIME_H
#define RFK_ENG_TIME_H

#include <atari/types.h>

void eng_poll(void);
void eng_poll1(void);

extern word et_exec, et_late, et_drop;

#pragma compile("eng_time.c")

#endif
