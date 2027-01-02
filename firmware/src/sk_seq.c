/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the sequencer. Eight tracks of up to 64 steps, sixteen patterns, the tempo or a MIDI clock, swing, PUMP.
 * Everything that plays runs in the audio interrupt (sk_seq_block, a block of 64 samples at a time); the main loop edits
 * the patterns and asks (sk_play, sk_stop, sk_pat_go, sk_hear).
 * 96 ticks a quarter, 24 a step, as Elixir's; a 303 step's rule is FMOnAcid's (acid303: a3_step_hit).
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#define SK_NPAT 16u
#define SK_NSTEP 64u
#define SK_ON 0x80u                                  /* v: the step is on; its velocity below */
#define SK_VEL 0x7Fu
#define SK_ACCV 112u                                 /* (on a 303: an accent from here up) */
#define SK_SLD 0x80u                                 /* n: a slide into the next step; its note below */
#define SK_VDEF 100u                                 /* a step's velocity as new; an accented one's */
#define SK_VACC 127u
#define SK_NOTE 60u                                  /* an LXR track's note (the sound's own pitch) */
#define SK_NDEF 57u                                  /* a 303 step's as new: A1, the root of the scale as new */
typedef struct {
    uint8_t v[NTRACK][SK_NSTEP], n[NTRACK][SK_NSTEP];
    uint8_t len[NTRACK], root, scale, rsv[2];
} sk_pat_t;
_Static_assert(sizeof(sk_pat_t) == 1036u, "SkiZzo: a pattern's bytes (the projects hold them)");
static sk_pat_t sk_pat[SK_NPAT] POOL;
#define SK_BPM_EXT 29u                               /* the tempo knob's first stop: MIDI clock */
#define SK_BPM_MAX 300u
/* the project's settings */
static struct {
    uint16_t bpm;                                    /* 30 .. 300; SK_BPM_EXT: a MIDI clock's */
    uint8_t swing;                                   /* 50 .. 80 %: where the off step falls in its pair */
    uint8_t pump, comp, mvol;                        /* PUMP, the one-knob compressor, the volume, 0 .. 127 */
    uint8_t mute;                                    /* bit t: the track is muted */
    uint8_t pat;                                     /* the pattern open when it was saved */
} sg;
static volatile uint8_t out_vol = 127;               /* (engine.c's name for it) */
static uint32_t seq_bpm_x10;                         /* (voices.c) */
static struct {
    volatile uint8_t running;
    volatile uint8_t pat, next;                      /* the pattern playing; the one to come, 255 none */
    uint8_t pos[NTRACK];                             /* each track's next step */
    volatile uint8_t play[NTRACK];                   /* .. the one that plays, 255 none */
    uint8_t tk, odd;                                 /* the tick in the pair of steps, 0 .. 47; its off step given */
    uint8_t tie;                                     /* bit t: a 303 note held into the next step */
    uint8_t glen[NTRACK];                            /* ticks left of a 303's gate */
    uint16_t gstep;                                  /* steps since the pattern began */
    uint32_t tick_q16, acc_q16;
    uint8_t ext, clk, run_out;                       /* following a MIDI clock; ticks to the next one sent */
    uint32_t owed, c_n, c_sum, c_gap, ext_x10;       /* the clock in: ticks owed, clocks and samples counted */
    uint8_t mkey[NTRACK];                            /* a MIDI note held on the track, 0 none */
    uint16_t hear_left[NTRACK];                      /* blocks left of a 303 note heard while stopped */
    int32_t pump_env;
    uint32_t pump_seen;
    uint8_t pump_up;
} sk;
static uint8_t sk_vis;                               /* the pattern the panel shows and edits: the one that plays, taken
                                                      * once a pass of the panel (sk_ui.c), so an edit never straddles two */
static uint32_t sk_shown(void) { return sk_vis; }
static volatile uint8_t sk_tempo_new;                /* the tempo knob moved */

/* the audio interrupt held around a change the sequencer must not see half done (no nesting needed: kept safe anyway) */
#ifndef LK_IRQ_OFF
#define LK_IRQ_OFF() fm1_irq_off()
#define LK_IRQ_ON() fm1_irq_on()
#endif
static uint32_t lk_cs;
static void lk_in(void)
{
    if (!lk_cs++)
        LK_IRQ_OFF();
}
static void lk_out(void)
{
    if (!--lk_cs)
        LK_IRQ_ON();
}

