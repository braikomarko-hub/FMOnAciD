/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the knobs (which parameter of the engine each one turns, its name, range and value as text), the factory
 * sounds of one track, the machine of a track. The main loop's.
 * A knob is a code: a kind (KN_*) and a number. Code written by Claude (Anthropic) for Marko Brajkovic. */
enum { KN_NONE = 0, KN_PAR = 0x1000, KN_A3 = 0x2000, KN_RK = 0x3000, KN_GLO = 0x4000, KN_X = 0x5000 };
#define KN_KIND(c) ((c) & 0xF000u)
#define KN_NUM(c) ((c) & 0x0FFFu)
enum { X_PUMP, X_COMP, X_MVOL, X_LEN, X_ROOT, X_SCALE, X_TEMPO, X_SWING, X_SLOT, X_SVEL, X_STYL, X_VOL, X_PAN, X_DLY,
       X_REV, X_FXB, X_DRIVE };
#define K(p) (KN_PAR + (p))
#define G(p) (KN_GLO + (p))
#define X(n) (KN_X + (n))
#define NSCALE 29u                                   /* (the scales: Elixir's, seq.c SCALE_MASK, in its numbers) */
static const uint16_t SCALE_MASK[NSCALE] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0x6B5, 0xAD5, 0x9AD, 0x4A9, 0x295, 0x4E9,
                                            0x489, 0x081, 0x5B3, 0x18D, 0x18B, 0x555, 0x56B, 0xAAD, 0x9CD, 0x9B3, 0x6DB,
                                            0xB6D, 0x6D5, 0x55B, 0x4A3, 0x463, 0x28D, 0x4A5};
static const char *const SCALE_NAME[NSCALE] = {"CHROM", "MAJOR", "MINOR", "DORIAN", "PHRYG", "MIXOLYD",
    "LYDIAN", "H MINOR", "MIN PNT", "MAJ PNT", "BLUES", "MINOR 7", "FIFTHS", "PHR DOM", "HIRAJO", "PELOG", "WHOLE T",
    "LOCRIAN", "MEL MIN", "HUN MIN", "DBL HRM", "DIM H-W", "DIM W-H", "LYD DOM", "ALTERED", "IN SEN", "IWATO", "KUMOI",
    "EGYPT"};
