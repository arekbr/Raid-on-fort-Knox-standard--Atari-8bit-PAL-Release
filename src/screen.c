#include "screen.h"
#include "logic.h"
#include "../build/font.h"
#include <atari/atari.h>
#include <atari/dlist.h>

// The last eight fixed slots hold lowercase letters for the credits.
#define FONT_POOL_FIRST 80
#define CHACT_VALUE	0x00

static volatile byte scr_dl[32];
#pragma align(scr_dl, 1024)
volatile byte rofk_gs_st;

// Eight pages of animation data, one per glyph row, indexed by character code.
const byte gs_glyphs[2048] = {
#embed "../build/glyphs.bin"
};

// Offsets to the trailing cell of an actor, low bytes then high bytes.
// The order must match backofs in logic.c.
static const signed char cand_bo[8] = {22, 1, -1, -22, 0, 0, -1, -1};

// Fixed cells for lives, score, vaults and the timer, in a 22-column grid.
static const word rofk_cells[] = {
	0, 1, 2, 3,
	12, 13, 14, 15, 16,
	202, 203, 204, 246, 247, 248, 290, 291, 292,
	463, 464, 465, 466, 467, 468, 469, 470, 471, 472,
	473, 474, 475, 476, 477, 478, 479, 480, 481, 482
};

#define ROFK_GUARD(g)	{ &gpos[g], &gdir[g] }
static const struct GSActor rofk_act[8] = {
	{ &pp, &pdir },
	ROFK_GUARD(0), ROFK_GUARD(1), ROFK_GUARD(2), ROFK_GUARD(3),
	ROFK_GUARD(4), ROFK_GUARD(5), ROFK_GUARD(6)
};

static const struct GSList rofk_list = {
	rofk_cells, sizeof(rofk_cells) / sizeof(rofk_cells[0]),
	rofk_act, 1, 7, &nguards, cand_bo, cand_bo + 4, 4
};

extern byte rofk_gen[2400];

static const struct GScreen rofk_scr = {
	GS_DYN, SCR_X0, 0, font_code_slot, font_fixed, FONT_POOL_FIRST, 0x20,
	&rofk_list, rofk_gen, sizeof(rofk_gen)
};

void screen_init(void)
{
	os_sdmctl = 0;
	rofk_gs_st = gs_init(&rofk_scr);

	volatile byte *p = scr_dl;
	p = dl_blank(p, 24);
	p = dl_lms(p, DL_MODE2, gs_mem);
	p = dl_mode(p, DL_MODE2, SCR_ROWS);
	dl_jvb(p, scr_dl);

	os_chbas = (byte)((word)gs_font >> 8);
	os_chact = CHACT_VALUE;
	antic.chbase = (byte)((word)gs_font >> 8);
	antic.chactl = CHACT_VALUE;
	os_color[1] = 0x0e;
	os_color[2] = 0x94;
	os_color[4] = 0x00;
	dl_set(scr_dl);
	os_sdmctl = DMACTL_DLIST | DMACTL_PF_NORMAL;
}
