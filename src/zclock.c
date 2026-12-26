#include "zclock.h"
#include "logic.h"
#include <atari/os.h>
#include <atari/antic.h>

// A PAL frame has 312 lines. Keep fractional lines in units of 1/256
// to follow the VIC-20 game clock independently of the 50 Hz display.
// PER sets the game tick and SW sets the step of a sound sweep.
#define PER_L 259
#define PER_F 57
#define SW_L 18
#define SW_F 36
#define GAP_FRAMES 120

byte zc_now_f, zc_now_g;
word zc_now_l;
byte zc_nx_f, zc_nx_g, zc_nx_fr;
word zc_nx_l;
byte zc_hgap;

byte zc_lp_f, zc_lp_g;

byte zc_sw_f, zc_sw_g, zc_sw_fr;
word zc_sw_l;

// RTCLOK advances during vertical blank at line 248. VCOUNT counts pairs
// of scan lines. Retry if the OS updated the clock between our reads.
void zc_now(void)
{
	byte f, g, v;
	for (;;)
	{
		f = os_rtclok[2];
		g = os_rtclok[1];
		v = antic.vcount;
		if (f != os_rtclok[2])
			continue;
		if (v == 124)
			continue;
		break;
	}
	zc_now_f = f;
	zc_now_g = g;
	if (v >= 124)
		zc_now_l = (word)(byte)(v - 124) << 1;
	else
		zc_now_l = ((word)v << 1) + 64;
}

__noinline void zc_adv(void)
{
	byte c = zc_nx_fr;
	zc_nx_fr += PER_F;
	zc_nx_l += PER_L;
	if (zc_nx_fr < c)
		zc_nx_l++;
	if (zc_nx_l >= 312)
	{
		zc_nx_l -= 312;
		if (!++zc_nx_f)
			zc_nx_g++;
	}
}

void zc_start(void)
{
	zc_now();
	zc_nx_f = zc_now_f;
	zc_nx_g = zc_now_g;
	zc_nx_l = zc_now_l;
	zc_nx_fr = 0;
	zc_lp_f = zc_now_f;
	zc_lp_g = zc_now_g;
	zc_hgap = 0;
	zc_adv();
}

__noinline void zc_sample(void)
{
	zc_now();
	byte dl = zc_now_f - zc_lp_f;
	byte dh = zc_now_g - zc_lp_g;
	if (zc_now_f < zc_lp_f)
		dh--;
	if (dh || dl >= GAP_FRAMES)
	{
		if (zc_hgap != 255)
			zc_hgap++;
	}
	zc_lp_f = zc_now_f;
	zc_lp_g = zc_now_g;
}

__noinline bool zc_due(void)
{
	byte dl = zc_now_f - zc_nx_f;
	byte dh = zc_now_g - zc_nx_g;
	if (zc_now_f < zc_nx_f)
		dh--;
	if (dh & 0x80)
		return false;
	if (dh | dl)
		return true;
	return zc_now_l >= zc_nx_l;
}

// The tick handler runs on every deadline. Use A and X only to decrement
// the four timers without touching the zero-page state of the main loop.
__noinline void zc_tick(void)
{
	__asm volatile
	{
		lda tick_mask
		beq .go
		lda #1
		sta tick_late
		bne .out
.go:	inc jiffy
		ldx #3
.l1:	lda tm, x
		beq .l2
		dec tm, x
.l2:	dex
		bpl .l1
.out:
	}
}

void zc_sweep_begin(void)
{
	zc_now();
	zc_sw_f = zc_now_f;
	zc_sw_g = zc_now_g;
	zc_sw_l = zc_now_l;
	zc_sw_fr = 0;
}

void zc_sweep_next(void)
{
	byte c = zc_sw_fr;
	zc_sw_fr += SW_F;
	zc_sw_l += SW_L;
	if (zc_sw_fr < c)
		zc_sw_l++;
	if (zc_sw_l >= 312)
	{
		zc_sw_l -= 312;
		if (!++zc_sw_f)
			zc_sw_g++;
	}
}

bool zc_sweep_reached(void)
{
	zc_now();
	byte dl = zc_now_f - zc_sw_f;
	byte dh = zc_now_g - zc_sw_g;
	if (zc_now_f < zc_sw_f)
		dh--;
	if (dh & 0x80)
		return false;
	if (dh | dl)
		return true;
	return zc_now_l >= zc_sw_l;
}
