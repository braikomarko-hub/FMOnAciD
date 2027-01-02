/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the engine's second bank (sound.c sk_bank): its parameters from the main loop to the audio interrupt, a
 * track's hit in its voice's bank. Included after sound.c and kit.c.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#if SKIZZO
#define SKQ 128u
static uint16_t skq[SKQ];
static volatile uint32_t skq_w, skq_r;
/* sk_all_b (acid303_mach.c): every parameter of bank B's two voices again */
/* where bank b's parameter p is: on a 303 track what follows the voice waits in a3_oth (sound.c A3_POST): with lxr, all
 * of it (a sound loaded or read is the LXR's: kpar's), else the LXR's alone (a knob turned is the 303's: par_set's).
 * The main loop's: it never picks the bank */
static uint8_t *sk_kpar(uint32_t b, uint32_t p, int lxr)
{
    uint32_t s = par_voice(p), vi = s > 5u ? 255u : b ? VX_B[s] : s, i;
    if (A3_ON(vi))
        for (i = lxr ? 0u : A3_NHEARD; i < A3_NPOST; i++)
            if (a3_pp(i, s) == p)
                return &a3_oth[vi][i];
    return &par_bk[b][p];
}
/* the main loop's write of bank B's parameter p (the LXR's numbers: the hi-hat's for voice 6, Drum 1's for voice 7) */
static void sk_par_set_b(uint32_t p, uint32_t v)
{
    uint8_t *w;
    if (p >= NPAR)
        return;
    w = sk_kpar(1, p, 0);                            /* (a 303 there: the LXR's alone wait) */
    *w = (uint8_t)v;
    if (!par_sound(p) || w != &par_bk[1][p])
        return;
    if (skq_w - skq_r >= SKQ) {
        sk_all_b = 1;
        return;
    }
    skq[skq_w % SKQ] = (uint16_t)p;
    RING_PUBLISH();
    skq_w++;
}
/* the audio interrupt, at a block's start, after snd_service */
static void sk_service_b(void)
{
    if (!sk_all_b && skq_r == skq_w)
        return;
    sk_bank(1);
    if (sk_all_b) {
        uint32_t i;
        sk_all_b = 0;
        skq_r = skq_w;
        for (i = 1; i < KIT_LEN; i++)
            snd_refresh(kit_par(i));
    }
    while (skq_r != skq_w) {
        uint32_t p;
        RING_PUBLISH();
        p = skq[skq_r % SKQ];
        skq_r++;
        snd_refresh(p);
    }
    sk_bank(0);
}
#define sk_trigger voice_trigger                     /* (a hit picks its bank: voices.c) */
/* bank B as new: the init kit's values (before the audio runs, or with it held) */
static void sk_b_init(void)
{
    uint8_t k[KIT_LEN];
    uint32_t i;
    kit_init_values(k);
    for (i = 0; i < KIT_LEN; i++)
        par_bk[1][kit_par(i)] = k[i];
    velo_mod[SK_V_HAT2].own = lfo_mod[SK_V_HAT2].own = lfo2_mod[SK_V_HAT2].own = 5;
    velo_mod[SK_V_DRUM4].own = lfo_mod[SK_V_DRUM4].own = lfo2_mod[SK_V_DRUM4].own = 0;
    sk_all_b = 1;
}
/* bank B's voice of the LXR's voice s (0: the drum, 5: the hi-hat) takes bank A's LXR sound of voice s */
static void sk_b_take(uint32_t s)
{
    uint32_t p;
    for (p = 0; p < NPAR; p++)
        if (par_sound(p) && par_voice(p) == s)
        {
            uint32_t x = *sk_kpar(0, p, 1);
            if (x == s + 1u && (p == PAR_XSRC1 + s || p == PAR_RETRIGGER_LFO1 + s || p == PAR_L2RTRG1 + s))
                x = VX_B[s] + 1u;                    /* (its own name: the new voice's) */
            *sk_kpar(1, p, 1) = (uint8_t)x;
        }
    sk_all_b = 1;
}
#endif
