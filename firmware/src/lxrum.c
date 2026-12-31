/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: LX_RACK's rumble (the DR model of Marko Brajkovic's LXRACK 26 for the Octatrack), copied as it is from
 * modules/lxr/lxrum.c; only this header was added.  firmware/src/rumble.c wraps it for the FM-1; tests/rumble_test.c
 * checks this copy against the original, sample for sample.
 * Idea: MaMarko (Marko Brajkovic).  Code written by Claude (Anthropic). */
/* DR: the kit's own kick, and a rumble made of it. Our own engine (MaMarko's idea; written for LX_RACK).
 *
 * The ColdFire hears the track's real sound a few frames late (the per-track read-back, after FX2). From a START the
 * rumble is mute for 80 ms: what is heard then is the kick alone, and it is captured at fs / 4. The captured kick plays
 * again on the 16ths up to the next hit (STYL), its strongest partials ring, a small room holds it, a low pass closes it.
 * Four low-rate samples a frame become sixteen on the way to the DSP, which adds them AFTER the kick's own volume (rec[1]
 * bit 15). All integers, no library calls.
 *
 * LXRACK 13: the frame of a START is the heaviest of the whole machine and the unit misses it with a rumble on top (a frame
 * of garbage on MAIN at every kick), so the rumble does next to nothing there. The old tail fades from its last value; while
 * it is mute nothing is synthesized (the room is aged in place instead); and in the frame of the voice's own control step
 * (sub 0, also a START's) only four samples leave a short queue the other three frames fill (6, 6, 4).
 * WASH and SWEL, closed at 140-240 Hz, run at fs / 8: every second sample of the queue is drawn between its neighbours. */