static const char *const NOTE12[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static uint8_t sk_ed[NTRACK];                        /* .. its knobs turned since */
static uint8_t sk_pre[NTRACK];                       /* each track's factory sound, 255 none picked */

/* ------------------------------------------------- a track's voice --- */
static uint32_t sk_slot(uint32_t t) { return SK_SLOT[sk_trk_v[t]]; }   /* its number in the LXR's parameters, 0 .. 5 */
static uint32_t sk_bnk(uint32_t t) { return SK_BANK(sk_trk_v[t]); }
static uint32_t sk_rd(uint32_t t, uint32_t p) { return par_bk[sk_bnk(t)][p]; }   /* as it sounds */
static void sk_wr(uint32_t t, uint32_t p, uint32_t v)
{
    if (sk_bnk(t))
        sk_par_set_b(p, v);
    else
        par_set(p, v);
}
static int sk_in6(uint32_t p, uint32_t p1) { return p >= p1 && p < p1 + 6u; }
static uint32_t sk_pmax(uint32_t p)                  /* (a voice's name: to 8 here, the LXR's menus stop at 6) */
{
    return sk_in6(p, PAR_XSRC1) || sk_in6(p, PAR_RETRIGGER_LFO1) || sk_in6(p, PAR_L2RTRG1) ? 8u
         : p < NUM_PARAMS ? par_max(p) : par_max_k(p);
}

/* ------------------------------------------------------- the pages --- */
/* the rows of the SOUND page, an LXR track's by its voice's slot (0: a drum's, + the slot; 3 snare, 4 cymbal, 5 hat);
 * the parameters a drum has three of a kind in a row: numbered from the first drum's */
typedef struct { uint16_t p; uint8_t step; const char *nm; } sk_kd_t;   /* step: what the next drum adds */
#define NSROW 4u
static const sk_kd_t SK_DRUM[3][4] = {
    {{PAR_COARSE1, 2, "TUNE"}, {PAR_VELOD1, 2, "DECAY"}, {PAR_MODAMNT1, 1, "P.MOD"}, {PAR_MOD_EG1, 1, "P.DEC"}},
    {{PAR_FILTER_FREQ_1, 1, "FILTER"}, {PAR_RESO_1, 1, "RESO"}, {PAR_DRIVE1, 1, "DRIVE"}, {PAR_TRANS1_VOL, 1, "CLICK"}},
    {{PAR_FMAMNT1, 2, "FM AMT"}, {PAR_FM_FREQ1, 2, "FM FRQ"}, {PAR_OSC_WAVE_DRUM1, 1, "WAVE"}, {0, 0, "PAN"}}};
static const sk_kd_t SK_SNARE_K[3][4] = {
    {{PAR_COARSE4, 0, "TUNE"}, {PAR_VELOD4, 0, "DECAY"}, {PAR_MODAMNT4, 0, "P.MOD"}, {PAR_MOD_EG4, 0, "P.DEC"}},
    {{PAR_FILTER_FREQ_4, 0, "FILTER"}, {PAR_RESO_4, 0, "RESO"}, {PAR_SNARE_DISTORTION, 0, "DRIVE"}, {PAR_TRANS4_VOL, 0, "CLICK"}},
    {{PAR_MIX1, 0, "NOISE"}, {PAR_NOISE_FREQ1, 0, "N.FREQ"}, {PAR_OSC_WAVE_SNARE, 0, "WAVE"}, {0, 0, "PAN"}}};
static const sk_kd_t SK_CYM_K[3][4] = {
    {{PAR_COARSE5, 0, "TUNE"}, {PAR_VELOD5, 0, "DECAY"}, {PAR_FILTER_FREQ_5, 0, "FILTER"}, {PAR_RESO_5, 0, "RESO"}},
    {{PAR_MOD_OSC_GAIN1_CYM, 0, "FM1"}, {PAR_MOD_OSC_F1_CYM, 0, "FRQ1"}, {PAR_MOD_OSC_GAIN2_CYM, 0, "FM2"}, {PAR_MOD_OSC_F2_CYM, 0, "FRQ2"}},
    {{PAR_CYMBAL_DISTORTION, 0, "DRIVE"}, {PAR_TRANS5_VOL, 0, "CLICK"}, {PAR_WAVE1_CYM, 0, "WAVE"}, {0, 0, "PAN"}}};
static const sk_kd_t SK_HAT_K[3][4] = {
    {{PAR_COARSE6, 0, "TUNE"}, {PAR_VELOD6_CLOSED, 0, "DECAY"}, {PAR_FILTER_FREQ_6, 0, "FILTER"}, {PAR_RESO_6, 0, "RESO"}},
    {{PAR_MOD_OSC_GAIN1, 0, "FM1"}, {PAR_MOD_OSC_F1, 0, "FRQ1"}, {PAR_MOD_OSC_GAIN2, 0, "FM2"}, {PAR_MOD_OSC_F2, 0, "FRQ2"}},
    {{PAR_HAT_DISTORTION, 0, "DRIVE"}, {PAR_TRANS6_VOL, 0, "CLICK"}, {PAR_WAVE1_HH, 0, "WAVE"}, {0, 0, "PAN"}}};
static const sk_kd_t *sk_kd(uint32_t t, uint32_t row, uint32_t i)
{
    uint32_t s = sk_slot(t);
    return s < 3u ? &SK_DRUM[row][i] : s == 3u ? &SK_SNARE_K[row][i] : s == 4u ? &SK_CYM_K[row][i] : &SK_HAT_K[row][i];
}
static uint32_t sk_kcode(uint32_t t, uint32_t row, uint32_t i)   /* knob i of sound row `row` (0 .. 2) of an LXR track */
{
    const sk_kd_t *k = sk_kd(t, row, i);
    if (!k->p)
        return X(X_PAN);
    if (k->p == PAR_VELOD6_CLOSED && sk_trk_open[t])
        return K(PAR_VELOD6_OPEN);
    return K(k->p + (sk_slot(t) < 3u ? sk_slot(t) * k->step : 0u));
}
static const uint16_t SK_SENDS[4] = {X(X_DLY), X(X_REV), X(X_FXB), X(X_VOL)};
static const uint16_t SK_RUM[2][4] = {{KN_RK + RK_RUMB, KN_RK + RK_LEN, KN_RK + RK_SPCE, KN_RK + RK_PTCH},
                                      {KN_RK + RK_TONE, KN_RK + RK_RING, KN_RK + RK_DUCK, X(X_STYL)}};
static const uint16_t SK_303[3][4] = {{KN_A3 + A3K_CUT, KN_A3 + A3K_RES, KN_A3 + A3K_ENV, KN_A3 + A3K_DEC},
                                      {KN_A3 + A3K_ACC, KN_A3 + A3K_WAVE, KN_A3 + A3K_TUNE, X(X_VOL)},
                                      {X(X_DLY), X(X_REV), X(X_FXB), X(X_DRIVE)}};
static const uint16_t SK_FX[4][4] = {{G(PAR_DLY_TIME), G(PAR_DLY_FB), G(PAR_FX_DELAY_TYPE), G(PAR_DLY_LEVEL)},
                                     {G(PAR_REV_SIZE), G(PAR_REV_DAMP), G(PAR_REV_TYPE), G(PAR_REV_LEVEL)},
                                     {G(PAR_FX_TYPE), G(PAR_FX_P1), G(PAR_FX_P2), G(PAR_FX_P3)},
                                     {X(X_PUMP), X(X_COMP), G(PAR_MDIRT_AMT), X(X_MVOL)}};
static const uint16_t SK_MIXL[4] = {X(X_VOL), X(X_PAN), X(X_DLY), X(X_REV)};
static const uint16_t SK_PATK[4] = {X(X_LEN), X(X_ROOT), X(X_SCALE), X(X_TEMPO)};
static const uint16_t SK_SHIFTK[4] = {X(X_TEMPO), X(X_SWING), X(X_LEN), X(X_VOL)};
static uint32_t sk_srows(uint32_t t) { return sk_a3(t) ? 3u : t == 0u ? 6u : 4u; }   /* SOUND's rows */
static void sk_srow(uint32_t t, uint32_t row, uint16_t out[4])
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        out[i] = sk_a3(t) ? SK_303[row < 3u ? row : 0u][i] : row < 3u ? (uint16_t)sk_kcode(t, row, i)
               : row == 3u ? SK_SENDS[i] : SK_RUM[(row - 4u) & 1u][i];
}
static void sk_home4(uint32_t t, uint16_t out[4])    /* HOME's four: the sound's first row, VOLUME on the last */
{
    sk_srow(t, 0, out);
    if (!sk_a3(t))
        out[3] = X(X_VOL);
}

