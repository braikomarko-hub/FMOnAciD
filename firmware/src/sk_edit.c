/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: what changes a track's steps: the taps, the tools (new, vary, rotate, clear, copy) and their undo, 16 back.
 * The 303's line maker and its variation are FMOnAcid's (after ACID-1, Seppo L., GPL-3.0-only,
 * github.com/seppolanden-debug/303), in the pattern's own scale; the rhythm makers are SkiZzo's.
 * Everything here works on track t of the pattern shown. Code written by Claude (Anthropic) for Marko Brajkovic. */
#define SK_NUNDO 16u
typedef struct { uint8_t pat, trk, len, rsv; uint8_t v[SK_NSTEP], n[SK_NSTEP]; } sk_undo_t;
static sk_undo_t sk_un[SK_NUNDO] POOL;
static uint32_t sk_unn, sk_rng, sk_hand_ms;
static uint8_t sk_hand;                              /* the last undo was kept by an edit by hand: more within 2 s join it */
static void ui_message(const char *s);

static uint32_t sk_rnd(uint32_t n)                   /* 0 .. n - 1 (xorshift32) */
{
    uint32_t x = sk_rng ? sk_rng : (fm1_ms * 2654435761u) | 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    sk_rng = x;
    return (uint32_t)(((uint64_t)x * n) >> 32);
}
/* ------------------------------------------------------------- undo --- */
static void sk_un_drop(uint32_t i)
{
    for (; i + 1u < sk_unn; i++)
        sk_un[i] = sk_un[i + 1u];
    sk_unn--;
}
static void sk_keep(uint32_t t)                      /* the track as it is, before a change */
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    sk_undo_t *u;
    if (sk_unn == SK_NUNDO)
        sk_un_drop(0);
    u = &sk_un[sk_unn++];
    u->pat = (uint8_t)sk_shown();
    u->trk = (uint8_t)t;
    u->len = p->len[t];
    u->rsv = 0;
    memcpy(u->v, p->v[t], SK_NSTEP);
    memcpy(u->n, p->n[t], SK_NSTEP);
    sk_hand = 0;
}
static void sk_keep_hand(uint32_t t)                 /* .. before an edit by hand */
{
    const sk_undo_t *u = sk_unn ? &sk_un[sk_unn - 1u] : 0;
    if (!(sk_hand && u && u->trk == t && u->pat == sk_shown() && fm1_ms - sk_hand_ms < 2000u))
        sk_keep(t);
    sk_hand = 1;
    sk_hand_ms = fm1_ms;
}
static void sk_undo(uint32_t t)                      /* this track's last change in this pattern, taken back */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t i = sk_unn;
    while (i && !(sk_un[i - 1u].trk == t && sk_un[i - 1u].pat == sk_shown()))
        i--;
    if (!i) {
        ui_message("NOTHING TO UNDO");
        return;
    }
    i--;
    lk_in();
    memcpy(p->v[t], sk_un[i].v, SK_NSTEP);
    memcpy(p->n[t], sk_un[i].n, SK_NSTEP);
    p->len[t] = sk_un[i].len;
    lk_out();
    sk_un_drop(i);
    sk_hand = 0;
    ui_message("UNDONE");
}
/* a track's new steps, built aside and put in at once */
static uint8_t sk_bv[SK_NSTEP], sk_bn[SK_NSTEP];
static void sk_grab(uint32_t t)
{
    memcpy(sk_bv, sk_pat[sk_shown()].v[t], SK_NSTEP);
    memcpy(sk_bn, sk_pat[sk_shown()].n[t], SK_NSTEP);
}
static void sk_put(uint32_t t)
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    lk_in();
    memcpy(p->v[t], sk_bv, SK_NSTEP);
    memcpy(p->n[t], sk_bn, SK_NSTEP);
    lk_out();
}