typedef signed short s16;
#include "lxrum.h"
#define B_OFF 95
#ifdef DBGB
static s32 dbgb;
#endif
#define CAPN 880                                             /* 80 ms at 11,025 Hz */
#define LAT 12                                               /* low-rate samples before the kick is in the read-back */
#define MUTE (CAPN + LAT)
#define FDN 512
enum { ROLL, LIMP, TRIP, REV, FAST, OFFB, WASH, SUB, SWEL };
enum { K_RUMB, K_LEN, K_SPCE, K_PTCH, K_TONE, K_RING, K_DUCK, K_STYL };
struct ply { u32 pos, inc; s32 len, gain; u16 on, rev; };     /* a repeat of the captured kick: pos Q12 */
struct res { s32 f, lp, bp; };
struct rum {
    u32 magic, age, ncap, crc, alive;
    s32 h[3], prev, lo1, lo2, elo, tl, tb, hp, k0, env;
    s32 z1[NBIN], z2[NBIN];
    struct ply p[2];
    struct res r[3];
    s32 bright;                                              /* 0..256 */
    s32 l8[8], t3, t4;                                       /* the room's dampers, the wash's two more poles */
    u32 ph, step;                                            /* SUB: the sine, the kick's own note (lxctl.c) */
    u32 ev, flip, auto_, sa, sa0;                            /* sa: the age of the next sample made; sa0: of the first */
    u32 on, gz, mid, lsn, fade, w, agl, agi, big, clean;     /* on: synthesis runs; gz: chunk * 3 + bins heard; w: the room's pen */
    s32 hold, sl, gt, last[3], agf,                                   /* the closing's value and slope, Q8; the gate */
        nq, e[NBIN], q[12];
    /* the recipe, made anew every fourth frame */
    s32 dry, tone, wet, room, rg, g8, len, open, sq, nr, S, sty, up;
    u32 inc;
    s16 cap[CAPN], e8[8][FDN];                               /* the grooves' four lines are the first four, 512 long */
};
static const u16 R_E[8] = {139, 167, 199, 233, 271, 311, 349, 397};   /* 25..72 ms at fs / 8 */
static const s16 SINQ[65] = {0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756, 5139, 5520, 5897, 6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384};
static s32 r_sin(u32 p)                                      /* 2^32 a turn -> Q14 */
{
    u32 i = p >> 24 & 63, f = p >> 16 & 255;
    s32 a = SINQ[i], b = SINQ[i + 1];
    if (p >> 30 & 1)
        a = SINQ[64 - i], b = SINQ[63 - i];
    a += ((b - a) * (s32)f) >> 8;
    return p >> 31 ? -a : a;
}
static const u16 R_D[4] = {327, 409, 453, 481};              /* 29.7 37.1 41.1 43.7 ms */
/* the grooves: when (twelfths of a 16th), gain Q8, backwards */
struct ev { u8 at, gain, rev; };
static const struct ev GROOVE[9][6] = {
    {{12, 205, 0}, {24, 255, 0}, {36, 230, 0}},                                              /* ROLL */
    {{12, 255, 0}, {30, 230, 0}, {39, 154, 0}},                                              /* LIMP */
    {{16, 255, 0}, {32, 230, 0}},                                                            /* TRIP */
    {{12, 154, 1}, {24, 255, 1}, {36, 230, 0}},                                              /* REV  */
    {{12, 230, 0}, {18, 154, 0}, {24, 255, 0}, {30, 154, 0}, {36, 230, 0}, {42, 180, 0}},   /* FAST */
    {{24, 255, 0}, {36, 128, 1}},                                                            /* OFFB */
    {{1, 255, 0}},                                                                           /* WASH: once, into the room */
    {{47, 0, 0}},                                                                            /* SUB: no repeat, a sine at the kick's own low note */
    {{1, 255, 0}, {33, 255, 1}},                                                              /* SWEL: grows to the next beat, the kick backwards at its end */
};
static u32 r_p2(s32 q)                                       /* 2^(q / 48) Q12 */
{
    s32 o = 0;
    while (q < 0)
        q += 48, o--;
    while (q >= 48)
        q -= 48, o++;
    return o < 0 ? (u32)R_P2[q] >> -o : (u32)R_P2[q] << o;
}
static u32 r_sqrt(u32 x)
{
    u32 r = 0, b = 1u << 30;
    while (b) {
        if (x >= r + b)
            x -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
        b >>= 2;
    }
    return r;
}
static s32 r_log(u32 x)                                      /* 16 log2 x */
{
    s32 e = 0;
    if (!x)
        return 0;
    while (x >= 32)
        x >>= 1, e += 16;
    while (x < 16)
        x <<= 1, e -= 16;
    return e + (s32)x - 16 + 64;
}
/* the .bss block (not zeroed at boot) zeroed 256 words a frame from boot, so the first START does not do all 2,640 of
 * them in the machine's heaviest frame (LXRACK 25) */
