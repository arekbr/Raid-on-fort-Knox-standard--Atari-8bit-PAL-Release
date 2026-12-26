#include "logic.h"
#include "input.h"
#include "eng_time.h"
#include "../build/tables.h"

#define TEXT_BONUS_ROW 10
#define TEXT_BONUS_COL 5
#define TEXT_BONUS_LEN 10
#define TEXT_OVER_ROW 10
#define TEXT_OVER_COL 6
#define TEXT_OVER_LEN 9

static const char scr_splash[506] = {
#embed "../build/splash.bin"
};

static const char scr_title[506] = {
#embed "../build/title.bin"
};

static const char scr_anchor[506] = {
#embed "../build/frame.bin"
};

#define TILE_SPACE 0x20
#define TILE_WALL 0x5c
#define TILE_HALF 0x57
#define TILE_GOLD 0x51
#define TILE_LIFE 0x80

#define COL_PLAYER 6
#define COL_CARRY 5

#define LONG_DELAY_JIFFIES 18

// Direction indices are shared by movement, input and animation.
// They run in the order up, left, right, down.
static const signed char dirofs[4] = {-22, -1, 1, 22};
static const signed char backofs[4] = {22, 1, -1, -22};

static const char keytab[4] = {INPUT_KEY_P, INPUT_KEY_L, INPUT_KEY_SEMI, INPUT_KEY_PERIOD};

char shadow[506];
volatile char vsnd[5];
volatile char sfx_req;
volatile char jiffy;
volatile char keycode = INPUT_KEY_NONE;
volatile char tick_mask;
volatile char tick_late;

volatile char demo_on;
volatile char demo_abort;
volatile char demo_joy = 0xff;

volatile char tm[4];

char *pp;
volatile char player_color;
char *gpos[8];
char gdir[8];
char gphase[8];
char carry;
char pcount;
char pdir;
signed char lives;  // Spare lives. Zero means the last life is in play.
char maze_index;
char vault_index;
char vault[3];
char sirenlen;
char sirenpos;
char extra_latch;

char bar;
char level;
char gspeed;
char barperiod;
char digit;
char nguards;

// The two five-digit scores live in the title text. Its first byte
// overlaps the units digit of the current score.
char score_line[26];

// Time stamps record the last animation step for each actor.
char p_jiffy;
char g_jiffy[8];
#define SCORE score_line
#define LINE (score_line + 4)
#define LASTS (score_line + 8)
#define HISCORE (score_line + 16)

static char getin_result;

enum { F_NONE, F_DEATH, F_NEXT };
static char flow;

static void late_tick(void)
{
	jiffy++;
	if (tm[0])
		tm[0]--;
	if (tm[1])
		tm[1]--;
	if (tm[2])
		tm[2]--;
	if (tm[3])
		tm[3]--;
}

static void snd_tone(char v, char val)
{
	vsnd[v] = val;
}

static void snd_noise(char val)
{
	vsnd[3] = val;
}

static inline void snd_vol(char v)
{
	vsnd[4] = v;
}

__noinline void long_delay(void)
{
	eng_poll();
	for (char n = LONG_DELAY_JIFFIES; n; n--)
	{
		if (demo_abort || (input_title && input_ev))
			return;
		char j = jiffy;
		while (jiffy == j)
			ui_idle();
	}
}

__noinline void sweep_begin(void)
{
	zc_sweep_begin();
}

__noinline void sweep_delay(void)
{
	zc_sweep_next();
	do
		eng_poll();
	while (!zc_sweep_reached());
}

static void draw_screen(const char *src)
{
	char *d = CELL(0, 0);
	for (char y = 0; y < 23; y++)
	{
		for (char x = 0; x < 22; x++)
			d[x] = src[x];
		d += 22;
		src += 22;
	}
}

static void clear_window(void)
{
	char *d = CELL(0, 0);
	for (char y = 0; y < 23; y++)
	{
		for (char x = 0; x < 22; x++)
			d[x] = TILE_SPACE;
		d += 22;
	}
}