/* ------------------------------------------------------ steps by hand --- */
static int sk_isacc(uint32_t v) { return (v & SK_VEL) >= SK_ACCV; }
static void sk_tap(uint32_t t, uint32_t s)
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t v = p->v[t][s], n = p->n[t][s], on = v & SK_ON;
    sk_keep_hand(t);
    if (!sk_a3(t)) {
        p->v[t][s] = (uint8_t)(v & SK_VEL ? v ^ SK_ON : SK_ON | SK_VDEF);
        return;
    }
    /* rest, note, slide, accent, accent + slide, rest */
    if (!on) {
        v = SK_ON | SK_VDEF, n &= ~SK_SLD;
    } else if (!sk_isacc(v) && !(n & SK_SLD)) {
        n |= SK_SLD;
    } else if (!sk_isacc(v)) {
        v = SK_ON | SK_VACC, n &= ~SK_SLD;
    } else if (!(n & SK_SLD)) {
        n |= SK_SLD;
    } else {
        v = SK_VDEF, n &= ~SK_SLD;
    }
    lk_in();
    p->v[t][s] = (uint8_t)v;
    p->n[t][s] = (uint8_t)n;
    lk_out();
}
static void sk_mark(uint32_t t, uint32_t s, uint32_t m)   /* a 303's accent (1) or slide (2) on or off; a rest: a note with it */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t v = p->v[t][s], n = p->n[t][s];
    sk_keep_hand(t);
    if (!(v & SK_ON)) {
        v = SK_ON | (m == 1u ? SK_VACC : SK_VDEF);
        n = (n & 0x7Fu) | (m == 2u ? SK_SLD : 0u);
    } else if (m == 1u) {
        v = SK_ON | (sk_isacc(v) ? SK_VDEF : SK_VACC);
    } else {
        n ^= SK_SLD;
    }
    lk_in();
    p->v[t][s] = (uint8_t)v;
    p->n[t][s] = (uint8_t)n;
    lk_out();
}
static uint32_t sk_nclamp(int32_t n) { return (uint32_t)clamp32(n, (int32_t)A3_NOTE_LO, (int32_t)(A3_NOTE_LO + A3_NOTE_N - 1u)); }
static void sk_pitch(uint32_t t, uint32_t s, int32_t d)   /* a 303 step's note, d semitones on; a rest: its note, on */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    int32_t n = (int32_t)(p->n[t][s] & 0x7Fu);
    sk_keep_hand(t);
    if (!((d == 12 || d == -12) && sk_nclamp(n + d) != (uint32_t)(n + d)))   /* (an octave past the end: none) */
        n += d;
    p->n[t][s] = (uint8_t)((p->n[t][s] & SK_SLD) | sk_nclamp(n));
    p->v[t][s] |= SK_ON;
    sk_hear(t, sk_nclamp(n), sk_isacc(p->v[t][s]) ? SK_VACC : SK_VDEF);
}
static void sk_write(uint32_t t, uint32_t s, int32_t note, uint32_t m)   /* the keyboard: a note (m: 1 accent, 2 slide) */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    sk_keep_hand(t);
    lk_in();
    p->n[t][s] = (uint8_t)(sk_nclamp(note) | (m == 2u ? SK_SLD : 0u));
    p->v[t][s] = (uint8_t)(SK_ON | (m == 1u ? SK_VACC : SK_VDEF));
    lk_out();
    sk_hear(t, sk_nclamp(note), m == 1u ? SK_VACC : SK_VDEF);
}
static void sk_rest(uint32_t t, uint32_t s)
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    sk_keep_hand(t);
    p->v[t][s] = SK_VDEF;
}

