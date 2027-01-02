/* SkiZzo F0b: the engine cut off Elixir's sequencer, PERFORM, MIDI and UI (as tests/skizzo_f0/cut.c), SKIZZO as the
 * compiler says. Written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define NCAP 9
static int16_t capbuf_[NCAP][64];
#define VOICE_CAPTURE(v, b) memcpy(capbuf_[v], b, sizeof capbuf_[v])
#include "eng_host.h"
#include "../../firmware/src/dsp.c"
#include "../../firmware/src/voices.c"
#include "../../firmware/src/fxbus.c"
#include "../../firmware/src/reverb.c"
#include "../../firmware/src/sound.c"
#include "../../firmware/src/kit.c"
static void lk_in(void) {}
static void lk_out(void) {}
#include "../../firmware/src/acid303_mach.c"
#include "../../firmware/src/params.c"
#include "../../firmware/src/skizzo_eng.c"
static void eng_init(void)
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
#if SKIZZO
    sk_b_init();
#endif
    snd_service();
#if SKIZZO
    sk_service_b();
#endif
}
static void eng_block(int16_t *ml, int16_t *mr)
{
    uint32_t i;
    snd_service();
#if SKIZZO
    sk_service_b();
#endif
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
