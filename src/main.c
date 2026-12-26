// Raid on Fort Knox - Standard Edition for Atari XL/XE (PAL)
// Original VIC-20 game developed by John Moynihan. (C) Commodore 1982.
// Built with Oscar64 by drmortalwombat and contributors.

#pragma stacksize(512)
#pragma heapsize(0)

// INIT switches out BASIC before the loader reaches $A000. Keep $BC00-$BFFF
// free for the OS screen after RESET. The renderer emits its code at $9600.
#pragma section(wdata, 0)
#pragma section(gencode, 0)
#pragma region(main, 0x2080, 0x9600, , , { code, data, heap, stack })
#pragma region(gen, 0x9600, 0xa000, , , { gencode })
#pragma region(bwin, 0xa000, 0xbc00, , , { wdata, bss })

#include "logic.h"
#include "eng_time.h"
#include "input.h"
#include "screen.h"
#include "vsnd_pokey.h"

#pragma compile("maps.c")

#pragma bss(gencode)
byte rofk_gen[2400];
#pragma bss(bss)

__noinline void ui_splash(void)
{
	gs_blit();
}

__noinline void ui_title(void)
{
	// Discard any event left over from the previous game or splash screen.
	input_ev = 0;
	input_title = 1;
	gs_blit();
}

__noinline void ui_bonus(void)
{
	gs_blit();
}

__noinline void ui_death_step(char x)
{
	gs_blit();
}

__noinline void ui_over(void)
{
	gs_blit();
}

__noinline void ui_level_start(void)
{
	input_title = 0;
	gs_blit();
	eng_poll();
}

// During play only the score, vaults, time bar and moving actors can change.
__noinline void ui_idle(void)
{
	eng_poll1();
	gs_blit_list();
}

static byte cs_n;
__noinline void ui_count_step(void)
{
	eng_poll();
	// Show every eighth point while converting the remaining time into score.
	if (!(++cs_n & 7))
		gs_blit();
}

// Return one event in A. The caller keeps its loop counter in zero page,
// so this routine must avoid the compiler's zero-page temporaries.
void ui_getin(void)
{
	__asm volatile {
		lda input_ev
		ldx #0
		stx input_ev
	}
}

int main(void)
{
	screen_init();
	vp_init();
	zc_start();
	logic_main();
	return 0;
}