/* ------------------------------------------------------ the 303's line --- */
static int32_t sk_root(const sk_pat_t *p) { return p->root <= 4u ? 60 + p->root : 48 + p->root % 12u; }   /* F1 .. E2; A: A1 */
static int32_t sk_tone(const sk_pat_t *p)            /* a note of the scale, leaning as acid lines do: the root most, then the
                                                      * fifth, the third and the seventh; an octave now and then */
{
    static const uint8_t W[12] = {60, 4, 8, 15, 12, 10, 6, 20, 8, 8, 15, 8};
    uint32_t m = SCALE_MASK[p->scale < NSCALE ? p->scale : 0u], i, sum = 0, r, o = sk_rnd(100);
    int32_t d, n;
    for (i = 0; i < 12u; i++)
        sum += (m >> i) & 1u ? W[i] : 0u;
    r = sk_rnd(sum);
    for (i = 0; i < 11u; i++) {
        uint32_t w = (m >> i) & 1u ? W[i] : 0u;
        if (r < w)
            break;
        r -= w;
    }
    d = (int32_t)i;
    n = sk_root(p) + d + (d == 0 ? (o < 25u ? 12 : 0) : d <= 4 ? (o < 15u ? 12 : 0) : d >= 7 && o < 20u ? -12 : 0);
    while (n > 96)
        n -= 12;
    while (n < 48)
        n += 12;
    return n;
}
static void sk_new_303(uint32_t t)                   /* step 1 the root; then 3 in 4 a note, 24 % accents, 20 % slides */
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t s, L = sk_len(p, t);
    for (s = 0; s < L; s++) {
        int on = !s || sk_rnd(100) < 75u;
        uint32_t acc = on && sk_rnd(100) < 24u, sld = on && sk_rnd(100) < 20u;
        sk_bn[s] = (uint8_t)((uint32_t)(s ? sk_tone(p) : sk_root(p)) | (sld ? SK_SLD : 0u));
        sk_bv[s] = (uint8_t)((on ? SK_ON : 0u) | (acc ? SK_VACC : SK_VDEF));
    }
}
static uint32_t sk_vary_303(uint32_t t)              /* 3 steps in 10, each in one way; how many */
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t s, L = sk_len(p, t), c = 0;
    for (s = 0; s < L; s++) {
        uint32_t v = sk_bv[s], w, k;
        if (sk_rnd(100) >= 30u)
            continue;
        c++;
        w = sk_rnd(100);
        if (!(v & SK_ON) || w < 50u || (w >= 90u && !s)) {   /* another note (a rest: one there); step 1 never goes */
            int32_t o = sk_bn[s] & 0x7F, q = o;
            for (k = 0; k < 16u && q == o; k++)
                q = sk_tone(p);
            sk_bn[s] = (uint8_t)((sk_bn[s] & SK_SLD) | (uint32_t)q);
            if (!(v & SK_ON))
                sk_bv[s] = SK_ON | SK_VDEF, sk_bn[s] &= 0x7Fu;
        } else if (w < 70u) {
            sk_bn[s] ^= SK_SLD;
        } else if (w < 90u) {
            sk_bv[s] = (uint8_t)(SK_ON | (sk_isacc(v) ? SK_VDEF : SK_VACC));
        } else {
            sk_bv[s] = SK_VDEF;
            sk_bn[s] &= 0x7Fu;
        }
    }
    return c;
}

/* ------------------------------------------------------- the rhythms --- */
/* each step of a bar: the chance of a hit in %, by what the track is for; two or three ways each */
typedef struct { uint8_t p[16]; } sk_rt_t;
static const sk_rt_t SK_RT_KICK[3] = {
    {{100, 0, 3, 8, 100, 0, 3, 8, 100, 0, 3, 8, 100, 0, 10, 15}},       /* four on the floor */
    {{100, 3, 20, 35, 5, 3, 30, 25, 60, 3, 55, 15, 5, 15, 25, 15}},     /* broken */
    {{100, 0, 5, 45, 3, 0, 60, 10, 35, 0, 50, 10, 15, 5, 20, 10}}};     /* electro */
static const sk_rt_t SK_RT_SNARE[2] = {
    {{0, 2, 3, 4, 100, 2, 3, 12, 2, 8, 3, 5, 100, 3, 10, 18}},
    {{0, 2, 3, 15, 100, 2, 5, 25, 3, 20, 3, 8, 90, 3, 25, 20}}};
static const sk_rt_t SK_RT_OPEN[2] = {
    {{0, 0, 100, 0, 0, 0, 100, 0, 0, 0, 100, 0, 0, 0, 100, 3}},
    {{0, 3, 60, 5, 0, 3, 45, 10, 0, 3, 60, 5, 0, 3, 80, 12}}};
static const sk_rt_t SK_RT_HAT[3] = {
    {{95, 90, 95, 90, 95, 90, 95, 90, 95, 90, 95, 90, 95, 90, 95, 90}},
    {{95, 12, 95, 15, 95, 12, 95, 20, 95, 12, 95, 15, 95, 12, 95, 30}},
    {{90, 35, 50, 70, 90, 25, 70, 40, 90, 35, 50, 70, 90, 25, 60, 50}}};
static const sk_rt_t SK_RT_CYM[1] = {{{60, 1, 2, 2, 3, 1, 8, 2, 12, 1, 3, 2, 3, 1, 10, 3}}};
static const sk_rt_t SK_RT_PERC[2] = {
    {{6, 18, 14, 35, 6, 18, 35, 14, 6, 30, 14, 35, 6, 18, 30, 22}},
    {{10, 8, 30, 8, 5, 40, 10, 25, 10, 8, 40, 10, 5, 25, 12, 35}}};
