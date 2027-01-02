/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo F0: the engine cut off Elixir's sequencer, PERFORM, MIDI, UI and project (no seq.c, acid303_mach.c,
 * perform.c, midi.c, engine.c, ui*.c, spells.c, wander.c, project.c). What it still needs of them is in stubs.h. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static int16_t capbuf_[6][64];
#define VOICE_CAPTURE(v, b) memcpy(capbuf_[v], b, sizeof capbuf_[v])
#include "stubs_pre.h"
#include "cut_host.h"
#include "stubs.h"
#include "../../firmware/src/acid303_mach.c"
#include "../../firmware/src/params.c"
#include "script.h"
static void cut_init(void)
{
    uint32_t i;
    tables_unpack();
    params_init();
    voices_init();
    fxbus_init();
    reverb_init();
    kit_pk_init();
    {
        uint8_t k[KIT_LEN];
        kit_init_values(k);
        for (i = 0; i < NUM_KITS; i++) {
            kit_put(i, k);
            memcpy(kit_names[i], "Init    ", KIT_NAME_LEN);
        }
    }
    a3_defaults();
    kit_init_values(morph_par);
    par[PAR_BPM] = 120;
    kit_load_ram(0);
    snd_service();
    CUT_TEMPO();
}
static void cut_block(int16_t *ml, int16_t *mr)
{
    uint32_t i;
    snd_service();
    voices_block();
    comp_master(mix_l, mix_r);
    dirt_master(mix_l, mix_r);
    for (i = 0; i < BLOCK; i++) {
        ml[i] = (int16_t)sat16(mix_l[i]);
        mr[i] = (int16_t)sat16(mix_r[i]);
    }
    {
        int16_t *ub = uac_block();
        if (ub) {
            for (i = 0; i < BLOCK; i++, ub += UAC_NCH) {
                ub[0] = ml[i];
                ub[1] = mr[i];
            }
            uac_block_done();
        }
    }
    voices_end();
}
int main(void)
{
    int16_t ml[BLOCK], mr[BLOCK];
    uint32_t b;
    fcap = fopen("cut_cap.bin", "wb"); fmix = fopen("cut_mix.bin", "wb");
    cut_init();
    script_setup();
    for (b = 0; b < NBLK; b++) {
        script_hits(b);
        host_stems_on = 1; host_stem_w = 0;
        cut_block(ml, mr);
        fwrite(capbuf_, 1, sizeof capbuf_, fcap);
        fwrite(host_stems, sizeof host_stems[0], BLOCK, fmix);
    }
    fclose(fcap); fclose(fmix);
    return 0;
}