static uint32_t sk_len(const sk_pat_t *p, uint32_t t) { return p->len[t] >= 1u && p->len[t] <= SK_NSTEP ? p->len[t] : 16u; }
static uint32_t sk_plen(const sk_pat_t *p)           /* the longest track's */
{
    uint32_t t, m = 1;
    for (t = 0; t < NTRACK; t++)
        if (sk_len(p, t) > m)
            m = sk_len(p, t);
    return m;
}
static uint32_t sk_a3(uint32_t t) { return t < NTRACK && A3_ON(sk_trk_v[t]); }   /* the track is a 303 */
static uint32_t sk_shuffle(void)                     /* the off step's delay, ticks (80 %: 14, before the gate's end) */
{
    return sg.swing > 50u ? (uint32_t)(sg.swing - 50u) * 48u / 100u : 0u;
}

/* ------------------------------------------------------------- tempo --- */
static void seq_tempo_changed(void)                  /* (sound.c names it; the audio interrupt's) */
{
    uint32_t x10 = sk.ext ? (sk.ext_x10 ? sk.ext_x10 : 1200u) : (uint32_t)sg.bpm * 10u;
    x10 = x10 < 200u ? 200u : x10 > 4000u ? 4000u : x10;
    sk.tick_q16 = (uint32_t)(((uint64_t)FS * 600u << 16) / (x10 * 96u));
    rum_tempo = x10 * 24u / 10u;
    if (seq_bpm_x10 != x10) {
        seq_bpm_x10 = x10;
        fx_tempo(x10);
        lfo_recalc_sync();
    }
}

/* ------------------------------------------------------------- steps --- */
static void sk_gate(uint32_t t, uint32_t ticks) { sk.glen[t] = (uint8_t)ticks; }
static void sk_step_303(uint32_t t, uint32_t v, uint32_t n, int on)
{
    uint32_t b = 1u << t, vi = sk_trk_v[t], held = sk.tie & b;
    if (!on) {
        if (held) {                                  /* held into a step that is silent: it ends 14 ticks in */
            sk.tie &= (uint8_t)~b;
            sk_gate(t, 14);
        }
        return;
    }
    if (held) {
        voice_legato(t, n & 0x7Fu);
    } else {
        a3_accent[vi] = (v & SK_VEL) >= SK_ACCV;
        a3_owned[vi] = 1;
        voice_trigger(t, SK_VDEF, n & 0x7Fu);
    }
    if (n & SK_SLD) {
        sk.tie |= (uint8_t)b;
        sk_gate(t, 0);                               /* (open until the next step says) */
    } else {
        sk.tie &= (uint8_t)~b;
        sk_gate(t, 14);
    }
}
static void sk_pat_start(uint32_t p)
{
    uint32_t t;
    sk.pat = (uint8_t)p;
    sk.next = 255;
    sk.gstep = 0;
    for (t = 0; t < NTRACK; t++)
        sk.pos[t] = 0;
}
#ifndef SK_TAP
#define SK_TAP(t, s, v, n) ((void)0)                 /* (the host tests: a hit as it is played) */
#endif
static void sk_step(void) __attribute__((noinline));   /* (RAMHOT, a section of its own each: the FM-1 runs them from RAM) */
static RAMHOT void sk_step(void)
{
    const sk_pat_t *p = &sk_pat[sk.pat];
    uint32_t t;
    if (sk.gstep >= sk_plen(p)) {
        sk.gstep = 0;
        if (sk.next < SK_NPAT) {
            sk_pat_start(sk.next);
            p = &sk_pat[sk.pat];
        }
    }
    for (t = 0; t < NTRACK; t++) {
        uint32_t L = sk_len(p, t), s = sk.pos[t] < L ? sk.pos[t] : 0u, v = p->v[t][s];
        int on = (v & SK_ON) && !((sg.mute >> t) & 1u);
        sk.play[t] = (uint8_t)s;
        sk.pos[t] = (uint8_t)(s + 1u < L ? s + 1u : 0u);
        if (sk_a3(t)) {
            sk_step_303(t, v, p->n[t][s], on);
        } else if (on) {
            voice_trigger(t, v & SK_VEL ? v & SK_VEL : 1u, SK_NOTE);
        }
        if (on)
            SK_TAP(t, s, v, p->n[t][s]);
    }
    sk.gstep++;
}
static void midi_rt(uint32_t st);
static void sk_tick(void) __attribute__((noinline));
static RAMHOT void sk_tick(void)
{
    uint32_t t;
    for (t = 0; t < NTRACK; t++)
        if (sk.glen[t] && !--sk.glen[t])
            voice_hold(t, 0);
    if (!sk.ext) {
        if (!sk.clk)
            midi_rt(0xF8u);
        sk.clk = (uint8_t)((sk.clk + 1u) & 3u);
    }
    if (sk.tk >= 24u && !sk.odd && sk.next < SK_NPAT && sk.gstep >= sk_plen(&sk_pat[sk.pat])) {
        sk.tk -= 24u;                                /* (another pattern starts here, after an odd number of steps: its
                                                      * first step is on the beat, the swing counted from it) */
        sk_step();
    } else if (sk.tk == 0u) {
        sk.odd = 0;
        sk_step();
    } else if (!sk.odd && sk.tk >= 24u + sk_shuffle()) {   /* (>=: the swing turned down between: late, never lost) */
        sk.odd = 1;
        sk_step();
    }
    sk.tk = (uint8_t)(sk.tk < 47u ? sk.tk + 1u : 0u);
}

