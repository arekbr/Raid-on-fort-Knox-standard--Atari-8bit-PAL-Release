#include "input.h"
#include <atari/pia.h>
#include <atari/gtia.h>
#include <atari/pokey.h>
#include <atari/os.h>

volatile char joystick = 0xff;

static volatile char gk_last = INPUT_KEY_NONE;
static volatile char gk_start;
byte input_title;
volatile byte input_ev;

void input_poll(void)
{
	// Port 1 uses the low nibble. A cleared bit means a pressed direction.
	byte p = pia.porta;
	byte j = 0xe0 | (p & 0x0f);
	if (gtiar.trig[0] & 1)
		j |= 0x10;
	joystick = j;

	// KBCODE holds the previous key after release. SKSTAT tells us when it is down.
	byte sk = pokeyr.skstat;
	byte kc = pokeyr.kbcode;
	keycode = (sk & 0x04) ? INPUT_KEY_NONE : (kc & 0x3f);

	os_atract = 0;

	// Catch short presses during the title delay. Holding Space advances only once.
	byte r = 0;
	byte s = ~gtiar.consol & CONSOL_START;
	if (s != gk_start)
	{
		gk_start = s;
		if (s)
			r = 0x85;
	}
	byte k = keycode;
	if (k != gk_last)
	{
		gk_last = k;
		if (k == INPUT_KEY_SPACE && !r)
			r = 0x20;
	}

	// Start takes precedence over Space when both arrive together.
	if (input_title && !(j & 0x10))
		r = 0x85;
	if (r && !input_ev)
		input_ev = r;
}