static void draw_lives(void)
{
	char *d = CELL(0, 0);
	for (signed char x = lives; x >= 0; x--)
		d[x] = TILE_LIFE;
}

// Draw from right to left. A full gold tile holds two bars.
static void draw_vaults(void)
{
	vault_index = 0;
	do
	{
		char *p = CELL(9 + 2 * vault_index, 6);
		char x = vault[vault_index];
		for (char j = 0; j < 3; j++)
		{
			char t;
			if (x == 0)
				t = TILE_SPACE;
			else if (x == 1)
			{
				t = TILE_HALF;
				x = 0;
			}
			else
			{
				t = TILE_GOLD;
				x -= 2;
			}
			*p-- = t;
		}
		vault_index++;
	} while (vault_index < 3);
}

static void draw_bar(void)
{
	char n = bar >> 3;
	char *b = CELL(21, 0);
	for (char x = n; x; x--)
		b[x] = TILE_WALL;
	b[n + 1] = barparts[bar & 7];
}

static void draw_score(void)
{
	char *d = CELL(0, 12);
	for (signed char x = 4; x >= 0; x--)
		d[x] = SCORE[x];
}

static void put_text(const char *t, char len, char row, char col)
{
	char *d = CELL(row, col);
	for (char i = 0; i < len; i++)
		d[i] = t[i];
}

// Digits are screen codes. A carry into the thousands column awards
// the extra life once per game, including when a bonus crosses 1,000.
static void score_inc(signed char x)
{
	for (;;)
	{
		SCORE[x]++;
		if (SCORE[x] != 0x3a)
			return;
		SCORE[x] = 0x30;
		x--;
		if (x < 0)
			return;
		if (x == 1 && !extra_latch)
		{
			lives++;
			draw_lives();
			extra_latch = 1;
		}
	}
}

// Each animation phase spans the leading and trailing cells of an actor.
static void player_anim(char phase)
{
	char idx = (char)(phase << 1) + animbase[pdir];
	char first = panim[idx];
	char second = panim[(char)(idx + 1)];
	*pp = first;
	char *b = pp + backofs[pdir];
	*b = second;
	if (!(pcount & 3))
	{
		snd_vol(15);
		snd_tone(0, 0x80);
		sfx_req = SFX_STEP;
	}
	else
		snd_tone(0, 0x00);
	pcount--;
	p_jiffy = jiffy;
}

static void sweep_setup(void)
{
	sweep_begin();
	snd_vol(15);
	snd_tone(0, 0x0f);
	snd_tone(1, 0x0f);
	snd_tone(2, 0x0f);
}

static void pickup_sound(void)
{
	sweep_setup();

	for (char x = 0x80; x; x++)
	{
		snd_noise(x);
		sweep_delay();
	}
	snd_noise(0);
}

static void deposit_sound(void)
{
	sweep_setup();

	snd_noise(0);
	sweep_delay();
	for (char x = 0xff; x >= 0x80; x--)
	{
		snd_noise(x);
		sweep_delay();
	}
	snd_noise(0);
}

static void vaults_reset(void)
{
	vault[0] = vault[1] = vault[2] = nguards;
}

static inline void player_start_step(void)
{
	pcount = 8;
	player_anim(8);
}

static inline void player_step_back(void)
{
	pp += backofs[pdir];
}

static void take_gold(void)
{
	if (carry)
	{
		player_step_back();
		return;
	}
	char x;
	if (pp >= CELL(13, 0))
		x = 2;
	else if (pp >= CELL(11, 0))
		x = 1;
	else
		x = 0;
	vault_index = x;
	carry = x + 1;
	player_color = COL_CARRY;
	gspeed = 2;
	bar = 0x9f;
	sfx_req = SFX_PICKUP;
	if (*pp == TILE_HALF)
	{
		pickup_sound();
		player_start_step();
	}
	else
	{
		*pp = TILE_HALF;
		pickup_sound();
		player_step_back();
	}
}