static u32 rum_zpos[4] __attribute__((section(".data"))) = {0, 0, 0, 0};
static void rum_prezero(struct rum *r, u32 t)
{
    u32 i, n, *w = (u32 *)r;
    if (r->magic == 0x52554d32)
        return;
    i = rum_zpos[t & 3];
    n = i + 256 < sizeof *r / 4 ? i + 256 : sizeof *r / 4;
    for (; i < n; i++)
        w[i] = 0;
    rum_zpos[t & 3] = n;
    if (n == sizeof *r / 4)
        r->magic = 0x52554d32;
}
static void rum_start(struct rum *r, u32 seed)
{
    u32 i;
    if (r->magic != 0x52554d32) {                            /* .bss: not zeroed at boot (a START before rum_prezero ends) */
        for (i = 0; i < sizeof *r / 4; i++)
            ((u32 *)r)[i] = 0;
        r->magic = 0x52554d32;
    }
    r->age = r->ncap = r->ev = 0;
    r->p[0].on = r->p[1].on = 0;
    r->alive = 1;
    r->auto_ = seed;
    r->on = r->gz = r->lsn = 0;
    r->nq = 0;
    r->hold = r->prev * 256;                                       /* what sounds now closes in 4 ms */
    r->fade = 192;
    r->agl = r->agi = 0;
}
/* the capture is whole: what is this kick? Three frames of six bins, then the verdict */
static void rum_bins(struct rum *r, u32 from)
{
    u32 i;
    for (i = from; i < from + 6; i++) {
        s32 a = r->z1[i] >> 3, c = r->z2[i] >> 3, q;         /* |X|^2 = (a - c)^2 + (2 - 2 cos w) a c */
        q = (a - c) * (a - c) + ((a * (s32)R_GZ[i]) >> (i < 9 ? 16 : 12)) * c;
        r->e[i] = q > 0 ? r_sqrt((u32)q) : 0;                /* the partial's size (x CAPN / 2 / 1024) */
        r->mid += ((u32)r->e[i] >> 2) * ((u32)r->e[i] >> 2);
    }
}
static void rum_listen(struct rum *r, const u8 *k)
{
    u32 best[3] = {0, 0, 0}, mid = r->mid, i, j, m, lev;
    s32 b, st = ((s32)k[K_PTCH] - 64) * 3 >> 2;                   /* +- an octave, 48ths */
    b = r_log(mid) - r_log(r->elo);                          /* 16 a doubling of the energy */
    b = ((b + B_OFF) * 19) >> 2;                             /* -7 dB (dark) .. 8 dB (bright) -> 0..256 */
    r->bright = b < 0 ? 0 : b > 256 ? 256 : b;
    st = r_p2(st) >> 2;
    for (j = 0; j < 3; j++) {                                /* its three strongest partials, not neighbours */
        u32 at = 0;
        for (i = 0; i < NBIN; i++) {
            u32 x = ((u32)r->e[i] * R_WT[i]) >> 8;
            if (x > best[j])
                best[j] = x, at = i;
        }
        for (i = at ? at - 1 : 0; i <= at + 1 && i < NBIN; i++)
            r->e[i] = 0;
        /* f = 2 sin(pi fc / fs), Q12 */
        m = (R_BF[at] * (u32)st) >> 10;                      /* Hz Q4, moved with PTCH */
        m = (m * 9560) >> 16;                                /* 2 pi / fs x 4096 / 16 */
        r->r[j].f = m > 3600 ? 3600 : m;
    }
    lev = r_sqrt(r->elo) + (r_sqrt(mid) << 1) + 1;
    r->k0 = lev < 64 ? 64 : lev;
}
#define SAT(x, n) ((x) > (n) ? (n) : (x) < -(n) ? -(n) : (x))
/* the recipe: the kick's, moved by the knobs (64: as it is) */
static void rum_recipe(struct rum *r, const u8 *k, u32 tempo)
{
    s32 b = r->bright, sq = k[K_SPCE], wet, room, open, rg, S, sty, tq = ((s32)k[K_TONE] - 64) * 2;
    u32 tone, big;
    S = 3969000u / (tempo < 720 ? 720 : tempo);              /* a 16th, low-rate samples */
    sty = r->on ? r->sty : k[K_STYL] ? k[K_STYL] - 1 : (s32)r->auto_;    /* a new STYL waits for the next hit */
    big = sty == WASH || sty == SWEL;
    r->inc = r_p2(((s32)k[K_PTCH] - 64) * 3 >> 2);
    r->dry = k[K_TONE] > 64 ? 290 + (k[K_TONE] - 64) * 12 : 290;
    if (big) {                                               /* no repeat is heard: the room alone, long and dark */
        wet = 256;
        room = 245 + ((sq - 64) >> (sq < 64 ? 1 : 4)) + (k[K_LEN] > 64 ? (k[K_LEN] - 64) >> 5 : 0) + (sty == SWEL ? 4 : 0);
        tone = (r_p2(tq) * (u32)(330 + (230 * b >> 8))) >> 12;     /* 140 Hz and up, four poles */
    } else {
        tone = (r_p2(tq) * (u32)(640 + (1900 * b >> 8))) >> 12;    /* 190..750 Hz (two poles), Q12 */
        wet = 218 - (154 * b >> 8);                          /* .85 .. .25 */
        wet = sq < 64 ? wet * sq >> 6 : wet + ((248 - wet) * (sq - 64) >> 6);
        room = 233 - (70 * b >> 8);                          /* a pass of the room, Q8 */
        room = sq < 64 ? room - (64 - sq) : room + ((250 - room) * (sq - 64) >> 6);
        room += k[K_LEN] > 64 && room < 246 ? (246 - room) * (k[K_LEN] - 64) >> 6 : 0;
    }
    r->tone = tone > 3500 ? 3500 : tone;
    r->len = k[K_LEN] < 64 ? ((4 * S - MUTE) * (k[K_LEN] + 4) >> 6) + MUTE : 0x7fffffff;       /* where the tail closes */
    if (sty == SUB && k[K_LEN] >= 64)                        /* a sine has no end of its own: a beat and a bit, up to five */
        r->len = 4 * S + 1024 + (4 * S * (k[K_LEN] - 64) >> 4);
    open = r_p2(((s32)k[K_DUCK] - 64) * 2);                  /* how fast it comes back: 45 ms at 64 */
    rg = ((k[K_RING] > 64 ? 3 * k[K_RING] - 128 : k[K_RING]) * (128 + (b >> 1))) >> 6;                /* the ring against the dry repeats, Q8 */
    if (sty >= WASH)
        open >>= 1, rg >>= 1;
    if (big) {                                               /* one-poles at half the rate */
        r->tone = 2 * r->tone - (r->tone * r->tone >> 12);
        r->dry = 2 * r->dry - (r->dry * r->dry >> 12);
    }
    r->wet = wet, r->room = room, r->open = open, r->rg = rg, r->S = S, r->sty = sty;
    r->g8 = 181 * room >> 3;                                 /* a pass over sqrt 8, Q14: 8 full lines stay in 31 bits */
    r->nr = r->k0 >= 1024 ? (1 << 25) / r->k0 : 0;           /* one division, not one a sample */
    if (sty == SWEL)
        r->up = 4 * S > MUTE ? (1 << 30) / (4 * S - MUTE) : 1 << 30;
    r->sq = k[K_RUMB] <= 64 ? (k[K_RUMB] * k[K_RUMB] * 13) >> 3 : 6656 + (k[K_RUMB] - 64) * 160;    /* Q12: 1.6 at 64, 4.1 at the top */
}
/* mute: the room would have turned on for 80 ms. Its lines lose what those passes lose, a few words a frame */
static void rum_age(struct rum *r)
{
    u32 n = 34, big = r->big, lines = big ? 8 : 4, mask = FDN - 1;
    if (r->agl >= lines)
        return;
    do {
        u32 j = r->agl, R = big ? R_E[j] : R_D[j], i = r->agi, m;
        s16 *d = r->e8[j];
        s32 f;
        if (!i) {
            s32 t = big ? MUTE / 2 : MUTE;
            for (f = 32768; t >= (s32)R; t -= R)
                f = f * r->room >> 8;
            r->agf = r->clean ? 0 : f - ((f * (256 - r->room) >> 8) * t / (s32)R);
            if (r->clean)
                r->l8[j] = 0;
        }
        f = r->agf;
        m = R - i < n ? R - i : n;
        n -= m;
        for (r->agi = i + m; m; m--, i++) {
            u32 a = (r->w - 1 - i) & mask;
            d[a] = (d[a] * f) >> 15;
        }
        if (r->agi == R) {
            r->agi = 0;
            if (++r->agl == lines) {
                r->clean = 0;
                return;
            }
        }
    } while (n);
}
/* the bins hear a chunk of 16 captured samples: six of them a frame */
static void rum_hear(struct rum *r)
{
    u32 c = r->gz / 3, g = r->gz - 3 * c, j, i;
    const s16 *q = r->cap + 16 * c;
    if (r->ncap < 16 * c + 16)
        return;
    if (!r->gz) {
        for (i = 0; i < NBIN; i++)
            r->z1[i] = r->z2[i] = 0;
        r->elo = r->lo1 = r->lo2 = 0;
    }
    r->gz++;
    if (!g) {                                                /* what lies under 130 Hz */
        s32 a = r->lo1, b = r->lo2, e = r->elo;
        for (i = 0; i < 16; i++) {
            a += ((q[i] - a) * 290) >> 12;
            b += ((a - b) * 290) >> 12;
            e += (b >> 6) * (b >> 6);
        }
        r->lo1 = a, r->lo2 = b, r->elo = e;
    }
    for (j = 6 * g; j < 6 * g + 6; j++) {
        s32 a = r->z1[j], b = r->z2[j], f = R_GZ[j], z, sh = j < 9 ? 16 : 12;
        const s16 *p = q;
        for (i = 16; i; i--) {
            z = (*p++ >> 7) + 2 * a - ((a * f) >> sh) - b;
            b = a;
            a = z;
        }
        r->z1[j] = a, r->z2[j] = b;
    }
}
/* n (4 or 6) samples into the queue; returns the loudest before the gate */
static s32 rum_make(struct rum *r, u32 n)
{
    s32 x[6], w[6], v[8][6], *q = r->q + r->nq, pk = 0, y, a;
    const struct ev *g = GROOVE[r->sty];
    u32 i, j, sty = r->sty, big = r->big, age = r->sa;
    r->sa += n;
    r->nq += n;
    n >>= big;
    if (sty == SUB) {                                        /* a sine, bent a little by the clip below */
        u32 inc = mulq16(r->step, r->inc << 4);
        for (i = 0; i < n; i++)
            r->ph += inc, x[i] = r_sin(r->ph) * 2;
        goto shaped;
    }
    /* ---- the repeats */
    for (; r->ev < 6 && g[r->ev].at && age + 3 >= g[r->ev].at * (u32)r->S / 12; r->ev++) {
        struct ply *p = &r->p[r->flip ^= 1];
        p->inc = r->inc;
        p->len = sty == FAST && r->S < CAPN * 2 ? r->S / 2 + 32 : CAPN;
        p->len = p->len > CAPN ? CAPN : p->len;
        p->gain = g[r->ev].gain;
        p->rev = g[r->ev].rev;
        p->pos = 0;
        p->on = 1;
    }
    for (i = 0; i < n; i++)
        x[i] = 0;
    a = 0;
    for (j = 0; j < 2; j++) {
        struct ply *p = &r->p[j];
        u32 pos = p->pos, inc = p->inc << big;
        s32 len = p->len, gain = p->gain;
        if (!p->on)
            continue;
        a = 1;
        for (i = 0; i < n; i++, pos += inc) {
            s32 at = pos >> 12, m, u;
            if (at >= len - 1) {
                p->on = 0;
                break;
            }
            if (p->rev)
                u = r->cap[len - 1 - at], m = r->cap[len - 2 - at];
            else
                u = r->cap[at], m = r->cap[at + 1];
            u += ((m - u) * (s32)((pos >> 4) & 255)) >> 8;
            m = len - at;
            if (m < 64)
                u = (u * m) >> 6;
            if (at < 64)                                     /* WASH: past the last tail's 4 ms in the capture */
                u = sty >= WASH ? (u * at) >> 6 : at < 16 ? (u * at) >> 4 : u;
            x[i] += (u * gain) >> 8;
        }
        p->pos = pos;
    }
    if (a)                                                   /* every kick at one level, whatever the track's volume */
        for (i = 0; i < n; i++) {
            a = SAT(x[i], 32767);
            a = r->nr ? (a * r->nr) >> 12 : a * 8192 / r->k0;
            x[i] = SAT(a, 32767);
        }
    /* ---- the ring and the dry repeats */
    for (i = 0; i < n; i++)
        w[i] = 0;
    for (j = 0; j < 3; j++) {
        struct res *o = &r->r[j];
        s32 lp = o->lp, bp = o->bp, f = o->f, f4 = f >> 2, sh = 12;
        if (big) {
            f4 = f > 2800 ? 1400 : f >> 1;
            f = f4, sh = 10;
        }
        for (i = 0; i < n; i++) {
            s32 hi = x[i] * 4 - lp - (bp >> 2) + (bp >> 4);
            bp += (SAT(hi, 500000) * f) >> sh;
            lp += (bp * f4) >> 10;
            bp = SAT(bp, 400000);
            lp = SAT(lp, 400000);
            w[i] += bp >> 4;
        }
        o->lp = lp, o->bp = bp;
    }
    {
        s32 tb = r->tb, dry = r->dry, rg = r->rg, low;
        for (i = 0; i < n; i++) {
            tb += ((x[i] * 8 - tb) * dry) >> 12;
            low = tb >> 3;
            a = low + (low >> 3) + ((w[i] * rg) >> 8);
            x[i] = SAT(a, 32767);
        }
        r->tb = tb;
    }
    /* ---- the room: every line is longer than n, so they are read first, mixed, then written */
    if (big) {                                               /* eight lines, a Hadamard mix: denser */
        s32 g8 = r->g8, t;
        for (j = 0; j < 8; j++) {
            const s16 *d = r->e8[j];
            u32 at = r->w - R_E[j];
            for (i = 0; i < n; i++)
                v[j][i] = d[(at + i) & (FDN - 1)];
        }
#define BF(p, q) (t = p + q, q = p - q, p = t)
        for (i = 0; i < n; i++) {
            s32 z0 = v[0][i], z1 = v[1][i], z2 = v[2][i], z3 = v[3][i], z4, z5, z6, z7;
            BF(z0, z1), BF(z2, z3), BF(z0, z2), BF(z1, z3);
            v[0][i] = z0, v[1][i] = z1, v[2][i] = z2, v[3][i] = z3;
            z4 = v[4][i], z5 = v[5][i], z6 = v[6][i], z7 = v[7][i];
            BF(z4, z5), BF(z6, z7), BF(z4, z6), BF(z5, z7);
            z0 = v[0][i], v[0][i] = z0 + z4, v[4][i] = z0 - z4;
            z1 = v[1][i], v[1][i] = z1 + z5, v[5][i] = z1 - z5;
            z2 = v[2][i], v[2][i] = z2 + z6, v[6][i] = z2 - z6;
            z3 = v[3][i], v[3][i] = z3 + z7, v[7][i] = z3 - z7;
            w[i] = v[1][i];                                  /* the row + - + - + - + -: what is heard */
        }
        for (j = 0; j < 8; j++) {
            s16 *d = r->e8[j];
            s32 l = r->l8[j];
            u32 at = r->w;
            for (i = 0; i < n; i++, at++) {
                y = ((v[j][i] * g8) >> 14) + (x[i] >> 1);
                l += ((y * 4 - l) * 13) >> 4;
                y = l >> 2;
                d[at & (FDN - 1)] = SAT(y, 32767);
            }
            r->l8[j] = l;
        }
        for (i = 0; i < n; i++)
            x[i] = SAT(w[i], 60000);
    } else {                                                 /* four lines, each fed by what the four don't share */
        s32 room = r->room, wet = r->wet;
        for (j = 0; j < 4; j++) {
            const s16 *d = r->e8[j];
            u32 at = r->w - R_D[j];
            for (i = 0; i < n; i++)
                v[j][i] = d[(at + i) & (FDN - 1)];
        }
        for (i = 0; i < n; i++)
            w[i] = (v[0][i] + v[1][i] + v[2][i] + v[3][i]) >> 1;
        for (j = 0; j < 4; j++) {
            s16 *d = r->e8[j];
            s32 l = r->l8[j];
            u32 at = r->w;
            for (i = 0; i < n; i++, at++) {
                y = (((v[j][i] - w[i]) * room) >> 8) + (x[i] >> 1);
                l += ((y * 4 - l) * 9) >> 4;
                y = l >> 2;
                d[at & (FDN - 1)] = SAT(y, 32767);
            }
            r->l8[j] = l;
        }
        for (i = 0; i < n; i++) {
            a = v[0][i] - v[1][i] + v[2][i] - v[3][i];
            x[i] = (x[i] * (256 - wet) + SAT(a, 60000) * wet) >> 8;
        }
    }
    r->w += n;
shaped:
    {
        s32 tl = r->tl, hp = r->hp, env = r->env, tone = r->tone;
        for (i = 0; i < n; i++) {
            a = SAT(x[i], 49152);                            /* soft: x - x^3 / 3 at 1.5 */
            y = (a * 21845) >> 16;                           /* -16384..16384 = -1..1 */
            a = 2 * y - ((((y * y) >> 14) * y >> 14) * 21845 >> 15);   /* +- 21845 */
            tl += ((a * 8 - tl) * tone) >> 12;
            hp += ((tl - hp) * tone) >> 12;
            x[i] = hp;
        }
        r->tl = tl, r->hp = hp;
        if (big) {                                           /* two poles more: the wash stays low */
            s32 t3 = r->t3, t4 = r->t4;
            for (i = 0; i < n; i++) {
                t3 += ((x[i] - t3) * tone) >> 12;
                t4 += ((t3 - t4) * tone) >> 12;
                x[i] = t4;
            }
            r->t3 = t3, r->t4 = t4;
        }
        for (i = 0; i < n; i++) {                            /* 30 Hz: what is under it goes */
            a = x[i] >> 3;
            env += ((a * 256 - env) * (s32)(9 << big)) >> 9;
            x[i] = a - (env >> 8);
        }
        r->env = env;
    }
    /* under the kick, and back */
    for (i = 0; i < n; i++, age += 1 << big) {
        s32 t = age - r->sa0, gate;                           /* Q15: in 256 steps it was a staircase, heard at 2.7 kHz */
        t = t > 32767 ? 32767 : t;
        if (sty == SWEL) {
            gate = (t * (r->up >> 7)) >> 8;
            gate = gate > 38000 ? 0 : gate > 32768 ? 32768 : gate;
        } else {
            gate = t > 8191 ? 32768 : (t * r->open) >> 6;
            gate = gate > 32768 ? 32768 : gate;
        }
        if ((s32)age > r->len)
            gate = (s32)age - r->len > 255 ? 0 : (gate * (256 - ((s32)age - r->len))) >> 8;
        r->gt = gate = r->gt - (683 << big) > gate ? r->gt - (683 << big) : gate;    /* it never shuts in less than 4 ms */
        a = x[i];
        t = a < 0 ? -a : a;
        pk = t > pk ? t : pk;
        if (gate == 32768) {
            a >>= 1;
        } else {
            y = gate >> 1;                                   /* 3 g^2 - 2 g^3: no corner at either end */
            y = (y * y >> 14) * (49152 - 2 * y) >> 14;
            a = ((a >> 1) * y) >> 14;
        }
        a = (a * 2 * r->sq) >> 12;
        a = SAT(a, 49152) * 21845 >> 16;                     /* soft: 1 for a small one, never past full scale */
        a = 3 * a - (((a * a) >> 14) * a >> 14);
        a = SAT(a, 32767);
        if (big) {
            s32 *o = r->last;                                /* the point between, on a cubic: no image at 5 kHz */
            y = (9 * (o[1] + o[0]) - o[2] - a) >> 4;
            q[2 * i] = SAT(y, 32767);
            q[2 * i + 1] = o[0];
            o[2] = o[1], o[1] = o[0], o[0] = a;
        } else {
            q[i] = a;
        }
    }
    return pk;
}
/* one frame: in the track's read-back (16 x L, R), out 16 samples; 0: nothing more to say. sub: the voice's control step,
 * 0 in its heavy frame (and a START's) */
