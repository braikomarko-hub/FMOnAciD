/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: a TB-303 voice, the OCTA303 vFable kernel (model v7) as a streaming voice.
 *
 * The same arithmetic as the model's o3k.c core() with its integer control step (o3int.h), every dEVILish feature
 * neutral (OVDR 25, FM 0, TRCK 0, VDEC 64, ADEC 50, SATK 0, SWP ACID, SPD NORM, MUFF off, +D off, CUTX, ENVX off).
 * The model renders a whole take from event lists; this one keeps its state and renders any number of samples at a
 * time.  tests/acid303_test.c renders the same events through both: the samples must be equal, every one.
 *
 * Per sample: integers only, fmul = (a * b) >> 31 (a 64-bit product).  Control step: every A3_CTL (16) samples, one
 * 32-bit divide.  Events (a note, a slide, the gate's end, a knob) act at the next control step, as in the model.
 * Q formats: octaves Q24; envelopes, coefficients, accent voltages Q31; feedback Q24; VCA gain Q28; semitones Q24.
 * Output: the model's y (1.0 = 2^20; the BA662 ceiling is the last stage here).
 *
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#ifndef ACID303_C
#define ACID303_C
#include <stdint.h>
#include "acid303_tab.h"

#define A3_CTL 16
#define A3_ONE 0x7FFFFFFF
#define A3_NG 513
#define A3_CTN 77
enum { A3_CUT, A3_RES, A3_ENV, A3_DEC, A3_ACCV, A3_SLID, A3_NK };   /* the live knobs, raw 0..127 */
enum { A3P_NOTE = 1, A3P_SLIDE = 2, A3P_CLOSE = 4 };

typedef struct {
    /* the control step's state (o3int.h IS) */
    int32_t meg, megt, vc, amp, e1, e2, pst, ptgt;
    int32_t A, wrs, a_meg;
    uint32_t inc0, inc, phase;
    /* the per-sample state */
    int32_t s1, s2, s3, s4, lp, lp2;
    int32_t G1, G2, G3, G4, Gv, kq, Dq, gain, dgain;
    int32_t glvl;
    uint8_t on, wave, cnt, gclosed, gcnt, pend, virgin;
    uint8_t k[A3_NK];
    /* the events waiting for the control step */
    int32_t p_pitch, p_slide;
    uint8_t p_acc, p_on, p_wave;
} a3_t;

static inline int32_t a3_fmul(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * (int64_t)b) >> 31); }
static inline int32_t a3_shl(int32_t a, int n) { return (int32_t)((uint32_t)a << n); }
static inline int32_t a3_lerp(const int32_t *t, int32_t i, int32_t fr31)
{
    return t[i] + a3_fmul(t[i + 1] - t[i], fr31);
}
/* 2^x for x Q24 octaves: m Q30 in [1, 2) and the integer part */
static inline int32_t a3_exp2(int32_t x, int32_t *ip)
{
    int32_t f = x & 0xFFFFFF;
    *ip = x >> 24;
    return a3_lerp(O3T_EXP2, f >> 17, (f & 0x1FFFF) << 14);
}
/* the oscillator's increment at pitch np (Q24 semitones from the base note) */
static inline uint32_t a3_inc(const a3_t *s, int32_t np)
{
    int32_t ip, m = a3_exp2(a3_fmul(np, 178956971), &ip);   /* st / 12 */
    uint64_t v = ((uint64_t)s->inc0 * (uint32_t)m) >> 30;
    return (uint32_t)(ip >= 0 ? v << ip : v >> -ip);
}
/* polyBLEP residual for a step of height 2A at a fractional position: A (1 - t)^2, t Q15 */
static inline int32_t a3_blep(int32_t A, uint32_t num, uint32_t inc)
{
    uint32_t d = inc >> 15, t;
    int32_t u, u2;
    if (!d)
        d = 1;
    t = num / d;
    if (t > 32767)
        t = 32767;
    u = 32767 - (int32_t)t;
    u2 = (u * u) >> 15;
    return (int32_t)(((int64_t)A * u2) >> 15);
}

/* a fresh voice: silent, the gate open, the oscillator free-running from the model's start phase (0.25).
 * inc0: the base note's increment, floor(f0 / 44100 * 2^32); the notes are semitones from it */