/* ------------------------------------------------------ the values --- */
static uint32_t sk_xpar(uint32_t t, uint32_t n)      /* a mix knob's parameter: the track's own (either machine's) */
{
    static const uint8_t I[6] = {0, 1, 13, 12, 11, 2};   /* (A3_POST: volume, pan, the delay's send, the reverb's, the bus's, drive) */
    return a3_pp(I[n - X_VOL], sk_slot(t));
}
static const uint8_t SK_FXT[6] = {FX_OFF, FX_RING, FX_COMP, FX_PHASER, FX_FLANGER, FX_SHIFT};   /* (the bus's that Elixir kept) */
static const uint8_t SK_DLT[5] = {DELAY_OFF, DELAY_NORMAL, DELAY_PINGPONG, DELAY_TAPE, DELAY_TAPEPP};
static uint32_t sk_at(const uint8_t *l, uint32_t n, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < n && l[i] != v; i++)
        ;
    return i < n ? i : 0u;
}
static uint32_t ui_slot_get(void);
static void ui_slot_set(uint32_t v);
static uint32_t ui_svel_get(void);
static void ui_svel_set(uint32_t v);
static uint32_t kn_min(uint32_t c)
{
    return c == X(X_LEN) || c == X(X_SVEL) ? 1u : c == X(X_TEMPO) ? SK_BPM_EXT : c == X(X_SWING) ? 50u : 0u;
}
static uint32_t kn_max(uint32_t c)
{
    uint32_t n = KN_NUM(c);
    switch (KN_KIND(c)) {
    case KN_PAR: return sk_pmax(n);
    case KN_A3: return A3K_MAX[n];
    case KN_RK: return RK_MAX[n];
    case KN_GLO:
        return n == PAR_FX_TYPE ? sizeof SK_FXT - 1u : n == PAR_FX_DELAY_TYPE ? sizeof SK_DLT - 1u : sk_pmax(n);
    case KN_X:
        return n == X_LEN ? SK_NSTEP : n == X_ROOT ? 11u : n == X_SCALE ? NSCALE - 1u : n == X_TEMPO ? SK_BPM_MAX
             : n == X_SWING ? 80u : n == X_SLOT ? 4u : n == X_STYL ? 10u : 127u;
    default: return 0;
    }
}
static uint32_t kn_get(uint32_t c, uint32_t t)
{
    uint32_t n = KN_NUM(c);
    const sk_pat_t *p = &sk_pat[sk_shown()];
    switch (KN_KIND(c)) {
    case KN_PAR: return sk_rd(t, n);
    case KN_A3: return a3_kn[sk_trk_v[t]][n];
    case KN_RK: return rk[n];
    case KN_GLO:
        return n == PAR_FX_TYPE ? sk_at(SK_FXT, sizeof SK_FXT, par_bk[0][n])
             : n == PAR_FX_DELAY_TYPE ? sk_at(SK_DLT, sizeof SK_DLT, par_bk[0][n]) : par_bk[0][n];
    case KN_X:
        switch (n) {
        case X_PUMP: return sg.pump;
        case X_COMP: return sg.comp;
        case X_MVOL: return sg.mvol;
        case X_LEN: return sk_len(p, t);
        case X_ROOT: return p->root;
        case X_SCALE: return p->scale;
        case X_TEMPO: return sg.bpm;
        case X_SWING: return sg.swing;
        case X_SLOT: return ui_slot_get();
        case X_SVEL: return ui_svel_get();
        case X_STYL: return rk[RK_ON] ? rk[RK_STYL] + 1u : 0u;
        default: return sk_rd(t, sk_xpar(t, n));
        }
    default: return 0;
    }
}
static void sk_comp_set(uint32_t v)                  /* one knob: 4:1, the threshold down from 0 to -6 dB x 3.4, the gain made up */
{
    sg.comp = (uint8_t)v;
    par_set(PAR_MC_RATIO, v ? 4u : 0u);              /* (4:1; the attack and the release as new: ~1 ms, ~0.2 s) */
    par_set(PAR_MC_THR, 127u - v * 54u / 127u);
    par_set(PAR_MC_GAIN, v * 40u / 127u);
}
static void sk_keep_hand(uint32_t t);                /* (sk_edit.c) */
static void sk_len_set(uint32_t t, uint32_t v)       /* longer: a step never written (velocity 0) repeats the bar before, one
                                                      * that was there comes back; a detent or many at once, the same */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t s;
    sk_keep_hand(t);
    lk_in();
    for (s = 16; s < v; s++)
        if (!p->v[t][s]) {
            p->v[t][s] = p->v[t][s - 16u];
            p->n[t][s] = p->n[t][s - 16u];
        }
    p->len[t] = (uint8_t)v;
    lk_out();
}
static void kn_set(uint32_t c, uint32_t t, uint32_t v)
{
    uint32_t n = KN_NUM(c);
    sk_pat_t *p = &sk_pat[sk_shown()];
    v = (uint32_t)clamp32((int32_t)v, (int32_t)kn_min(c), (int32_t)kn_max(c));
    switch (KN_KIND(c)) {
    case KN_PAR: sk_wr(t, n, v); sk_ed[t] = 1; return;
    case KN_A3: a3_kn[sk_trk_v[t]][n] = (uint8_t)v; return;
    case KN_RK: rk[n] = (uint8_t)v; return;
    case KN_GLO: par_set(n, n == PAR_FX_TYPE ? SK_FXT[v] : n == PAR_FX_DELAY_TYPE ? SK_DLT[v] : v); return;
    case KN_X: break;
    default: return;
    }
    switch (n) {
    case X_PUMP: sg.pump = (uint8_t)v; return;
    case X_COMP: sk_comp_set(v); return;
    case X_MVOL: sg.mvol = out_vol = (uint8_t)v; return;
    case X_LEN: sk_len_set(t, v); return;
    case X_ROOT: p->root = (uint8_t)v; return;
    case X_SCALE: p->scale = (uint8_t)v; return;
    case X_TEMPO: sg.bpm = (uint16_t)v; sk_tempo_new = 1; return;
    case X_SWING: sg.swing = (uint8_t)v; return;
    case X_SLOT: ui_slot_set(v); return;
    case X_SVEL: ui_svel_set(v); return;
    case X_STYL:
        if (v)
            rk[RK_STYL] = (uint8_t)(v - 1u);
        if (rk[RK_ON] != (v != 0u)) {
            rk[RK_ON] = v != 0u;
            rk_sync();
        }
        return;
    default: sk_wr(t, sk_xpar(t, n), v); return;
    }
}
static const char *kn_name(uint32_t c, uint32_t t)
{
    static const char *const A3N[7] = {"CUTOFF", "RESO", "ENV", "DECAY", "ACCENT", "WAVE", "TUNE"};
    static const char *const XN[] = {"PUMP", "COMP", "VOL", "LENGTH", "ROOT", "SCALE", "TEMPO", "SWING", "SLOT", "STEP VOL",
                                     "STYLE", "VOLUME", "PAN", "DELAY", "REVERB", "FX BUS", "DRIVE"};
    static const char *const RN[9] = {"", "", "RUMB", "LEN", "SPCE", "PTCH", "TONE", "RING", "DUCK"};
    static const char *const P[NFX][3] = {{"-", "-", "-"}, {"-", "-", "-"}, {"FREQ", "-", "-"}, {"ATTACK", "RELEAS", "THRESH"},
        {"-", "-", "-"}, {"RATE", "DEPTH", "FDBK"}, {"RATE", "DEPTH", "FDBK"}, {"-", "-", "-"}, {"SHIFT", "FDBK", "DELAY"}};
    uint32_t n = KN_NUM(c), r, i;
    switch (KN_KIND(c)) {
    case KN_PAR:
        for (r = 0; r < 3u; r++)
            for (i = 0; i < 4u; i++)
                if (sk_kcode(t, r, i) == c)
                    return sk_kd(t, r, i)->nm;
        return "";
    case KN_A3: return n < 7u ? A3N[n] : "";
    case KN_RK: return n < 9u ? RN[n] : "";
    case KN_GLO:
        switch (n) {
        case PAR_DLY_TIME: return "TIME";
        case PAR_DLY_FB: return "FDBK";
        case PAR_DLY_LEVEL: case PAR_REV_LEVEL: return "LEVEL";
        case PAR_REV_SIZE: return "SIZE";
        case PAR_REV_DAMP: return "DAMP";
        case PAR_MDIRT_AMT: return "DIRT";
        case PAR_FX_P1: case PAR_FX_P2: case PAR_FX_P3:
            return P[par_bk[0][PAR_FX_TYPE] < NFX ? par_bk[0][PAR_FX_TYPE] : 0u][n - PAR_FX_P1];
        default: return "TYPE";
        }
    case KN_X: return n < sizeof XN / sizeof XN[0] ? XN[n] : "";
    default: return "";
    }
}
static void kn_fmt(char *b, uint32_t c, uint32_t t, uint32_t m)   /* the value as text */
{
    uint32_t n = KN_NUM(c), v = kn_get(c, t);
    b[0] = 0;
    switch (KN_KIND(c)) {
    case KN_NONE: return;
    case KN_PAR: par_format(b, n, v, m); return;
    case KN_A3:
        if (n == A3K_WAVE)
            put_str(b, v ? "SQR" : "SAW", m);
        else if (n == A3K_TUNE) {
            b[0] = '+';
            put_int(b + (v > 64u), (int32_t)v - 64);
        } else
            put_int(b, (int32_t)v);
        return;
    case KN_GLO:
        if (n == PAR_DLY_TIME && fx.d_sync) {
            static const char *const NV[NSYNCV] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4",
                                                   "1/2T", "1/4.", "1/2"};
            uint32_t i = ((v * 65536u / 127u) * NSYNCV) >> 16;
            put_str(b, NV[i < NSYNCV ? i : NSYNCV - 1u], m);
        } else if (n == PAR_FX_DELAY_TYPE) {
            static const char *const D[5] = {"OFF", "MONO", "PINGP", "TAPE", "TAPE PP"};
            put_str(b, D[v < 5u ? v : 0u], m);
        } else if (n == PAR_FX_TYPE) {
            put_str(b, L_FX[SK_FXT[v < 6u ? v : 0u]], m);
        } else
            par_format(b, n, v, m);
        return;
    case KN_X:
        switch (n) {
        case X_ROOT: put_str(b, NOTE12[v % 12u], m); return;
        case X_SCALE: put_str(b, SCALE_NAME[v < NSCALE ? v : 0u], m); return;
        case X_TEMPO:
            if (v <= SK_BPM_EXT)
                put_str(b, "MIDI", m);
            else
                put_int(b, (int32_t)v);
            return;
        case X_SWING: put_str(put_int(b, (int32_t)v), "%", 2); return;
        case X_SLOT:
            if (v < 4u)
                put_int(b, (int32_t)v + 1);
            else
                put_str(b, "AUTO", m);
            return;
        case X_STYL: {
            static const char *const S[11] = {"OFF", "WASH", "ROLL", "LIMP", "TRIP", "REV", "FAST", "OFFB", "SUB", "SWEL", "AUTO"};
            put_str(b, S[v < 11u ? v : 0u], m);
            return;
        }
        case X_PAN: par_format(b, sk_xpar(t, n), v, m); return;
        default: put_int(b, (int32_t)v); return;
        }
    default: put_int(b, (int32_t)v); return;
    }
}
static int kn_dead(uint32_t c)                       /* turns nothing now */
{
    return c == KN_NONE || (KN_KIND(c) == KN_GLO && KN_NUM(c) >= PAR_FX_P1 && KN_NUM(c) <= PAR_FX_P3 && kn_name(c, 0)[0] == '-');
}
static void kn_turn(uint32_t c, uint32_t t, int32_t d, uint32_t fast)   /* d detents; fast: x 1, 2, 4 */
{
    uint32_t v = kn_get(c, t), mx = kn_max(c), mn = kn_min(c);
    int32_t w;
    if (kn_dead(c) || !d)
        return;
    if (c == G(PAR_DLY_TIME) && fx.d_sync) {         /* (a note value a detent) */
        int32_t i = (int32_t)(((v * 65536u / 127u) * NSYNCV) >> 16) + (d > 0 ? 1 : -1);
        i = clamp32(i, 0, (int32_t)NSYNCV - 1);
        kn_set(c, t, (uint32_t)((2 * i + 1) * 127 / 24));
        return;
    }
    w = (int32_t)v + d * (mx - mn > 40u && c != X(X_LEN) ? (int32_t)fast : 1);
    w = clamp32(w, (int32_t)mn, (int32_t)mx);
    if (c == KN_X + X_TEMPO && sk.running && (w <= (int32_t)SK_BPM_EXT) != sk.ext)
        w = sk.ext ? (int32_t)v : (int32_t)SK_BPM_EXT + 1;   /* (to or from the MIDI clock: stopped only) */
    if ((uint32_t)w != v)
        kn_set(c, t, (uint32_t)w);
}

