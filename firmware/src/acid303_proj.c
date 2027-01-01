/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the 303s in a project (in project.c). Code written by Claude (Anthropic) for Marko Brajkovic. */
#if FMONACID
/* the project's part of it (K303, after KTS1): its version, then each 303 voice's: on, its knobs, the other machine's mix */
static __attribute__((noinline)) void a3_write(uint8_t *k)   /* (k: a kit's room, the caller's) */
{
    uint32_t vi, i, sh = pat_voices(&pat[sq.active]) != PV_FREE;
    if (sh)                                          /* (37: what the edit buffer of the project holds: the shared) */
        kit_get_row(KIT_SHARED, k);
    pw_bytes("K303", 4);
    pw_byte(1);                                      /* (its version) */
    pw_byte(3);
    pw_byte(A3K_N);
    pw_byte(A3_NPOST);
    for (vi = 0; vi < 3u; vi++) {
        pw_byte(a3_on[vi]);
        pw_bytes(a3_kn[vi], A3K_N);
        for (i = 0; i < A3_NPOST; i++)
            pw_byte(sh && a3_on[vi] ? k[kit_idx(A3_POST[i] + vi)] : a3_oth[vi][i]);
    }
}
static __attribute__((noinline)) void a3_read(void)  /* (past its tag) */
{
    uint32_t nv, nk, np, vi, i, x;
    (void)pr_byte();
    nv = pr_byte();
    nk = pr_byte();
    np = pr_byte();
    for (vi = 0; vi < nv && !pr.err; vi++) {
        uint32_t on = pr_byte();
        for (i = 0; i < nk; i++) {
            x = pr_byte();
            if (vi < 3u && i < A3K_N)
                a3_kn[vi][i] = (uint8_t)(x > A3K_MAX[i] ? A3K_MAX[i] : x);
        }
        for (i = 0; i < np; i++) {
            x = pr_byte();
            if (vi < 3u && i < A3_NPOST) {
                uint32_t m = A3_POST[i] < NUM_PARAMS ? par_max(A3_POST[i] + vi) : par_max_k(A3_POST[i] + vi);
                a3_oth[vi][i] = (uint8_t)(x > m ? m : x);
            }
        }
        if (vi < 3u && on)
            a3v_set(vi, 1);
    }
}
/* the rumble's (KRUM, after K303): its version, how many, the knobs, AUTO's groove */
static void rk_write(void)
{
    pw_bytes("KRUM", 4);
    pw_byte(1);
    pw_byte(RK_N);
    pw_bytes(rk, RK_N);
    pw_byte(rum_auto);
}
static void rk_read(void)                            /* (past its tag) */
{
    uint32_t n, i, x;
    (void)pr_byte();
    n = pr_byte();
    for (i = 0; i < n; i++) {
        x = pr_byte();
        if (i < RK_N)
            rk[i] = (uint8_t)(x > RK_MAX[i] ? RK_MAX[i] : x);
    }
    x = pr_byte();
    rum_auto = (uint8_t)(x < 6u ? x : 0u);
}
/* a project of 0.3: the rumble was Drum 1's model, its six knobs the model's */
static void rk_old(void)
{
    static const uint8_t K[5] = {RK_RUMB, RK_LEN, RK_SPCE, RK_PTCH, RK_TONE};
    uint8_t *m = a3_on[0] ? &a3_oth[0][A3_NPOST - 2u] : &par[PAR_MODEL1];   /* (A3_POST: PAR_MODEL1) */
    uint32_t i, t, k;
    if (*m == MD_NOISE) {
        *m = 0;
        for (i = 0; i < 5u; i++)
            rk[K[i]] = (uint8_t)(par[PAR_MDECAY1 + 6u * i] & 127u);
        rk[RK_STYL] = (uint8_t)((par[PAR_MDECAY1 + 30u] & 127u) * 9u / 128u);
        rk[RK_ON] = 1;
        for (t = 0; t < NUM_PATTERN; t++)            /* (its steps' locks: to the knobs' own codes) */
            for (k = 0; k < NUM_STEPS; k++)
                for (i = 0; i < 6u; i++) {
                    uint32_t c = par_to_autodest(PAR_MDECAY1 + 6u * i);
                    int32_t v = lk_get(&pat[t], 0, k, c);
                    if (v < 0)
                        continue;
                    lk_del(&pat[t], 0, k, c);
                    (void)lk_put(&pat[t], 0, k, RK_LK + (i < 5u ? K[i] : (uint32_t)RK_STYL),
                                 i < 5u ? (uint32_t)v : ((uint32_t)v & 127u) * 9u / 128u);
                }
    }
    rk_kit(kit_names[kit_loaded < NUM_KITS ? kit_loaded : 0]);
}
#endif