static void deposit(void)
{
	if (!carry)
	{
		player_step_back();
		return;
	}
	player_color = COL_PLAYER;
	gspeed = 3;
	carry = 0;
	if (bar)
	{
		eng_poll();
		// Freeze movement while the time bar is converted to points.
		tick_mask = 1;
		do
		{
			score_inc(4);
			bar--;
			draw_bar();
			ui_count_step();
		} while (bar);
		bar = 0x9f;
		draw_bar();
		*CELL(21, 20) = TILE_WALL;
		bar = 0;
		eng_poll();
		tick_mask = 0;
		if (tick_late)
		{
			tick_late = 0;
			late_tick();
		}
	}
	vault[vault_index]--;

	// Three tiles can display six bars. Reveal the seventh as part of the
	// last pair after the fifth delivery, keeping the route to it open.
	if (vault[vault_index] == 2)
	{
		char *last = CELL(9 + 2 * vault_index, 6);
		if (*last == TILE_HALF)
			*last = TILE_GOLD;
	}
	if (vault[0] + vault[1] + vault[2])
	{
		sfx_req = SFX_DEPOSIT;
		deposit_sound();
		player_step_back();
		return;
	}

	vaults_reset();
	for (char y = nguards; y; y--)
		score_inc(2);
	clear_window();
	put_text(text_bonus, TEXT_BONUS_LEN, TEXT_BONUS_ROW, TEXT_BONUS_COL);
	sfx_req = SFX_BONUS;
	ui_bonus();
	if (nguards != 7)
		nguards++;
	maze_index = (maze_index + 1) & 3;
	vaults_reset();
	snd_vol(0);
	snd_tone(2, 0);
	long_delay();
	long_delay();
	long_delay();
	long_delay();
	flow = F_NEXT;
}

static void player_tick(void)
{
	if (tm[0])
		return;
	tm[0] = 1;
	if (pcount)
	{
		player_anim(pcount);
		return;
	}

	// Prefer the stick to the keyboard. Keep moving until a turn is clear.
	char j = joystick;
	signed char want = -1;
	if (!(j & 1))
		want = 0;
	else if (!(j & 2))
		want = 3;
	else if (!(j & 4))
		want = 1;
	else if (!(j & 8))
		want = 2;
	else
	{
		char k = keycode;
		if (k != INPUT_KEY_NONE)
			for (signed char x = 3; x >= 0; x--)
				if (k == keytab[x])
				{
					want = x;
					break;
				}
	}
	if (want >= 0 && pp[dirofs[want]] == TILE_SPACE)
		pdir = want;

	pp += dirofs[pdir];
	char t = *pp;
	if (t == TILE_SPACE)
	{
		player_start_step();
		return;
	}
	signed char x = 3;
	while (x >= 0 && t != special[x])
		x--;
	switch (x)
	{
	case 0:
		player_step_back();
		break;
	case 1:
	case 2:
		take_gold();
		break;
	case 3:
		deposit();
		break;
	default:
		player_anim(pcount);
		bar = 0;
		player_anim(1);
		flow = F_DEATH;
		break;
	}
}

static void guard_turn(char g, char *cur)
{
	char d2 = (char)(gdir[g] << 1);
	char k = jiffy & 1;
	char x = turn[d2 + k];
	if (cur[dirofs[x]] == TILE_WALL)
	{
		k = (k + 1) & 1;
		x = turn[d2 + k];
	}
	gdir[g] = x;
}

static void guard_first(char g, char *p)
{
	*p = ganim[(char)(animbase[gdir[g]] + (char)(gphase[g] << 1))];
}