/* ------------------------------------------- the factory sounds --- */
/* The 85 factory kits, one voice at a time: a drum track has the three drums of each (its own first), the snare, the
 * cymbal and the hats their own kind's. The mixer's (volume, pan, sends, choke) stays as the track has it. */
static uint32_t sk_pre_n(uint32_t t) { return sk_slot(t) < 3u ? 3u * FACTORY_NKITS : FACTORY_NKITS; }
static uint32_t sk_pre_from(uint32_t t, uint32_t i)  /* the kit's voice sound i comes from */
{
    uint32_t s = sk_slot(t);
    return s < 3u ? (s + sk_bnk(t) + i / FACTORY_NKITS) % 3u : s;
}
static void sk_pre_name(uint32_t t, uint32_t i, char *b)   /* "Badonka 1": the kit, a drum's number */
{
    uint32_t n = KIT_NAME_LEN;
    kit_factory_name(i % FACTORY_NKITS, b);
    while (n && b[n - 1u] == ' ')
        n--;
    b[n] = 0;
    if (sk_slot(t) < 3u) {
        b[n] = ' ';
        b[n + 1u] = (char)('1' + sk_pre_from(t, i));
        b[n + 2u] = 0;
    }
}
static int sk_mixpar(uint32_t p)                     /* the mixer's, kept */
{
    static const uint16_t M[] = {PAR_VOL1, PAR_FX_SEND1, PAR_REV_SEND1, PAR_DSEND1, PAR_CHOKE1, PAR_AUDIO_OUT1, PAR_GATE1};
    uint32_t i;
    for (i = 0; i < sizeof M / sizeof M[0]; i++)
        if (p >= M[i] && p < M[i] + 6u)
            return 1;
    return (p >= PAR_PAN1 && p <= PAR_PAN3) || (p >= PAR_PAN4 && p <= PAR_PAN6);
}
static uint32_t sk_pre_step(uint32_t t, uint32_t i, int32_t d)   /* the sound d on, round the list */
{
    int32_t m = (int32_t)sk_pre_n(t);
    i = (uint32_t)((((int32_t)i + d) % m + m) % m);
    if (sk_slot(t) < 3u && i % FACTORY_NKITS == 80u && sk_pre_from(t, i) == 1u)   /* (the kit Acid's second drum: silent) */
        i = (uint32_t)(((int32_t)i + (d > 0 ? 1 : m - 1)) % m);
    return i;
}
static void sk_preset(uint32_t t, uint32_t idx)
{
    uint8_t k[KIT_LEN];
    uint16_t src[96];
    uint32_t to = sk_slot(t), b = sk_bnk(t), from, i, n = 0, j = 0, lo, hi, tlo, lfo, sel = sk_trk_v[t] + 1u;
    if (idx >= sk_pre_n(t) || sk_a3(t))
        return;
    from = sk_pre_from(t, idx);
    kit_factory_values(idx % FACTORY_NKITS, k);
    for (i = 0; i < KIT_LEN; i++)                    /* (a drum's parameters come in the same order as another's) */
        if (par_voice(kit_par(i)) == from && n < 96u)
            src[n++] = (uint16_t)i;
    lo = MOD_TARGET_VOICE[from][0];
    hi = MOD_TARGET_VOICE[from][1];
    tlo = MOD_TARGET_VOICE[to][0];
    lfo = k[kit_idx(PAR_VOICE_LFO1 + from)] == from + 1u && !tgt_dly(k[kit_idx(PAR_TARGET_LFO1 + from)]);
    for (i = 0; i < KIT_LEN && j < n; i++) {
        uint32_t p = kit_par(i), x, m;
        if (par_voice(p) != to)
            continue;
        x = k[src[j++]];
        if (sk_mixpar(p))
            continue;
        if (sk_in6(p, PAR_VEL_DEST_1) || sk_in6(p, PAR_L2TGT1) || sk_in6(p, PAR_TARGET_LFO1)) {
            if (x >= lo && x <= hi)
                x = x - lo + tlo;
            else if (x < NUM_MOD_TARGETS || tgt_dly(x))
                x = 0;                               /* (another voice's, the delay's: this track alone) */
        } else if (sk_in6(p, PAR_VOICE_LFO1)) {
            x = to + 1u;
        } else if (sk_in6(p, PAR_AMOUNT_LFO1)) {
            x = lfo ? x : 0u;
        } else if (sk_in6(p, PAR_XSRC1)) {
            x = 0;
        } else if (sk_in6(p, PAR_RETRIGGER_LFO1) || sk_in6(p, PAR_L2RTRG1)) {
            x = x == from + 1u ? sel : 0u;
        }
        m = sk_pmax(p);
        *sk_kpar(b, p, 1) = (uint8_t)(x > m ? m : x);
    }
    if (b)
        sk_all_b = 1;
    else
        snd_post_all();
    sk_pre[t] = (uint8_t)idx;
    sk_ed[t] = 0;
}
/* a sound with its knobs turned isn't lost under PRESETS: it is kept beside the factory one it came from, one detent
 * past it, until another edited sound of the track takes its place */