/* --------------------------------------------------------- transport --- */
static void sk_start_isr(void)                       /* (the audio interrupt, or with it held) */
{
    uint32_t t;
    if (sk.next < SK_NPAT)
        sk.pat = sk.next;
    sk_pat_start(sk.pat);
    for (t = 0; t < NTRACK; t++) {
        voice_hold(t, 0);                            /* (a note still held, from a start before or heard while stopped) */
        sk.play[t] = 255;
        sk.glen[t] = 0;
        sk.hear_left[t] = 0;
        sk.mkey[t] = 0;
    }
    sk.tk = sk.odd = sk.tie = sk.clk = 0;
    sk.owed = 0;
    sk.acc_q16 = sk.tick_q16;                        /* (the first tick at once) */
    sk.running = 1;
    if (!sk.ext)
        midi_rt(0xFAu);
}
static void sk_stop_isr(void)
{
    uint32_t t;
    if (sk.running && !sk.ext)
        midi_rt(0xFCu);
    sk.running = 0;
    for (t = 0; t < NTRACK; t++) {
        voice_hold(t, 0);
        sk.glen[t] = 0;
        sk.play[t] = 255;
        sk.mkey[t] = 0;
        sk.hear_left[t] = 0;
    }
    sk.tie = 0;
    sk_pat_start(sk.next < SK_NPAT ? sk.next : sk.pat);
}
static void sk_play(void) { lk_in(); sk_start_isr(); lk_out(); }
static void sk_stop(void) { lk_in(); sk_stop_isr(); lk_out(); }
static void sk_pat_go(uint32_t p)                    /* pattern p: now, or when the playing one comes round */
{
    if (p >= SK_NPAT)
        return;
    lk_in();
    if (!sk.running) {
        sk_pat_start(p);
        sk_vis = (uint8_t)p;
    } else
        sk.next = (uint8_t)(p == sk.pat ? 255u : p);
    lk_out();
}

/* track t heard once, from the main loop (while stopped): t | note << 8 | velocity << 16 */
#define SK_HQ 16u
static uint32_t sk_hq[SK_HQ];
static volatile uint32_t sk_hw, sk_hr;
static void sk_hear(uint32_t t, uint32_t note, uint32_t vel)
{
    if (sk.running || sk_hw - sk_hr >= SK_HQ)
        return;
    sk_hq[sk_hw % SK_HQ] = t | (note & 127u) << 8 | (vel & 127u) << 16;
    RING_PUBLISH();
    sk_hw++;
}
static void sk_hear_block(void)
{
    uint32_t t;
    while (sk_hr != sk_hw) {
        uint32_t q, vel;
        RING_PUBLISH();
        q = sk_hq[sk_hr % SK_HQ];
        sk_hr++;
        t = q & 255u;
        vel = q >> 16;
        if (t >= NTRACK || sk.running)
            continue;
        if (sk_a3(t)) {
            a3_accent[sk_trk_v[t]] = vel >= SK_ACCV;
            a3_owned[sk_trk_v[t]] = 1;
            sk.hear_left[t] = (uint16_t)((sk.tick_q16 >> 16) * 14u / BLOCK + 1u);
        }
        voice_trigger(t, vel ? vel : 1u, q >> 8 & 127u);
    }
    for (t = 0; t < NTRACK; t++)
        if (sk.hear_left[t] && !--sk.hear_left[t])
            voice_hold(t, 0);
}

