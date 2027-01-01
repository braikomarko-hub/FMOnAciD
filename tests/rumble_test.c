/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the firmware's rumble (firmware/src/rumble.c, lxrum.c) on tests/rumble_in.h's input: writes Drum 1's
 * blocks after rum_block() as raw 16-bit.  tests/rumble_ref.c does the same with LXRACK's original lxrum.c; the two
 * files must be equal (threshold, written first: 0 samples different).
 *   cc -O1 -I firmware/src tests/rumble_test.c -o build/rumble_test -lm
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdint.h>
#include <stdio.h>
#include "rumble_in.h"
#include "../firmware/src/rumble.c"
int main(int argc, char **argv)
{
    FILE *o = argc > 1 ? fopen(argv[1], "wb") : 0;
    unsigned n, seg, i;
    int hit;
    short b[64];
    if (!o)
        return 2;
    for (i = 0; i < RK_N; i++)
        rk_lk[i] = 255;
    rum_set(1);
    for (n = 0; n < RT_BLOCKS; n++) {
        rt_block(n, b, &hit, &seg);
        for (i = 0; i < 5u; i++)
            rk[RK_RUMB + i] = RT_K[seg][i];
        rk[RK_RING] = RT_X[seg][0];
        rk[RK_DUCK] = RT_X[seg][1];
        rk[RK_STYL] = RT_X[seg][2];
        rk[RK_DEC] = RT_X[seg][3];
        rum_auto = (uint8_t)(seg % 6u);
        rum_tempo = RT_BPM[seg] * 24u;
        if (hit)
            rum_trigger(31u + seg);
        rum_block(b);
        fwrite(b, 2, 64, o);
    }
    fclose(o);
    return 0;
}
