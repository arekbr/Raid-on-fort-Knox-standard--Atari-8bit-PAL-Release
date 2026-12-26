// Poll input and update the clock before committing any changed sound registers.
#include "eng_time.h"
#include "logic.h"
#include "input.h"
#include "vsnd_pokey.h"

word et_exec, et_late, et_drop;

static void et_one(void)
{
	zc_adv();
	if (tick_mask)
	{
		if (tick_late)
			et_drop++;
		else
			et_late++;
	}
	else
		et_exec++;
	zc_tick();
}

__noinline void eng_poll(void)
{
	input_poll();
	zc_sample();
	while (zc_due())
		et_one();
	vp_sync();
}

// Allow one game tick per pass. During the score countdown, consume all
// pending deadlines but remember only one tick for when play resumes.
__noinline void eng_poll1(void)
{
	input_poll();
	zc_sample();
	if (zc_due())
	{
		et_one();
		if (tick_mask)
			while (zc_due())
				et_one();
	}
	vp_sync();
}