static u32 rum_frame(struct rum *r, const volatile s32 *rb, const u8 *k, u32 tempo, s16 *out, u32 choke, u32 sub)
{
    u32 i, j, sty;
    s32 a, d, pk;
    if (!r->alive)
        return 0;
    if (choke && r->fade == 0) {
        r->hold = r->prev * 256;
        r->fade = 192;
        r->on = 0;
        r->nq = 0;
    }
    if (r->fade) {                                           /* closing: on from the last value and slope, on a curve with no corner */
        s32 h = r->hold, sl = r->sl;
        for (i = 0; i < 16; i++) {
            s32 e = --r->fade * 85;
            h += sl;
            h = SAT(h, 32767 << 8);
            sl -= sl >> 5;
            *out++ = ((h >> 8) * ((e * e >> 14) * (49152 - 2 * e) >> 14)) >> 14;
        }
        r->hold = h, r->sl = r->fade ? sl : 0;
        r->prev = out[-1];
        if (choke && !r->fade)
            r->alive = 0;
        if (choke)
            return 1;
    } else if (!r->on) {
        for (i = 0; i < 16; i++)
            *out++ = 0;
    }
    if (r->age < 1u << 30)
        r->age += 4;
    if (!r->on) {                                            /* mute: capture, listen, age the room */
        sty = k[K_STYL] ? (u32)k[K_STYL] - 1 : r->auto_;
        i = sty == WASH || sty == SWEL;
        if (i != r->big)                                     /* the other room: nothing in the lines is this one's */
            r->big = i, r->clean = 1, r->agl = r->agi = 0;
        if (sty != SUB && r->ncap < CAPN && r->age > LAT) {
            s32 t[19];                                       /* fs / 4, a seven-tap triangle */
            t[0] = r->h[0], t[1] = r->h[1], t[2] = r->h[2];
            for (i = 0; i < 16; i++)
                t[i + 3] = (rb[2 * i] >> 17) + (rb[2 * i + 1] >> 17);
            r->h[0] = t[16], r->h[1] = t[17], r->h[2] = t[18];
            for (i = 0; i < 4; i++) {
                s32 *q = t + 4 * i;
                r->cap[r->ncap++] = (q[0] + 2 * q[1] + 3 * q[2] + 4 * q[3] + 3 * q[4] + 2 * q[5] + q[6]) >> 4;
            }
        }
        if (!sub)
            return 1;
        if (sty == SUB) {
            if (r->age < MUTE || sub != 3)
                return 1;
        } else if (r->gz < CAPN / 16 * 3) {
            rum_hear(r);
            rum_age(r);
            return 1;
        } else if (r->lsn < 3) {
            if (!r->lsn)
                r->mid = 0;
            rum_bins(r, 6 * r->lsn++);
            return 1;
        } else if (r->lsn == 3) {
            rum_listen(r, k);
            r->lsn = 4;
            return 1;
        } else if (sub != 3)
            return 1;
        rum_recipe(r, k, tempo);
        r->tl = r->hp = r->t3 = r->t4 = r->env = r->tb = 0;
        for (j = 0; j < 3; j++)
            r->r[j].lp = r->r[j].bp = 0;
        r->sa = r->sa0 = r->age;
        r->gt = r->last[0] = r->last[1] = r->last[2] = 0;
        r->on = 1;                                           /* from the next heavy frame on the queue feeds it */
        r->nq = 0;
        rum_make(r, 4);
        return 1;
    }
    pk = 32767;
    if (sub) {
        if (!r->sq && !r->prev && !r->nq)                    /* RUMB 0: nothing to make */
            r->sa += sub == 3 ? 4 : 6, r->nq = 0;
        else
            pk = rum_make(r, sub == 3 ? 4 : 6);
        if (sub == 3)
            rum_recipe(r, k, tempo);
    }
    for (i = 0; i < 4; i++) {
        a = (s32)i < r->nq ? r->q[i] : 0;
        d = a - r->prev;
        out[0] = r->prev + (d >> 2);
        out[1] = r->prev + (d >> 1);
        out[2] = r->prev + ((d * 3) >> 2);
        out[3] = a;
        out += 4;
        r->prev = a;
        r->sl = d * 64;
    }
    r->nq = r->nq > 4 ? r->nq - 4 : 0;
    for (i = 0; (s32)i < r->nq; i++)
        r->q[i] = r->q[i + 4];
    if ((s32)r->sa > r->len && (s32)r->sa - r->len > 300 && !r->prev && !r->nq)
        r->alive = 0, r->clean = 1;                          /* LEN closed it: nothing more until the next kick */
    if (r->sa > 4 * (u32)r->S + 2048 && (pk < 24 || r->sa > 1u << 17) && !r->prev)
        r->alive = 0;
    return 1;
}