static void a3_reset(a3_t *s, uint32_t inc0)
{
    uint32_t i;
    uint8_t *b = (uint8_t *)s;
    for (i = 0; i < sizeof *s; i++)
        b[i] = 0;
    s->megt = s->e1 = s->e2 = A3_ONE;
    s->inc0 = s->inc = inc0;
    s->phase = 0x40000000u;
    s->glvl = 32767;
    s->k[A3_CUT] = s->k[A3_RES] = s->k[A3_ENV] = s->k[A3_DEC] = s->k[A3_ACCV] = 64;
    s->virgin = 1;                                    /* (no note yet: a3_render gives silence and runs nothing, so
                                                       * the first note finds the model's start state) */
}
/* a note (the 303's START): pitch in Q24 semitones from the base note, the ACCENT knob's value 0..127 and whether
 * this note is accented, the wave (bit 0: square; bit 2: WAVE R).  It restarts the envelopes and reopens the gate;
 * the filter, the VCA's level and the oscillator's phase carry on. */
static void a3_note(a3_t *s, int32_t pitch, uint32_t acc, uint32_t on, uint32_t wave)
{
    s->p_pitch = pitch;
    s->p_acc = (uint8_t)acc;
    s->p_on = (uint8_t)(on != 0u);
    s->p_wave = (uint8_t)wave;
    s->pend = (uint8_t)((s->pend | A3P_NOTE) & ~A3P_CLOSE);   /* (a slide waiting stays: it acts after the note, as
                                                      * in the model) */
}
/* a slide: the pitch glides to the target (Q24 semitones from the base note); nothing restarts */
static void a3_slide(a3_t *s, int32_t pitch)
{
    s->p_slide = pitch;
    s->pend |= A3P_SLIDE;
}
/* the gate's end: 8 ms at full level, then 8 ms down to nothing (the 303's, Whittle p. 6) */
static void a3_gate_off(a3_t *s) { s->pend |= A3P_CLOSE; }
static void a3_knob(a3_t *s, uint32_t which, uint32_t raw) { s->k[which] = (uint8_t)(raw > 127u ? 127u : raw); }