/* -------------------------------------------------------- MIDI clock --- */
static void sk_clock_in(void)                        /* F8: four ticks; the tempo from a quarter's worth of them */
{
    if (!sk.ext)
        return;
    if (sk.c_gap && sk.c_gap < FS / 2u) {
        sk.c_sum += sk.c_gap;
        if (++sk.c_n == (sk.ext_x10 ? 24u : 6u)) {
            sk.ext_x10 = (uint32_t)(((uint64_t)FS * 600u * sk.c_n / 24u + sk.c_sum / 2u) / sk.c_sum);
            sk.c_n = sk.c_sum = 0;
            seq_tempo_changed();
        }
    } else {
        sk.c_n = sk.c_sum = 0;
    }
    sk.c_gap = 0;
    if (!sk.running)
        return;
    while (sk.owed) {                                /* (the last clock's, if this one came early) */
        sk.owed--;
        sk_tick();
    }
    sk.owed = 4;
    sk.acc_q16 = sk.tick_q16;
}

/* ------------------------------------------------- the block (ISR) --- */
static void sk_pump_block(void)                      /* T1's hit: everything else down in two blocks, back over an 8th */
{
    pump_g0 = pump_g1;
    if (!sg.pump) {
        sk.pump_env = 0;
        sk.pump_up = 0;
        sk.pump_seen = trig_count[0];
        pump_g1 = pump_g1 + 2048 < 32768 ? pump_g1 + 2048 : 32768;
        return;
    }
    if (trig_count[0] != sk.pump_seen) {
        sk.pump_seen = trig_count[0];
        sk.pump_up = 1;
    }
    if (sk.pump_up) {
        sk.pump_env += 16384;
        if (sk.pump_env >= 32767) {
            sk.pump_env = 32767;
            sk.pump_up = 0;
        }
    } else {
        sk.pump_env -= (int32_t)(32767u * BLOCK / (48u * (sk.tick_q16 >> 16) + 1u)) + 1;
        if (sk.pump_env < 0)
            sk.pump_env = 0;
    }
    pump_g1 = 32768 - ((sk.pump_env * sk.pump_env) >> 15) * (int32_t)sg.pump / 127;
}
static void sk_seq_block(void) __attribute__((noinline));
static RAMHOT void sk_seq_block(void)
{
    uint32_t ext = sg.bpm <= SK_BPM_EXT;
    if (ext != sk.ext) {                             /* (the tempo knob to or from MIDI) */
        if (sk.running)
            sk_stop_isr();
        sk.ext = (uint8_t)ext;
        sk.ext_x10 = sk.c_n = sk.c_sum = 0;
        sk_tempo_new = 1;
    }
    if (sk_tempo_new) {
        sk_tempo_new = 0;
        seq_tempo_changed();
    }
    if (sk.c_gap < 0x100000u)
        sk.c_gap += BLOCK;
    sk_hear_block();
    if (!sk.running)
        return;
    if (sk.ext) {
        while (sk.owed && sk.acc_q16 >= sk.tick_q16) {
            sk.acc_q16 -= sk.tick_q16;
            sk.owed--;
            sk_tick();
        }
        if (sk.owed)
            sk.acc_q16 += BLOCK << 16;
        if (sk.c_gap >= FS) {                        /* (the clock gone for a second: no note waits for it) */
            uint32_t t;
            for (t = 0; t < NTRACK; t++)
                if (((sk.tie >> t) & 1u) || sk.glen[t]) {
                    voice_hold(t, 0);
                    sk.glen[t] = 0;
                }
            sk.tie = 0;
        }
        return;
    }
    while (sk.acc_q16 >= sk.tick_q16) {
        sk.acc_q16 -= sk.tick_q16;
        sk_tick();
    }
    sk.acc_q16 += BLOCK << 16;
}
static void sk_pats_init(void)
{
    uint32_t p, t, s;
    for (p = 0; p < SK_NPAT; p++) {
        for (t = 0; t < NTRACK; t++) {
            for (s = 0; s < SK_NSTEP; s++) {
                sk_pat[p].v[t][s] = s < 16u ? SK_VDEF : 0u;   /* (0: never written, sk_len_set) */
                sk_pat[p].n[t][s] = SK_NDEF;
            }
            sk_pat[p].len[t] = 16;
        }
        sk_pat[p].root = 9;                          /* A minor */
        sk_pat[p].scale = 2;
        sk_pat[p].rsv[0] = sk_pat[p].rsv[1] = 0;
    }
}
