/* SkiZzo F0b, test 2: the two new voices. Run X plays one of the six old voices alone (MODE 5: the hi-hat, closed and
 * open; MODE 0: Drum 1) with a factory kit, its sends, velocity and LFO amounts, the effects on. Run Y gives bank B the
 * same sound (sk_b_take) and plays the same hits on the new voice (voice 6 for the hi-hat, voice 7 for the drum), the
 * old one silent. The new voice's samples and the stereo mix must be run X's (with the old voice's noise seeds: below). */
#include "host.h"
#define NBLK (FS * 6u / BLOCK)
int main(int argc, char **argv)
{
    int16_t ml[BLOCK], mr[BLOCK];
    uint32_t b, v, y = argc > 1 && argv[1][0] == 'y', nv = MODE == 5 ? SK_V_HAT2 : SK_V_DRUM4;
    FILE *fc = fopen(y ? "y_cap.bin" : "x_cap.bin", "wb"), *fm = fopen(y ? "y_mix.bin" : "x_mix.bin", "wb");
    eng_init();
    kit_factory_load(argc > 2 ? (uint32_t)atoi(argv[2]) : KIT);
    for (v = 0; v < 6u; v++) {
        par_set(PAR_REV_SEND1 + v, 30u + 10u * v);
        par_set(PAR_DSEND1 + v, 20u + 12u * v);
        par_set(PAR_FX_SEND1 + v, 40u + 10u * v);
        /* the voice's own velocity and LFO on; the other voices' LFOs and velocity off: a kit's LFO on another voice
         * that points at this one is not part of this voice's sound, so bank B cannot carry it (the LXR's "sound") */
        par_set(PAR_VELO_MOD_AMT_1 + v, v == MODE ? 90u : 0u);
        par_set(PAR_AMOUNT_LFO1 + v, v == MODE ? 40u + 10u * v : 0u);
        par_set(PAR_L2AMT1 + v, v == MODE ? par[PAR_L2AMT1 + v] : 0u);
        par_set(PAR_PAN1 + v, 20u + 15u * v);
    }
    par_set(PAR_FX_TYPE, FX_PHASER);
    par_set(PAR_DLY_LEVEL, 100u);
    par_set(PAR_REV_LEVEL, 100u);
#ifdef NEG
    if (y)
        par_bk[0][PAR_FILTER_FREQ_1 + MODE] ^= 1u;   /* (the control: the voice's cutoff one step off) */
#endif
    if (y) {
        static const uint8_t O[8] = {0, 0, 1, 0, 0, 0, 0, 0};
        memset(sk_trk_v, (int)nv, 8);                /* every track the new voice; track 2 its open hit */
        memcpy(sk_trk_open, O, 8);
        sk_b_take(MODE);
        /* the old voice, silent in this run, must not move an effect's knob or draw from the random LFOs' shared
         * generator in the new voice's place: its own LFO a sine with no amount */
        par_set(PAR_WAVE_LFO1 + MODE, LFO_SINE);
        par_set(PAR_AMOUNT_LFO1 + MODE, 0u);
        par_set(PAR_VELO_MOD_AMT_1 + MODE, 0u);
#ifndef OWNSEED
        /* each voice's oscillators have their own noise generators, seeded by the voice's number (voices_init): the
         * new voice gets the old one's seeds here, so the two play the same noise and can be compared sample by sample */
        vc[nv].osc.rng = 0x9E3779B9u + 0x01000193u * (3u * MODE);
        vc[nv].mod.rng = 0x9E3779B9u + 0x01000193u * (3u * MODE + 1u);
        vc[nv].mod2.rng = 0x9E3779B9u + 0x01000193u * (3u * MODE + 2u);
#endif
    } else {
        static const uint8_t O[8] = {0, 0, 1, 0, 0, 0, 0, 0};
        memset(sk_trk_v, MODE, 8);
        memcpy(sk_trk_open, O, 8);
    }
    for (b = 0; b < NBLK; b++) {
        if (b % 23u == 0u) {
            uint32_t k = b / 23u;
            sk_trigger(MODE == 5 && k % 3u == 2u ? 2u : 0u, 40u + (k * 17u) % 88u, SEQ_DEFAULT_NOTE + (k % 7u) - 3u);
        }
        eng_block(ml, mr);
        fwrite(capbuf_[y ? nv : (uint32_t)MODE], 1, sizeof capbuf_[0], fc);
        fwrite(ml, 1, sizeof ml, fm);
        fwrite(mr, 1, sizeof mr, fm);
    }
    fclose(fc); fclose(fm);
    return 0;
}
