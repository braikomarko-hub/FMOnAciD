/* SkiZzo F0b, test 6: t6 <seed> <file>: t6_ops.h's random session on the engine; the six voices, the stereo mix, the
 * stems and every parameter to the file. Built on 90de312's sources (REF) and on these, SKIZZO 0 and 1: the same file.
 * Written by Claude (Anthropic), the independent review of F0b. */
#include <stdlib.h>
#include "host.h"
#include "t6_ops.h"
int main(int argc, char **argv)
{
    int16_t ml[BLOCK], mr[BLOCK];
    uint32_t b, q;
    FILE *f = fopen(argv[2], "wb");
    R = (uint32_t)atoi(argv[1]) * 2654435761u | 1u;
    eng_init();
#if SKIZZO
    {
        static const uint8_t V[8] = {0, 1, 2, 3, 4, 5, 5, 7}, O[8] = {0, 0, 0, 0, 0, 0, 1, 0};
        memcpy(sk_trk_v, V, 8); memcpy(sk_trk_open, O, 8);
    }
#endif
    for (b = 0; b < 5000u; b++) {
        ops(b);
        host_stems_on = 1; host_stem_w = 0;
        eng_block(ml, mr);
        fwrite(capbuf_, 1, 6 * sizeof capbuf_[0], f);
        fwrite(host_stems, sizeof host_stems[0], BLOCK, f);
        for (q = 1; q < KIT_LEN; q++)
            fputc(par[kit_par(q)], f);
    }
    return fclose(f);
}