static struct { uint8_t on, at, v[96]; } sk_my[NTRACK];
static void sk_mine(uint32_t t, int put)
{
    uint32_t i, n = 0;
    for (i = 0; i < KIT_LEN && n < 96u; i++) {
        uint32_t p = kit_par(i);
        if (par_voice(p) != sk_slot(t) || sk_mixpar(p))
            continue;
        if (put)
            *sk_kpar(sk_bnk(t), p, 1) = sk_my[t].v[n];
        else
            sk_my[t].v[n] = *sk_kpar(sk_bnk(t), p, 1);
        n++;
    }
    if (put) {
        if (sk_bnk(t))
            sk_all_b = 1;
        else
            snd_post_all();
        sk_pre[t] = sk_my[t].at;
        sk_ed[t] = 1;
    } else {
        sk_my[t].on = 1;
        sk_my[t].at = sk_pre[t];
    }
}
static void sk_pre_turn(uint32_t t, int32_t d)       /* PRESETS, one detent: d 1 or -1 */
{
    uint32_t i = sk_pre[t] < sk_pre_n(t) ? sk_pre[t] : 0u;
    if (sk_ed[t]) {
        sk_mine(t, 0);
        sk_preset(t, d > 0 ? sk_pre_step(t, i, 1) : i);
    } else if (sk_my[t].on && (d > 0 ? i : sk_pre_step(t, i, -1)) == sk_my[t].at) {
        sk_mine(t, 1);
    } else {
        sk_preset(t, sk_pre_step(t, i, d));
    }
}

