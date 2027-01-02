/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo F0: the reference render, FMOnAcid 0.3.1 whole (tests/engine_host.h). Written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static int16_t capbuf_[6][64];
#define VOICE_CAPTURE(v, b) memcpy(capbuf_[v], b, sizeof capbuf_[v])
#include "../engine_host.h"
#include "script.h"
int main(void)
{
    int32_t blk[BLOCK * 2];
    uint32_t b;
    fcap = fopen("ref_cap.bin", "wb"); fmix = fopen("ref_mix.bin", "wb");
    engine_init();
    master_q12 = 4096;
    script_setup();
    for (b = 0; b < NBLK; b++) {
        script_hits(b);
        host_stems_on = 1; host_stem_w = 0;
        engine_block(blk);
        fwrite(capbuf_, 1, sizeof capbuf_, fcap);
        fwrite(host_stems, sizeof host_stems[0], BLOCK, fmix);
    }
    fclose(fcap); fclose(fmix);
    return 0;
}
