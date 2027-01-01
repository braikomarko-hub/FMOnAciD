/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the RUMBLE model on Drum 1 (LXRACK's DR: the kit's own kick, and a rumble made of it; lxrum.c).
 * The rumble hears the track's sound, captures the kick for 80 ms after each hit and plays it again on the 16ths
 * (STYL), through a small room.  LXRACK's engine runs in frames of 16 samples, four to the LXR voice's control step:
 * here four frames a block of 64.  It expects the track's sound 12 low-rate samples late (the Octatrack's read-back):
 * the input goes through a delay of 48 samples, so the capture starts where the kick starts, as there.
 * One rumble (10,560 bytes of memory), on Drum 1. 
 * Its knobs are LXRACK's three windows' (rk), a block of their own outside the kit, kept by the project (acid303_proj.c):
 * a kit loaded changes the kick, never whether the rumble is on or how its knobs stand.  TUNE DEC PDEC CUT RES DRIV CLCK
 * are the kick's, relative: 64 is what the kit has (sound.c par_base).
 * SUB's sine is at the note Drum 1 is hit at.
 * As on LXRACK a long kick gives way to its rumble: it fades between 73 and 157 ms after the hit at DEC 64.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#ifndef RUMBLE_C
#define RUMBLE_C
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
static u32 rum_mulq16(u32 a, u32 b)                  /* (modules/lxr/lxctl.c's mulq16, as it is: lxrum.c uses it;
                                                      * Elixir has another by that name) */
{
    u32 ah = a >> 16, al = a & 0xffff, bh = b >> 16, bl = b & 0xffff;
    return ((ah * bh) << 16) + ah * bl + al * bh + ((al * bl) >> 16);
}
#define mulq16 rum_mulq16
#include "lxrum.c"
#undef mulq16
#define RUM_LAT 48u
static struct rum rumb;
static uint8_t rum_on, rum_kn[8] = {64, 64, 64, 64, 64, 64, 64, WASH + 1};   /* RUMB LEN SPCE PTCH TONE RING DUCK STYL */
static int16_t rum_dly[RUM_LAT];
static uint8_t rum_dp;
static uint32_t rum_tempo = 120u * 24u;              /* BPM x 24 */
/* the knobs: Model (the rumble on), STYL (WASH first as on LXRACK .. SWEL, AUTO), RUMB .. DUCK, the kick's, CHOK (the
 * choke group: the kit's, none, 1 .. 4).  rk_lk: the playing step's locks (255 none) */
enum { RK_ON, RK_STYL, RK_RUMB, RK_LEN, RK_SPCE, RK_PTCH, RK_TONE, RK_RING, RK_DUCK, RK_TUNE, RK_DEC, RK_PDEC, RK_CUT,
       RK_RES, RK_DRIV, RK_CLCK, RK_CHOK, RK_N };
static const uint8_t RK_DEF[RK_N] = {0, 0, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 0};
static const uint8_t RK_MAX[RK_N] = {1, 9, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 5};
static uint8_t rk[RK_N] = {0, 0, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 0}, rk_lk[RK_N];
static uint8_t rum_auto = WASH;                      /* AUTO's groove: the kit's (kit.c rk_kit) */
static const uint8_t RUM_STY[10] = {WASH + 1, ROLL + 1, LIMP + 1, TRIP + 1, REV + 1, FAST + 1, OFFB + 1, SUB + 1, SWEL + 1, 0};
#define RK_LK 980u                                   /* their lock codes (after the 303's, A3_LK) */
static inline uint32_t rk_x(uint32_t i) { return rk_lk[i] != 255u ? rk_lk[i] : rk[i]; }
static void rum_feed(void)                           /* the knobs to the engine */
{
    uint32_t i;
    for (i = 0; i < 7u; i++)
        rum_kn[i] = (uint8_t)rk_x(RK_RUMB + i);
    rum_kn[K_STYL] = RUM_STY[rk_x(RK_STYL) % 10u];
}
/* LXRACK's knob over a kit's value d (lxctl.c knob()): 0 .. 64 to it, .. 127 on to the top */
static uint32_t rk_knob(uint32_t k, uint32_t d)
{
    return k <= 64u ? d * k >> 6 : k >= 127u ? 127u : ((d << 8) + (((127u - d) * ((k - 64u) << 8) * 65u) >> 12)) >> 8;
}
static __attribute__((noinline)) void rum_set(int on)
{
    uint32_t i;
    if (rum_on == (uint8_t)(on != 0))
        return;
    rum_on = (uint8_t)(on != 0);
    for (i = 0; i < RK_N; i++)
        rk_lk[i] = 255;                              /* (the playing step's locks: over) */
    rumb.alive = 0;                                  /* (nothing sounds until the next hit, and the kick is whole) */
    rumb.age = 0;
    for (i = 0; i < RUM_LAT; i++)
        rum_dly[i] = 0;
}
/* a hit: the rumble starts over.  note: the kick's own note (MIDI), for SUB's sine: 2^32 x its frequency / 11,025 */
static __attribute__((noinline)) void rum_trigger(uint32_t note)
{
    rum_start(&rumb, rum_auto);
    rumb.step = (u32)(((uint64_t)3185051u * r_p2((s32)(note > 96u ? 96u : note) * 4)) >> 12);
}
/* a block of Drum 1's sound: the kick shortened, the rumble added */
static __attribute__((noinline)) void rum_block(int16_t *buf)
{
    uint32_t f, i;
    rum_feed();
    rum_prezero(&rumb, 0);
    for (f = 0; f < 4u; f++) {
        int16_t *b = buf + 16u * f;
        s32 rb[32];
        s16 out[32];                                 /* (16 used; lxrum.c's closing path, not taken here, moves on) */
        uint32_t at = rumb.age > 200000u ? 1732u : rumb.age * 4096u / r_p2(((s32)rk_x(RK_DEC) - 64) * 2);                      /* (the fade longer and shorter with DEC) */
        if (at > 804u) {                             /* the kick gives way: 73..157 ms; then the
                                                      * rumble hears it, as LXRACK's read-back does */
            s32 g = at >= 1732u ? 0 : (s32)((1732u - at) * 35u >> 5);
            for (i = 0; i < 16u; i++)
                b[i] = (int16_t)((b[i] * g) >> 10);
        }
        for (i = 0; i < 16u; i++) {
            s32 d = rum_dly[rum_dp];
            rum_dly[rum_dp] = b[i];
            rum_dp = (uint8_t)(rum_dp + 1u == RUM_LAT ? 0u : rum_dp + 1u);
            rb[2u * i] = rb[2u * i + 1u] = d * 65536;
        }
        if (!rum_frame(&rumb, rb, rum_kn, rum_tempo, out, 0, f))
            continue;
        for (i = 0; i < 16u; i++) {
            s32 y = b[i] + out[i];
            b[i] = (int16_t)(y > 32767 ? 32767 : y < -32767 ? -32767 : y);
        }
    }
}
#endif
