/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo F0: the same kit, knobs and hits for the reference (FMOnAcid 0.3.1 whole) and the cut engine.
 * Written by Claude (Anthropic) for Marko Brajkovic. */
#define NBLK (FS * 8u / BLOCK)
static int16_t capbuf[6][BLOCK];
static FILE *fcap, *fmix;
static void script_setup(void)
{
    uint32_t v;
    kit_factory_load(3);
    for (v = 0; v < 6u; v++) {
        par_set(PAR_REV_SEND1 + v, 30u + 10u * v);
        par_set(PAR_DSEND1 + v, 20u + 12u * v);
        par_set(PAR_FX_SEND1 + v, v & 1u ? 70u : 0u);
        par_set(PAR_VELO_MOD_AMT_1 + v, 90u);
        par_set(PAR_AMOUNT_LFO1 + v, 40u + 10u * v);
    }
    par_set(PAR_CHOKE1 + 4u, 1u);                    /* cymbal and hat choke each other */
    par_set(PAR_CHOKE1 + 5u, 1u);
    par_set(PAR_XSRC1 + 2u, 1u);                     /* drum 3 ducked by drum 1 */
    par_set(PAR_XMODE1 + 2u, XM_DUCK);
    par_set(PAR_XAMT1 + 2u, 110u);
    par_set(PAR_XSRC1 + 3u, 1u);                     /* snare ring-modulated by drum 1 */
    par_set(PAR_XMODE1 + 3u, XM_RING);
    par_set(PAR_XAMT1 + 3u, 80u);
    par_set(PAR_FX_TYPE, FX_PHASER);
    par_set(PAR_DLY_LEVEL, 100u);
    par_set(PAR_REV_LEVEL, 100u);
#ifdef NEG
    par_set(PAR_XAMT1 + 2u, 111u);
#endif
    a3_machine(1u, 1);                                 /* Drum 2 is a 303 */
}
static void script_hits(uint32_t b)
{
    if (b % 29u == 0u) {
        uint32_t k = b / 29u;
        if (k % 7u != 1u)
            voice_trigger(k % 7u, 50u + (k * 13u) % 78u, SEQ_DEFAULT_NOTE + (k % 5u) - 2u);   /* track 6: the open hat */
    }
    if (b % 53u == 7u)
        voice_trigger(5u, 127u, SEQ_DEFAULT_NOTE);   /* closed hat over the open one */
    switch (b % 44u) {                               /* the 303: note, accented note, slide, off */
    case 3: a3_accent[1] = (b / 44u) & 1u; voice_trigger(1u, 100u, 48u + (b / 44u) % 12u); break;
    case 14: voice_legato(1u, 55u + (b / 44u) % 7u); break;
    case 30: a3v_off(1u); break;
    }
    if (b == NBLK / 2u)
        par_set(PAR_FX_TYPE, FX_FLANGER);
}
