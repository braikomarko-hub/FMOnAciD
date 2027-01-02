/* SPDX-License-Identifier: GPL-3.0-only
 * SkiZzo: the engine's block, in the audio interrupt (after Elixir's engine.c): the parameters the main loop posted, MIDI
 * in, the sequencer, the eight voices, the effects, the master's compressor and DIRT, the volume.
 * Code written by Claude (Anthropic) for Marko Brajkovic; the output stage is Elixir's. */
static int32_t master_q12 = 2048;                   /* MASTER, Q12 (master.c sets it from the pot) */
#define QUIET_LEVEL 32
static volatile uint8_t out_hush;                   /* a save: faded out first, silent, faded back (flash_hush) */
static volatile int32_t out_gain = 4096;
static inline int32_t out_vol_q12(void) { return (int32_t)((uint32_t)out_vol * out_vol * 4096u / 16129u); }
static volatile uint32_t quiet_blocks;

static void engine_init(void)                       /* (the project, new or loaded, comes after: session_boot) */
{
    tables_unpack();
    params_init();
    voices_init();
    pl_words_scan();
    fxbus_init();
    reverb_init();
    par_bk[0][PAR_BPM] = 120;
    sk.next = 255;
    sg.bpm = 130;
    a3_defaults();
    seq_tempo_changed();
}
static void engine_block(int32_t *out)              /* BLOCK stereo frames, Q15 */
{
    static int16_t ml[BLOCK], mr[BLOCK];
    uint32_t i;
    DG_START();
    snd_service();
    sk_service_b();
    DG_MARK(DG_SND);
    midi_service();
    sk_pump_block();
    DG_MARK(DG_IN);
    sk_seq_block();
    DG_MARK(DG_SEQ);
    voices_block();
    DM_START();
    comp_master(mix_l, mix_r);
    DM_MARK(DM_COMP);
    dirt_master(mix_l, mix_r);
    DM_MARK(DM_DIRT);
    for (i = 0; i < BLOCK; i++) {
        ml[i] = (int16_t)sat16(mix_l[i]);
        mr[i] = (int16_t)sat16(mix_r[i]);
    }
#if UAC_STEMS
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
#endif
    {
        int32_t g = out_gain, gt = out_hush ? 0 : out_vol_q12(), pk = 0;
        for (i = 0; i < BLOCK; i++) {
            int32_t l = ml[i], r = mr[i];
            if (iabs(l) > pk)
                pk = iabs(l);
            if (iabs(r) > pk)
                pk = iabs(r);
            g += g < gt - 16 ? 16 : g > gt + 16 ? -16 : gt - g;
            out[2u * i] = (((l * master_q12) >> 12) * g) >> 12;
            out[2u * i + 1u] = (((r * master_q12) >> 12) * g) >> 12;
        }
        out_gain = g;
        quiet_blocks = pk > QUIET_LEVEL ? 0u : quiet_blocks + (quiet_blocks < 0xFFFFFFu);
    }
    DM_MARK(DM_OUT);
    LOAD_MARK(LD_MIX);
    voices_end();
}
