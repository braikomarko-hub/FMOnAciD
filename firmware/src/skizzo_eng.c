/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the engine's second bank (sound.c sk_bank): its parameters from the main loop to the audio interrupt, a
 * track's hit in its voice's bank. Included after sound.c and kit.c.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#if SKIZZO
#define SKQ 128u
static uint16_t skq[SKQ];
static volatile uint32_t skq_w, skq_r;
static volatile uint8_t sk_all_b;                    /* every parameter of bank B's two voices again */
/* the main loop's write of bank B's parameter p (the LXR's numbers: the hi-hat's for voice 6, Drum 1's for voice 7) */
static void sk_par_set_b(uint32_t p, uint32_t v)
{
    if (p >= NPAR)
        return;
    par_bk[1][p] = (uint8_t)v;
    if (!par_sound(p))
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
static int sk_voice_b(uint32_t vi) { return vi == SK_V_HAT2 || vi == SK_V_DRUM4; }
/* a track's hit (the audio interrupt's) */
static void sk_trigger(uint32_t track, uint32_t vel, uint32_t note)
{
    int b = sk_voice_b(TRK_V(track));
    if (b)
        sk_bank(1);
    voice_trigger(track, vel, note);
    if (b)
        sk_bank(0);
}
/* bank B as new: the init kit's values (before the audio runs, or with it held) */
static void sk_b_init(void)
{
    uint8_t k[KIT_LEN];
    uint32_t i;
    kit_init_values(k);
    for (i = 0; i < KIT_LEN; i++)
        par_bk[1][kit_par(i)] = k[i];
    sk_all_b = 1;
}
/* bank B's voice of the LXR's voice s (0: the drum, 5: the hi-hat) takes bank A's sound of voice s as it is */
static void sk_b_take(uint32_t s)
{
    uint32_t p;
    for (p = 0; p < NPAR; p++)
        if (par_sound(p) && par_voice(p) == s)
            sk_par_set_b(p, par_bk[0][p]);
}
#endif