/* the control step: the events, then the model's is_step() with the dEVILish knobs neutral */
static void a3_ctl(a3_t *s)
{
    uint32_t res = s->k[A3_RES];
    int32_t mv, E, c1, c2, VW0, b, Veq, b2, alpha, VW, evv, saccv, oct, xo, fr, octd, kcd, gam, kh, D, r, e, accv, at, g;
    int32_t G[4];
    int on, ii, j, sh;
    uint32_t q;
    if (s->pend & A3P_NOTE) {                         /* is_note(), megt e1 e2 restart, the pitch set to the note's */
        s->on = s->p_on;
        s->wave = s->p_wave;
        s->A = (int32_t)s->p_acc * 16909320;         /* acc / 127, Q31 */
        s->wrs = a3_shl(a3_fmul(s->A, A3_ONE - s->A), 2);   /* 4 a (1 - a): the pot's source resistance */
        s->a_meg = s->on ? O3T_AMEGA[50] : 0;        /* an accented note's decay (ADEC 50); else DEC, live, below */
        s->megt = s->e1 = s->e2 = A3_ONE;
        s->pst = s->ptgt = s->p_pitch;
        s->inc = a3_inc(s, s->pst);
    }
    if (s->pend & A3P_SLIDE)
        s->ptgt = s->p_slide;
    if (s->pend & A3P_CLOSE) {                        /* (a note after the gate's end has cleared it: a3_note) */
        if (!s->gclosed) {
            s->gclosed = 1;
            s->gcnt = 0;
        }
    } else if (s->pend & A3P_NOTE) {
        s->gclosed = 0;
        s->glvl = 32767;
    }
    s->pend = 0;
    if (s->gclosed) {                                 /* 22 steps full, 22 steps linear to 0 */
        if (s->gcnt < 44)
            s->gcnt++;
        s->glvl = s->gcnt <= 22 ? 32767 : (s->gcnt >= 44 ? 0 : (int32_t)((32767 * (44 - s->gcnt)) / 22));
    }
    s->Gv = (int32_t)O3T_GV[res] << 9;
    /* slide: one pole in Q24 semitones; the increment only when the pitch moved */
    if (s->pst != s->ptgt) {
        int32_t np = s->pst + a3_fmul(s->ptgt - s->pst, O3T_ASL[s->k[A3_SLID]]);
        if (np != s->pst) {
            s->pst = np;
            s->inc = a3_inc(s, np);
        }
    }
    /* MEG */
    s->meg = s->meg + a3_fmul(s->megt - s->meg, O3S_AATT);
    s->megt = a3_fmul(s->megt, s->on ? s->a_meg : O3T_AMEG[s->k[A3_DEC]]);
    mv = s->meg < s->megt ? s->meg : s->megt;
    /* the accent network (C13, D24, R46, the RES pot's second section, R72) */
    E = s->on ? a3_fmul(s->A, mv) - O3S_VDF : (int32_t)0x80000000;
    c1 = O3T_C1B[res] + a3_fmul(s->wrs, a3_shl(O3T_C1S[res], 16));
    c2 = O3T_C2B[res] + a3_fmul(s->wrs, a3_shl(O3T_C2S[res], 16));
    VW0 = a3_fmul(c1, E) + a3_fmul(c2, s->vc);
    on = E > VW0;
    if (on) {
        int32_t cV = O3T_CVB[res] + a3_fmul(s->wrs, a3_shl(O3T_CVS[res], 16));
        b = O3T_BONB[res] + a3_fmul(s->wrs, a3_shl(O3T_BONS[res], 16));
        Veq = a3_fmul(cV, E);
    } else {
        b = O3T_BOFF[res];
        Veq = 0;
    }
    b2 = a3_fmul(b, b);
    alpha = b - (b2 >> 1) + a3_fmul(b2, a3_fmul(b, 357913941));
    s->vc = s->vc + a3_fmul(Veq - s->vc, alpha);
    VW = on ? a3_fmul(c1, E) + a3_fmul(c2, s->vc) : a3_fmul(O3T_C3[res], s->vc);
    evv = s->on ? a3_fmul(s->A, mv) - O3S_VDV : 0;
    saccv = evv > 0 ? evv : 0;
    /* the cutoff, Q24 octaves */
    oct = O3T_CUT[s->k[A3_CUT]];
    oct = oct + (O3T_ENVB[s->k[A3_ENV]] + O3T_RESC[res]);
    oct = oct + a3_fmul(O3T_ENVD[s->k[A3_ENV]], mv);
    oct = oct + a3_fmul(O3S_ACCF, VW);
    if (s->wave & 4)
        oct = oct + O3S_RCONST;
    /* the compensation table: 1/8 octave from 4.0 */
    xo = oct - (4 << 24);
    if (xo < 0) {
        ii = 0;
        fr = 0;
    } else {
        ii = xo >> 21;
        fr = (xo & 0x1FFFFF) << 10;
        if (ii >= A3_CTN - 1) {
            ii = A3_CTN - 2;
            fr = 2145336164;                          /* 0.999 */
        }
    }
    octd = a3_lerp(O3T_OCTD, ii, fr);
    kcd = a3_lerp(O3T_KCD, ii, fr);
    /* the four poles: G_j = g(octd + log2(pi / FS) + log2 r_j) */
    gam = A3_ONE;
    {
        static const int32_t LR[4] = {O3S_LR0, O3S_LR1, O3S_LR2, O3S_LR3};
        for (j = 0; j < 4; j++) {
            int32_t u = (octd + LR[j]) - O3S_U0;
            int gi = u >> 19;
            int32_t gf = (u & 0x7FFFF) << 12;
            if (gi < 0) {
                gi = 0;
                gf = 0;
            }
            if (gi > A3_NG - 2) {
                gi = A3_NG - 2;
                gf = A3_ONE;
            }
            G[j] = a3_lerp(O3T_G, gi, gf);
            gam = a3_fmul(gam, G[j]);
        }
    }
    s->G1 = G[0];
    s->G2 = G[1];
    s->G3 = G[2];
    s->G4 = G[3];
    /* feedback: kh = K(res) kcd, Q24, capped at 120 */
    kh = a3_shl(a3_fmul(O3T_K[res], kcd), 1);
    if (kh > 120 << 24)
        kh = 120 << 24;
    s->kq = kh;
    /* Dq = 1 / (1 + kh gam): one divide (normalised to 16 bits) and one Newton step */
    D = (1 << 24) + a3_fmul(kh, gam);                 /* Q24, in [1, 121] */
    sh = 31 - __builtin_clz((uint32_t)D) - 15;
    q = 0xFFFFFFFFu / (uint32_t)(D >> sh);
    r = (int32_t)(q << (23 - sh));
    e = (1 << 24) - a3_fmul(D, r);
    r = r + a3_shl(a3_fmul(r, e), 7);
    s->Dq = r > 2147483626 ? 2147483626 : r;
    /* the VCA: the attack, the volume decay, the accent, the gate */
    s->amp = s->amp + a3_fmul(A3_ONE - s->amp, O3T_AVA[0]);
    s->e1 = a3_fmul(s->e1, O3T_AV[64]);
    s->e2 = a3_fmul(s->e2, O3S_AV2);
    {
        int32_t vfl = O3S_VFLOOR;
        int32_t vdec = vfl + (a3_fmul((A3_ONE - vfl) - O3S_VW, s->e1) + a3_fmul(O3S_VW, s->e2));
        accv = O3S_ACCV;
        if (s->k[A3_ACCV] != 64)
            accv = (int32_t)(((int64_t)accv * s->k[A3_ACCV]) >> 6);
        at = (1 << 27) + a3_fmul(accv, saccv);
        g = a3_fmul(a3_fmul(O3S_G0, a3_fmul(s->amp, vdec)), at);
    }
    if (s->glvl != 32767)
        g = a3_fmul(g, s->glvl * 65538);
    if (g > 134049955)
        g = 134049955;
    if (g < 0)
        g = 0;
    s->dgain = (a3_shl(g, 4) - s->gain) / A3_CTL;
}

