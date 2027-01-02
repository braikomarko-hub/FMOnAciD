/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the 303 as a machine: switching a track, a new project's values.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#if FMONACID
/* FMOnAcid: track vi's machine, the 303 (on) or the LXR (the main loop). Its volume, shape and sends change places with
 * the other machine's, so each finds its own again; the steps are the track's */
/* the rumble on Drum 1 as its Model knob says, a 303 there aside; its knobs over the kick's heard (the main loop) */
static void rk_sync(void)
{
    uint32_t i;
    lk_in();
    rum_set(rk[RK_ON] && !a3_on[0]);
    for (i = 0; i < 9u; i++)
        snd_post(RK_KICK[i][0]);
    lk_out();
}
#if SKIZZO
static volatile uint8_t sk_all_b;                    /* (skizzo_eng.c) */
#define A3_P(i, vi) a3_pp(i, SK_SLOT[vi])
#define A3_PAR(vi) par_bk[SK_BANK(vi)]
#else
#define A3_P(i, vi) (A3_POST[i] + (vi))
#define A3_PAR(vi) par
#endif
#if SKIZZO
static void sk_b_init(void);                         /* (skizzo_eng.c) */
#endif
static void a3_repost(uint32_t vi)                   /* the voice's knobs sound again */
{
#if SKIZZO
    if (SK_BANK(vi)) {
        sk_all_b = 1;
        return;
    }
#endif
    (void)vi;
    snd_post_all();
}
static uint32_t a3_mix(const uint8_t *k, uint32_t i, uint32_t vi)   /* A3_POST i of a new 303 (k: the init kit): its, but
                                                      * the shape's drive off: the plain TB-303 */
{
    return A3_POST[i] == PAR_DRIVE1 ? 0u : k[kit_idx(A3_P(i, vi))];
}
static void a3_knobs_init(uint32_t vi, uint8_t *k)   /* the 303's own sound as new (CLEAR SOUND; k: a kit's room) */
{
    uint32_t i;
    kit_init_values(k);
    memcpy(a3_kn[vi], A3K_DEF, A3K_N);
    for (i = 0; i < A3_NHEARD; i++)
        A3_PAR(vi)[A3_P(i, vi)] = (uint8_t)a3_mix(k, i, vi);
    a3_repost(vi);
}
static uint8_t a3_fresh;                             /* a project read or made: the undos are another's (a3_service) */
static void a3_defaults(void)                        /* every track the LXR's; the 303s' knobs and mix as new */
{
    uint8_t k[KIT_LEN];
    uint32_t vi, i;
    a3_fresh = 1;
    memcpy(rk, RK_DEF, RK_N);
    memset(rk_lk, 255, RK_N);
    rum_set(0);
    kit_init_values(k);
    for (vi = 0; vi < A3_NV; vi++) {
        a3v_set(vi, 0);
        memcpy(a3_kn[vi], A3K_DEF, A3K_N);
        for (i = 0; i < A3_NPOST; i++)
            a3_oth[vi][i] = (uint8_t)(i < A3_NHEARD ? a3_mix(k, i, vi) : 0u);
    }
#if SKIZZO
    sk_b_init();                                     /* (bank A's comes with the kit loaded next; bank B's is here) */
#endif
}
static void a3_machine(uint32_t vi, int on)
{
    uint32_t i;
    if (vi >= A3_NV || a3_on[vi] == (uint8_t)(on != 0))
        return;
    lk_in();                                         /* (the audio interrupt held: no block between) */
    a3v_set(vi, on);
    for (i = 0; i < A3_NPOST; i++) {
        uint8_t x = A3_PAR(vi)[A3_P(i, vi)];
        A3_PAR(vi)[A3_P(i, vi)] = a3_oth[vi][i];
        a3_oth[vi][i] = x;
    }
    rum_set(rk[RK_ON] && !a3_on[0]);
#if SKIZZO
    if (!V_ISD(vi)) {                                /* (the smoothed volume and drive a drum keeps going: where they are) */
        vc[vi].vol_s = (int32_t)(q16_of(A3_PAR(vi)[A3_P(0, vi)]) >> 1) << 9;
        vc[vi].dks = dist_k(q16_of(A3_PAR(vi)[A3_P(2, vi)])) << 8;
    }
#endif
    a3_repost(vi);
    lk_out();
}
#endif
