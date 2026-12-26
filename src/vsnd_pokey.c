// POKEY channels 3 and 4 play the low voices. Channels 1 and 2 form a
// 16-bit pair shared by the high voice and the noise envelope.
#include <atari/pokey.h>
#include "vsnd_pokey.h"
#include "../build/pitch.h"

#define R_AUDF1 0
#define R_AUDF2 2
#define R_AUDC2 3
#define R_AUDF3 4
#define R_AUDC3 5
#define R_AUDF4 6
#define R_AUDC4 7
#define R_AUDCTL 8

#define VP_AUDCTL 0x51
#define POKEY_NOISE_AUDC 0x80

static byte sh[9];
static byte last[5];
static byte cur[5];
static byte pk_o, pk_v;

// Keep a software copy of the write-only registers and skip redundant writes.
static void vp_put(void)
{
	if (sh[pk_o] == pk_v)
		return;
	sh[pk_o] = pk_v;
	((volatile byte *)&pokey)[pk_o] = pk_v;
}

#define PUT(o, v) (pk_o = (o), pk_v = (v), vp_put())

void vp_init(void)
{
	byte i;
	for (i = 0; i < 9; i++)
		sh[i] = 0xff;
	for (i = 0; i < 5; i++)
		last[i] = 0;
	PUT(R_AUDCTL, VP_AUDCTL);
	for (i = 0; i < 4; i++)
		PUT(2 * i + 1, 0);
	for (i = 0; i < 4; i++)
		PUT(2 * i, 0);
}

void vp_sync(void)
{
	byte i, ch = 0, vol, x;
	for (i = 0; i < 5; i++)
	{
		cur[i] = (byte)vsnd[i];
		if (cur[i] != last[i])
			ch |= 1 << i;
	}
	if (!ch)
		return;
	for (i = 0; i < 5; i++)
		last[i] = cur[i];
	vol = cur[4] & 15;

	x = cur[0];
	if (x & 0x80)
	{
		byte f = pokey_bass[x & 0x7f];
		PUT(R_AUDF3, f);
		PUT(R_AUDC3, AUDC_PURE_TONE | vol);
	}
	else
		PUT(R_AUDC3, 0);

	x = cur[1];
	if (x & 0x80)
	{
		byte f = pokey_alt[x & 0x7f];
		PUT(R_AUDF4, f);
		PUT(R_AUDC4, AUDC_PURE_TONE | vol);
	}
	else
		PUT(R_AUDC4, 0);

	x = cur[3];
	if (x & 0x80)
	{
		x &= 0x7f;
		PUT(R_AUDF1, pokey_pair_lo[x]);
		PUT(R_AUDF2, pokey_pair_hi[x]);
		PUT(R_AUDC2, POKEY_NOISE_AUDC | vol);
	}
	else
	{
		x = cur[2];
		if (x & 0x80)
		{
			x &= 0x7f;
			PUT(R_AUDF1, pokey_pair_lo[x]);
			PUT(R_AUDF2, pokey_pair_hi[x]);
			PUT(R_AUDC2, AUDC_PURE_TONE | vol);
		}
		else
			PUT(R_AUDC2, 0);
	}
}