static void guards_tick(void)
{
	if (tm[1])
		return;
	tm[1] = gspeed;
	for (char g = 0; g != nguards; g++)
	{
		char *p = gpos[g];
		char d = gdir[g];
		if (!gphase[g])
		{
			char *n = p + dirofs[d];
			char t = *n;
			if (t == TILE_WALL)
			{
				guard_turn(g, p);
				continue;
			}
			if (t != TILE_SPACE)
			{
				signed char x = 0x3f;
				while (x >= 0 && t != panim[(char)(x + 2)])
					x--;
				if (x < 0)
				{
					gdir[g] = reverse[d];
					continue;
				}
				if (x & 1)
				{
					player_anim(1);
					gphase[g] = 1;
					guard_first(g, n);
					n[backofs[d]] = TILE_SPACE;
				}
				else
					player_anim(1);
				flow = F_DEATH;
				return;
			}
			p = n;
			gphase[g] = 8;
			gpos[g] = p;
		}
		char idx = (char)(animbase[d] + (char)(gphase[g] << 1));
		*p = ganim[idx];
		char *b = p + backofs[d];
		*b = ganim[(char)(idx + 1)];
		gphase[g]--;
		g_jiffy[g] = jiffy;
	}
}

static void siren_tick(void)
{
	if (tm[2])
		return;
	tm[2] = 1;
	snd_vol(4);
	sirenlen = vault[0] + vault[1] + vault[2] + 5;
	sirenpos++;

	if (sirenpos >= sirenlen)
		sirenpos = 0;
	// Reduce the sweep length as the vaults empty.
	char v = (char)((char)((char)(nguards + (char)(nguards << 1)) - sirenlen) << 1)
		+ 0xd0 - sirenpos;
	snd_tone(1, v);
	snd_tone(2, v);
}

static void bar_tick(void)
{
	if (tm[3])
		return;
	tm[3] = barperiod;
	if (!bar)
		return;
	bar--;
	if (bar)
	{
		draw_bar();
		return;
	}
	char *b = CELL(21, 0);
	for (char y = 20; y; y--)
		b[y] = TILE_WALL;
	gspeed = 1;
}

__noinline void game_pass(void)
{
	player_tick();
	if (flow)
		return;
	guards_tick();
	if (flow)
		return;
	draw_score();
	siren_tick();
	bar_tick();
}

// Keep the game loop on a page boundary. Moving it across a page changes
// the cost of taken 6502 branches and can shift a guard turn by one tick.
#pragma align(game_pass, 256)

// ui_getin returns the pending event in A and leaves zero page intact.
static void kgetin(void)
{
	__asm volatile {
		jsr ui_getin
		sta getin_result
	}
}

static void draw_title(void)
{
	draw_screen(scr_title);

	*CELL(4, 0) = LINE[21];
	char *row3 = CELL(3, 1);
	for (char i = 20; i; i--)
		row3[i] = LINE[i];
	*CELL(21, 20) = digit;
}

// Show the opening credits again without changing the level or scores.
// Leave any START, Fire or Space event queued for the menu.
static void show_credits(void)
{
	draw_screen(scr_splash);
	ui_splash();
	while (keycode == INPUT_KEY_C && !input_ev)
		eng_poll();
	draw_title();
	ui_splash();
}

static char get_key(void)
{
	for (char i = 0; i < 16; i++)
	{
		kgetin();
		if (getin_result)
			return getin_result;
	}
	for (;;)
	{
		if (!(joystick & 0x10))
			return 0x85;
		kgetin();
		if (getin_result)
			return getin_result;
		if (keycode == INPUT_KEY_C)
			show_credits();
		ui_idle();
	}
}

static void level_apply(void)
{
	if (level >= 5)
	{
		*CELL(21, 20) = 0x31;
		digit = 0x31;
		level = 1;
	}
	nguards = level;
	maze_index = level;
	barperiod = 9 - level;
}

static void front_end(void)
{
	lives = 2;
	extra_latch = 0;
	draw_screen(scr_splash);
	ui_splash();
	long_delay();
	long_delay();
	long_delay();
	long_delay();

	for (signed char x = 4; x >= 0; x--)
	{
		LASTS[x] = SCORE[x];
		SCORE[x] = 0x30;
	}

	// Compare all five digits, including the units digit.
	char x = 0;
	for (;;)
	{
		signed char diff = (signed char)(LASTS[x] - HISCORE[x]);
		if (diff != 0)
		{
			if (diff < 0)
				x = 5;
			break;
		}
		x++;
		if (x == 5)
			break;
	}
	while (x < 5)
	{
		HISCORE[x] = LASTS[x];
		x++;
	}

	draw_title();
	maze_index = level;
	ui_title();
	long_delay();
	long_delay();
	level_apply();

	for (;;)
	{
		char k = get_key();
		if (k == 0x85)
			break;
		else if (k == 0x20)
		{
			level++;
			digit++;
			*CELL(21, 20) = digit;
			level_apply();
		}
	}
	vaults_reset();
}

