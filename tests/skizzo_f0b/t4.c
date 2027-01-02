/* SkiZzo F0b, test 4: an old voice and a new one together. t4 <kind 5|0> <scenario> <x|y|n>: X: the old voice (5 the
 * hi-hat, 0 Drum 1) with partner voices; Y: the new voice of its kind (6, 7) in its place, the old one silent: the same
 * stereo mix. n: Y without the link (the control: the mix must differ, or the scenario tests nothing).
 *   0 choke: the cymbal's hit chokes it      1 choke: its hit chokes the cymbal
 *   2 3 4 cross modulation DUCK, RING, FILTER from the snare
 *   5 its LFO 1 on the snare's volume         6 its velocity on the cymbal's cutoff
 *   7 its LFO retriggered by the snare        8 its LFO 1 on the snare's pan     9 the decimation of ALL
 * Written by Claude (Anthropic) for Marko Brajkovic. */
#include "host.h"
static uint32_t K, NV, y;
static void P(uint32_t p, uint32_t v) { if (y) sk_par_set_b(p, v); else par_set(p, v); }
int main(int argc, char **argv)
{
    int16_t ml[BLOCK], mr[BLOCK];
    uint32_t s = (uint32_t)atoi(argv[2]), b, i, link = argv[3][0] != 'n', t = 0;
    FILE *fm = fopen(argv[3][0] == 'x' ? "x_mix.bin" : argv[3][0] == 'y' ? "y_mix.bin" : "n_mix.bin", "wb");
    K = (uint32_t)atoi(argv[1]);
    NV = K == 5u ? SK_V_HAT2 : SK_V_DRUM4;
    y = argv[3][0] != 'x';
    eng_init();
    kit_factory_load(3);
    for (i = 0; i < 6u; i++) {
        par_set(PAR_AMOUNT_LFO1 + i, 0); par_set(PAR_L2AMT1 + i, 0); par_set(PAR_VELO_MOD_AMT_1 + i, 0);
        par_set(PAR_WAVE_LFO1 + i, LFO_TRI); par_set(PAR_DSEND1 + i, 30);
        par_set(PAR_CHOKE1 + i, 0); par_set(PAR_XSRC1 + i, 0);
    }
    par_set(PAR_VELOD1 + 2u * 4u, 100);              /* (the cymbal long, to be choked) */
    par_set(K == 5u ? PAR_VELOD1 + 10u : PAR_VELOD1, 110);
    par_set(PAR_FILTER_TYPE_1 + K, F_LP); par_set(PAR_FILTER_FREQ_1 + K, 50);
    par_set(PAR_DLY_LEVEL, 100u); par_set(PAR_REV_LEVEL, 90u);
    if (y) {
        sk_b_take(K);
        vc[NV].osc.rng = 0x9E3779B9u + 0x01000193u * (3u * K);
        vc[NV].mod.rng = 0x9E3779B9u + 0x01000193u * (3u * K + 1u);
        vc[NV].mod2.rng = 0x9E3779B9u + 0x01000193u * (3u * K + 2u);
    }
    if (link)
        switch (s) {
        case 0: case 1: P(PAR_CHOKE1 + K, 1); par_set(PAR_CHOKE1 + 4, 1); break;
        case 2: case 3: case 4: P(PAR_XSRC1 + K, 4); par_set(PAR_RND_FILTER1 + 3, 90); P(PAR_XMODE1 + K, s - 2u); P(PAR_XAMT1 + K, 110); break;
        case 5: for (t = 0; t < NUM_TARGETS_X && mod_dest(t, 3) != PAR_VOL4; t++) ;
            P(PAR_VOICE_LFO1 + K, 4); P(PAR_TARGET_LFO1 + K, t); P(PAR_AMOUNT_LFO1 + K, 100); break;
        case 6: for (t = 0; t < 256 && mod_dest(t, 4) != PAR_FILTER_FREQ_5; t++) ;
            P(PAR_VEL_DEST_1 + K, t); P(PAR_VELO_MOD_AMT_1 + K, 110); break;
        case 9: par_set(PAR_VOICE_DECIMATION_ALL, 90); break;
        case 7: P(PAR_RETRIGGER_LFO1 + K, 4);        /* fall through */
        case 8: for (t = 0; t < NUM_TARGETS_X && mod_dest(t, s == 7u ? K : 3u) != (s == 7u ? PAR_FILTER_FREQ_1 + K : PAR_PAN4); t++) ;
            P(PAR_VOICE_LFO1 + K, s == 7u ? K + 1u : 4u); P(PAR_TARGET_LFO1 + K, t); P(PAR_AMOUNT_LFO1 + K, 100); break;
        }
    if (t >= 256u) { printf("no such target\n"); return 2; }
    sk_trk_v[0] = (uint8_t)(y ? NV : K); sk_trk_v[1] = V_CYM; sk_trk_v[2] = V_SNARE;
    sk_trk_open[2] = 0;
    for (b = 0; b < FS * 5u / BLOCK; b++) {
        if (b % 90u == 0u) sk_trigger(s == 1u ? 1u : 0u, 60u + b % 67u, SEQ_DEFAULT_NOTE);
        if (b % 90u == 11u) sk_trigger(s == 1u ? 0u : s == 0u || s == 6u ? 1u : 2u, 90, SEQ_DEFAULT_NOTE);
        eng_block(ml, mr);
        fwrite(ml, 1, sizeof ml, fm); fwrite(mr, 1, sizeof mr, fm);
    }
    fclose(fm);
    return 0;
}