/* ----------------------------------------------------- the machine --- */
#ifndef SK_303_MAX
#define SK_303_MAX 2u                                /* (until the FM-1 has said how many it can play) */
#endif
static uint32_t sk_n303(void)
{
    uint32_t t, n = 0;
    for (t = 0; t < NTRACK; t++)
        n += sk_a3(t) != 0u;
    return n;
}
static int sk_machine(uint32_t t, int on)            /* 0: done, 1: no room for another 303 */
{
    if (on && !sk_a3(t) && sk_n303() >= SK_303_MAX)
        return 1;
    lk_in();
    voice_hold(t, 0);
    sk.glen[t] = 0;
    sk.hear_left[t] = 0;
    sk.mkey[t] = 0;
    sk.tie &= (uint8_t)~(1u << t);
    a3_machine(sk_trk_v[t], on);
    if (t == 0u)
        rk_sync();
    lk_out();
    return 0;
}

/* ------------------------------------------------- a new project --- */
static void sk_snd_new(void)                         /* (the audio held or not yet running) */
{
    static const uint8_t VOL[NTRACK] = {110, 96, 80, 80, 96, 96, 80, 90};
    uint8_t k[KIT_LEN];
    uint32_t t;
    memset(sk_my, 0, sizeof sk_my);
    a3_defaults();                                   /* (every track the LXR's; bank B as new) */
    kit_init_values(k);
    memcpy(morph_par, k, KIT_LEN);
    for (t = 0; t < KIT_LEN; t++)
        par_bk[0][kit_par(t)] = k[t];
    for (t = 0; t < NTRACK; t++) {
        sk_preset(t, 0);
        sk_wr(t, sk_xpar(t, X_VOL), VOL[t]);
    }
    sk_wr(2, PAR_CHOKE1 + 5u, 1);                    /* the hats cut each other, as they did sharing one voice */
    sk_wr(3, PAR_CHOKE1 + 5u, 1);
    a3_machine(sk_trk_v[4], 1);
    a3_machine(sk_trk_v[5], 1);
    for (t = 4; t < 6u; t++)
        sk_wr(t, sk_xpar(t, X_VOL), VOL[t]);
    sk_comp_set(0);
    rk_sync();
    snd_post_all();
    sk_all_b = 1;
}
#undef K
#undef G
#undef X
#define KX(n) (KN_X + (n))
