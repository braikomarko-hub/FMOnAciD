/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the reference for tests/rumble_test.c: LXRACK's ORIGINAL modules/lxr/lxrum.c (not this repository's copy;
 * give its folder with -I), driven as modules/lxr/lxctl.c drives it and as firmware/src/rumble.c says it does: frames of
 * 16 samples, four a block (sub 0..3), rum_start at a hit, the input 48 samples late on both read-back lanes, the kick
 * faded from 73 to 157 ms at DEC 64 and with DEC as lxctl.c does, heard after that, the style in STYL's order (WASH first, AUTO last), tempo = BPM x 24.
 *   cc -O1 -I <LXRACK>/modules/lxr tests/rumble_ref.c -o build/rumble_ref -lm
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdint.h>
#include <stdio.h>
#include "rumble_in.h"
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
static u32 mulq16(u32 a, u32 b)                      /* (modules/lxr/lxctl.c's, as it is: lxrum.c uses it) */
{
    u32 ah = a >> 16, al = a & 0xffff, bh = b >> 16, bl = b & 0xffff;
    return ((ah * bh) << 16) + ah * bl + al * bh + ((al * bl) >> 16);
}
#include <lxrum.c>
int main(int argc, char **argv)
{
    static struct rum R;
    static const u8 ST[10] = {WASH + 1, ROLL + 1, LIMP + 1, TRIP + 1, REV + 1, FAST + 1, OFFB + 1, SUB + 1, SWEL + 1, 0};
    FILE *o = argc > 1 ? fopen(argv[1], "wb") : 0;
    static short dl[48];
    unsigned n, seg, i, f, dp = 0;
    int hit;
    short b[64];
    u8 kn[8];
    if (!o)
        return 2;
    for (n = 0; n < RT_BLOCKS; n++) {
        rt_block(n, b, &hit, &seg);
        for (i = 0; i < 5u; i++)
            kn[i] = RT_K[seg][i];
        kn[K_RING] = RT_X[seg][0];
        kn[K_DUCK] = RT_X[seg][1];
        kn[K_STYL] = ST[RT_X[seg][2]];
        rum_prezero(&R, 0);
        if (hit)
{
            rum_start(&R, seg % 6u);
            R.step = (u32)(((uint64_t)3185051u * r_p2((s32)(31u + seg) * 4)) >> 12);   /* (SUB's note: the hit's) */
        }
        for (f = 0; f < 4u; f++) {
            s32 rb[32];
            s16 out[32];
            u32 at = (R.age * 4096) / r_p2(((s32)RT_X[seg][3] - 64) * 2);
            if (at > 804u) {
                s32 g = at >= 1732u ? 0 : (s32)((1732u - at) * 35u >> 5);
                for (i = 0; i < 16u; i++)
                    b[16 * f + i] = (short)((b[16 * f + i] * g) >> 10);
            }
            for (i = 0; i < 16u; i++) {
                rb[2 * i] = rb[2 * i + 1] = dl[dp] * 65536;
                dl[dp] = b[16 * f + i];
                dp = (dp + 1u) % 48u;
            }
            if (rum_frame(&R, rb, kn, RT_BPM[seg] * 24u, out, 0, f))
                for (i = 0; i < 16u; i++) {
                    s32 y = b[16 * f + i] + out[i];
                    b[16 * f + i] = (short)(y > 32767 ? 32767 : y < -32767 ? -32767 : y);
                }
        }
        fwrite(b, 2, 64, o);
    }
    fclose(o);
    return 0;
}