/* n samples of the voice: the model's y (before the shell's output stage) */
static void a3_render(a3_t *s, int32_t *out, uint32_t n)
{
    const int32_t A = 1 << 20;
    uint32_t i;
    if (s->virgin) {
        if (!(s->pend & A3P_NOTE)) {
            s->pend = 0;                              /* (a slide or a gate's end before any note: nothing) */
            for (i = 0; i < n; i++)
                out[i] = 0;
            return;
        }
        s->virgin = 0;
    }
    for (i = 0; i < n; i++) {
        uint32_t ph0, phase, inc;
        int32_t saw, x, z, u, y1, y2, y3, y4, lo, hp1, lo2, v, y;
        if (!s->cnt)
            a3_ctl(s);
        s->cnt = (uint8_t)((s->cnt + 1u) & (A3_CTL - 1u));
        /* the oscillator */
        inc = s->inc;
        ph0 = s->phase;
        phase = s->phase = ph0 + inc;
        saw = ((int32_t)(phase ^ 0x80000000u)) >> 11;
        if (phase < ph0)
            saw += a3_blep(A, phase, inc);
        else if ((uint32_t)(phase + inc) < phase)
            saw -= a3_blep(A, (uint32_t)(0u - phase), inc);
        if (!(s->wave & 1)) {
            x = saw;
        } else {
            int32_t sq = (phase < A3_DUTYU) ? A : -A;
            uint32_t pd;
            if (phase < ph0)
                sq -= a3_blep(A, phase, inc);
            else if ((uint32_t)(phase + inc) < phase)
                sq += a3_blep(A, (uint32_t)(0u - phase), inc);
            pd = phase - A3_DUTYU;
            if (pd < inc)
                sq += a3_blep(A, pd, inc);
            else if ((uint32_t)(0u - pd) <= inc)
                sq -= a3_blep(A, (uint32_t)(0u - pd), inc);
            x = a3_fmul(sq, A3_SQLEV) + a3_fmul(saw, A3_LEAK);
        }
        /* the filter: four one-poles (TPT), the linear loop solved with no delay */
        z = s->s1 - a3_fmul(s->s1, s->G1);
        z = s->s2 + a3_fmul(z - s->s2, s->G2);
        z = s->s3 + a3_fmul(z - s->s3, s->G3);
        z = s->s4 + a3_fmul(z - s->s4, s->G4);
        u = a3_fmul(x - a3_shl(a3_fmul(z - s->lp, s->kq), 7), s->Dq);
        y1 = s->s1 + a3_fmul(u - s->s1, s->G1);
        s->s1 = 2 * y1 - s->s1;
        y2 = s->s2 + a3_fmul(y1 - s->s2, s->G2);
        s->s2 = 2 * y2 - s->s2;
        y3 = s->s3 + a3_fmul(y2 - s->s3, s->G3);
        s->s3 = 2 * y3 - s->s3;
        y4 = s->s4 + a3_fmul(y3 - s->s4, s->G4);
        s->s4 = 2 * y4 - s->s4;
        lo = s->lp + a3_fmul(y4 - s->lp, A3_GH);
        s->lp = 2 * lo - s->lp;
        hp1 = y4 - lo;
        lo2 = s->lp2 + a3_fmul(hp1 - s->lp2, s->Gv);
        s->lp2 = 2 * lo2 - s->lp2;
        v = hp1 - lo2;
        /* the VCA */
        s->gain += s->dgain;
        y = a3_shl(a3_fmul(v, s->gain), 3);
        /* the BA662 ceiling: a table, step 2^14 */
        {
            const int32_t *T = y < 0 ? A3_KNEG : A3_KPOS;
            uint32_t a = (uint32_t)(y < 0 ? -y : y);
            uint32_t ix = a >> 14, f = a & 16383;
            int32_t rr;
            if (ix >= A3_KN - 1)
                rr = T[A3_KN - 1];
            else
                rr = T[ix] + (int32_t)(((int64_t)(T[ix + 1] - T[ix]) * f) >> 14);
            y = y < 0 ? -rr : rr;
        }
        out[i] = y;
    }
}
#endif