static void sk_new_lxr(uint32_t t)
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t sl = sk_slot(t), L = sk_len(p, t), s, any = 0, nr, first = 0;
    const sk_rt_t *r;
    if (t == 0u)
        r = SK_RT_KICK, nr = 3;
    else if (sl == 3u)
        r = SK_RT_SNARE, nr = 2;
    else if (sl == 5u && sk_trk_open[t])
        r = SK_RT_OPEN, nr = 2, first = 2;
    else if (sl == 5u)
        r = SK_RT_HAT, nr = 3;
    else if (sl == 4u)
        r = SK_RT_CYM, nr = 1;
    else
        r = SK_RT_PERC, nr = 2, first = 3;
    r += sk_rnd(nr);
    for (s = 0; s < L; s++) {
        uint32_t c = r->p[s & 15u], on = sk_rnd(100) < c, vel;
        vel = c >= 60u ? 96u + sk_rnd(28) : 40u + sk_rnd(50);   /* (an unlikely hit is a soft one) */
        if (sl == 5u && !sk_trk_open[t] && (s & 1u))
            vel = 45u + sk_rnd(40);                  /* (the hats' off 16ths lighter) */
        sk_bv[s] = (uint8_t)((on ? SK_ON : 0u) | vel);
        any |= on;
    }
    if (!any)
        sk_bv[first < L ? first : 0u] = SK_ON | SK_VDEF;
}
static uint32_t sk_vary_lxr(uint32_t t)              /* about 1 step in 8: a hit gone or come, or its velocity; one at least */
{
    uint32_t s, L = sk_len(&sk_pat[sk_shown()], t), c = 0, sure = sk_rnd(L);
    for (s = 0; s < L; s++) {
        if (s != sure && sk_rnd(100) >= 10u)
            continue;
        c++;
        if ((sk_bv[s] & SK_ON) && (t == 0u ? !(s & 3u) : 0))   /* (the kick's quarters stay) */
            sk_bv[s] = (uint8_t)(SK_ON | (80u + sk_rnd(48)));
        else if (sk_bv[s] & SK_ON)
            sk_bv[s] = (uint8_t)(sk_rnd(2) ? SK_ON | (40u + sk_rnd(88)) : (uint32_t)(sk_bv[s] & SK_VEL));
        else
            sk_bv[s] = (uint8_t)(SK_ON | (40u + sk_rnd(60)));
    }
    return c;
}

/* ------------------------------------------------------------ tools --- */
enum { TL_NEW, TL_UNDO, TL_VARY, TL_ROTL, TL_ROTR, TL_CLEAR };
static void sk_tool(uint32_t t, uint32_t k)
{
    static const char *const M[6] = {"NEW", "", "VARIED", "ROTATED <", "ROTATED >", "CLEARED"};
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t L = sk_len(p, t), s, v, n;
    if (k == TL_UNDO) {
        sk_undo(t);
        return;
    }
    if (k > TL_CLEAR)
        return;
    sk_keep(t);
    sk_grab(t);
    switch (k) {
    case TL_NEW:
        if (sk_a3(t))
            sk_new_303(t);
        else
            sk_new_lxr(t);
        break;
    case TL_VARY:
        if (!(sk_a3(t) ? sk_vary_303(t) : sk_vary_lxr(t))) {
            sk_un_drop(sk_unn - 1u);
            ui_message("THE SAME, AGAIN");
            return;
        }
        break;
    case TL_ROTL:
        v = sk_bv[0], n = sk_bn[0];
        for (s = 0; s + 1u < L; s++)
            sk_bv[s] = sk_bv[s + 1u], sk_bn[s] = sk_bn[s + 1u];
        sk_bv[L - 1u] = (uint8_t)v, sk_bn[L - 1u] = (uint8_t)n;
        break;
    case TL_ROTR:
        v = sk_bv[L - 1u], n = sk_bn[L - 1u];
        for (s = L - 1u; s; s--)
            sk_bv[s] = sk_bv[s - 1u], sk_bn[s] = sk_bn[s - 1u];
        sk_bv[0] = (uint8_t)v, sk_bn[0] = (uint8_t)n;
        break;
    default:
        for (s = 0; s < SK_NSTEP; s++)
            sk_bv[s] = s < L || s < 16u ? SK_VDEF : 0u, sk_bn[s] &= 0x7Fu;
        break;
    }
    sk_put(t);
    ui_message(M[k]);
}
static void sk_copy(uint32_t from, uint32_t to)      /* a track's steps and length onto another */
{
    sk_pat_t *p = &sk_pat[sk_shown()];
    if (from == to)
        return;
    sk_keep(to);
    sk_grab(from);
    sk_put(to);
    p->len[to] = p->len[from];
}
