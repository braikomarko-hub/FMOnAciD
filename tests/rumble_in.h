/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the input both rumble tests use: a kick (a sine falling from 180 to 45 Hz, 250 ms) on every beat at the
 * tempo of the moment, 16-bit, and the knobs' schedule: every two seconds another style and other knobs.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include <math.h>
#define RT_FS 44100u
#define RT_SECONDS 40u
#define RT_BLOCKS (RT_FS * RT_SECONDS / 64u)
static const unsigned char RT_K[10][6] = {          /* RUMB LEN SPCE PTCH TONE (the sixth: unused) */
    {64, 64, 64, 64, 64, 0}, {100, 64, 64, 64, 64, 20}, {127, 30, 90, 64, 40, 35}, {64, 100, 30, 80, 90, 50},
    {90, 64, 64, 40, 64, 60}, {64, 20, 127, 64, 127, 75}, {110, 127, 0, 100, 0, 90}, {64, 64, 64, 64, 64, 104},
    {127, 80, 80, 20, 64, 120}, {0, 64, 64, 64, 64, 10}};
static const unsigned char RT_X[10][4] = {          /* RING DUCK, STYL (0 WASH .. 8 SWEL, 9 AUTO), DEC */
    {64, 64, 0, 64}, {64, 64, 1, 64}, {127, 20, 2, 90}, {0, 127, 3, 40}, {90, 64, 4, 64}, {64, 100, 5, 20},
    {30, 0, 6, 127}, {64, 64, 7, 64}, {110, 40, 8, 64}, {64, 64, 9, 0}};
static const unsigned short RT_BPM[10] = {130, 130, 147, 120, 90, 160, 30, 125, 140, 130};
static double rt_ph, rt_t = 1e9;
static unsigned rt_next;
/* block n's 64 samples; *hit: a kick starts at this block's first sample */
static void rt_block(unsigned n, short *b, int *hit, unsigned *seg)
{
    unsigned i, s = (n * 64u / RT_FS / 4u) % 10u;
    *seg = s;
    *hit = 0;
    if (n >= rt_next) {
        *hit = 1;
        rt_t = 0.0;
        rt_ph = 0.0;
        rt_next = n + (unsigned)(60.0 / RT_BPM[s] * RT_FS / 64.0);
    }
    for (i = 0; i < 64u; i++) {
        double f = 45.0 + 135.0 * exp(-rt_t / 0.03), a = rt_t < 0.25 ? exp(-rt_t / 0.08) * (1.0 - rt_t / 0.25) : 0.0;
        rt_ph += f / RT_FS;
        b[i] = (short)floor(26000.0 * a * sin(6.283185307179586 * rt_ph));
        rt_t += 1.0 / RT_FS;
    }
}