char maze_slot[MAZE_PACKED];
extern const char md_maps[4 * MAZE_PACKED];

static void maze_slot_builtin(char m)
{
	const char *s = md_maps;
	for (char i = 0; i < m; i++)
		s += MAZE_PACKED;
	for (char i = 0; i < MAZE_PACKED; i++)
		maze_slot[i] = s[i];
}

// Retain the frame, exit and vaults from the template. Overlay the walls
// from the selected 20 by 18 bitmap on the remaining cells.
static void maze_unpack(void)
{
	for (unsigned i = 0; i < 506; i++)
		shadow[i] = scr_anchor[i];
	const char *s = maze_slot;
	char bits = 0, mask = 0;
	char *d = CELL(2, 1);
	for (char r = 2; r < 20; r++)
	{
		for (char c = 1; c < 21; c++)
		{
			if (!mask)
			{
				mask = 1;
				bits = *s++;
			}
			char wall = bits & mask;
			mask <<= 1;
			if (!((r == 2 && c == 19) || (r >= 8 && r <= 14 && c <= 7)))
				*d = wall ? TILE_WALL : TILE_SPACE;
			d++;
		}
		d += 2;
	}
}

static void level_start(void)
{
	maze_slot_builtin(maze_index & 3);
	maze_unpack();
	draw_vaults();
	pp = CELL(1, 19);
	player_color = COL_PLAYER;
	gspeed = 3;
	carry = 0;
	pcount = 1;
	pdir = 0;
	for (char i = 0; i < 8; i++)
	{
		gpos[i] = CELL(guard_row[i], guard_col[i]);
		gdir[i] = guardinit[16 + i];
		gphase[i] = guardinit[24 + i];
	}
	draw_lives();
	tm[0] = tm[1] = tm[2] = tm[3] = 0;
	flow = F_NONE;
	ui_level_start();
}

static char death_sequence(void)
{
	sfx_req = SFX_DEATH;
	snd_noise(0x80);
	bar = 0;
	snd_tone(0, 0);
	snd_tone(1, 0);
	snd_tone(2, 0);
	for (signed char x = 15; x >= 0; x--)
	{
		*pp = deathanim[x];
		snd_vol(x);
		ui_death_step(x);
		long_delay();
	}
	snd_noise(0);
	if (lives == 0)
	{
		put_text(text_over, TEXT_OVER_LEN, TEXT_OVER_ROW, TEXT_OVER_COL);
		sfx_req = SFX_OVER;
		ui_over();
	}
	for (char i = 0; i < 5; i++)
		long_delay();
	lives--;
	return lives < 0;
}

// An interrupted demo returns to the title without carrying over the timer or sound.
static void demo_cleanup(void)
{
	bar = 0;
	for (char i = 0; i < 5; i++)
		vsnd[i] = 0;
	sfx_req = SFX_NONE;
	demo_joy = 0xff;
	demo_on = 0;
	demo_abort = 0;
}

void logic_main(void)
{
	digit = 0x31;
	level = 1;
	nguards = 1;
	maze_index = 1;
	bar = 0;
	carry = 0;
	for (char x = 0; x < 5; x++)
		SCORE[x] = 0x30;
	for (char x = 0; x < 22; x++)
		LINE[x] = title_line[x];
	HISCORE[4] = SCORE[4];

	for (;;)
	{
		front_end();
		for (;;)
		{
			if (demo_abort)
				break;
			level_start();
			while (!flow && !demo_abort)
			{
				game_pass();
				ui_idle();
			}
			if (demo_abort)
				break;
			if (flow == F_DEATH && death_sequence())
				break;
		}
		if (demo_abort)
			demo_cleanup();
	}
}
