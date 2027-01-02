/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the TB-303 voice (acid303.c) as a machine of its own on Drum 1-3: a track is the LXR's or the 303's
 * (a3_on, chosen per track, kept by the project: project.c K303). Its twenty knobs are a block of its own (a3_kn),
 * outside the kit: a kit, a pattern's kit, morph, Control All, SPELLS and WANDER don't reach them.
 * The voice's own oscillator, filter, envelopes and VCA are the 303's: of Elixir's voice only the shape, the insert,
 * the mixer volume, pan and sends follow (sound.c A3_POST: a 303 track has its own, the LXR's wait in a3_oth).
 * Notes: a3v_trigger (voice_trigger), a3v_legato (voice_legato: a slide), a3v_off (voice_hold off: the gate's end).
 * The step's accent is said before its trigger (a3_accent); a trigger the sequencer's 303 step did not make (a key,
 * a roll, MIDI) ends by itself after A3_AUTO_OFF blocks, so no note hangs.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include "acid303.c"

#define A3_INC0 6370029u                             /* note 60 plays C2, 65.406 Hz: floor(f / 44100 * 2^32) */
#define A3_AUTO_OFF 60u                              /* blocks (87 ms) */
static a3_t a3v[A3_NV];                                 /* (plain RAM: .ram_buf is full) */
static uint8_t a3_on[A3_NV], a3_accent[A3_NV], a3_owned[A3_NV], a3_tmo[A3_NV];
#if SKIZZO
static inline uint32_t a3_any(void)
{
    return (uint32_t)(a3_on[0] | a3_on[1] | a3_on[2] | a3_on[3] | a3_on[4] | a3_on[5] | a3_on[6] | a3_on[7]);
}
#endif
/* the knobs: Cutoff Reso Env Decay Accent Wave (0 saw, 1 square) Tune (64: in tune, 10 cents a step), dEVILish's twelve
 * (A3K_DV: OVDR FM TRCK VDEC SLID ADEC SATK SWP SPD MUFF CUTX ENVX) and its switch. a3_lk: the playing step's locks
 * (255 none); a3_app: what the voice has */
enum { A3K_CUT, A3K_RES, A3K_ENV, A3K_DEC, A3K_ACC, A3K_WAVE, A3K_TUNE, A3K_DV, A3K_DVON = A3K_DV + 12, A3K_N };
static const uint8_t A3K_DEF[A3K_N] = {52, 90, 70, 50, 90, 0, 64, 25, 0, 0, 64, 0, 50, 0, 0, 1, 0, 0, 0, 0};
static const uint8_t A3K_MAX[A3K_N] = {127, 127, 127, 127, 127, 1, 127, 127, 127, 127, 127, 127, 127, 127, 2, 2, 2, 1, 1, 1};
static uint8_t a3_kn[A3_NV][A3K_N], a3_lk[A3_NV][A3K_N], a3_app[A3_NV][A3K_N];
#define A3_LK 960u                                   /* their lock codes: A3_LK + the knob (seq.c lk_*: 10 bits) */
static inline uint32_t a3_x(uint32_t vi, uint32_t i) { return a3_lk[vi][i] != 255u ? a3_lk[vi][i] : a3_kn[vi][i]; }
#ifdef A3_TAP                                        /* (tests/acid303_seq_test.c: the voice's events and samples) */
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d);
static void a3_tap_y(uint32_t vi, const int32_t *y);
#else
#define a3_tap_ev(vi, ev, a, b, c, d) ((void)0)
#define a3_tap_y(vi, y) ((void)0)
#endif

static __attribute__((noinline)) void a3v_apply(uint32_t vi)   /* the knobs that changed, to the voice */
{
    static const uint8_t K[4] = {A3_CUT, A3_RES, A3_ENV, A3_DEC};
    uint32_t i, on = a3_x(vi, A3K_DVON);
    for (i = 0; i < A3K_N; i++) {
        uint32_t k, x = a3_x(vi, i);
        if (i >= A3K_DV && i < A3K_DVON && !on)      /* (dEVILish off: the TB-303's) */
            x = A3_NEUTRAL[i - A3K_DV];
        if (a3_app[vi][i] == x)
            continue;
        a3_app[vi][i] = (uint8_t)x;
        if (i == A3K_ACC || i == A3K_WAVE)           /* (read at each START) */
            continue;
        if (i == A3K_TUNE) {                         /* (C2 from the model's C3, 130.8128 Hz: TRCK's zero point) */
            a3_tune(&a3v[vi], -16777219 + ((int32_t)x - 64) * 139810);
            continue;
        }
        k = i < 4u ? K[i] : A3_DF + i - A3K_DV;
        a3_knob(&a3v[vi], k, x);
        a3_tap_ev(vi, 3, (int32_t)k, x, 0, 0);
    }
}
static __attribute__((noinline)) void a3v_set(uint32_t vi, int on)   /* the machine picked or left (sound.c a3_machine) */
{
    if (!on)
        a3_on[vi] = 0;
    a3_reset(&a3v[vi], A3_INC0);
    memset(a3_lk[vi], 255, A3K_N);
    memset(a3_app[vi], 255, A3K_N);                  /* (the knobs again, to the fresh voice) */
    a3_tmo[vi] = a3_owned[vi] = a3_accent[vi] = 0;
    __asm__ volatile("" ::: "memory");              /* (on last: the audio interrupt finds it ready) */
    a3_on[vi] = (uint8_t)(on != 0);
}
/* a step's locks of the 303's knobs (sound.c auto_step: n of them, codes c, values v): these, no other */
static __attribute__((noinline)) void a3v_locks(uint32_t vi, uint32_t n, const uint16_t *c, const uint8_t *v)
{
    uint32_t i;
    memset(a3_lk[vi], 255, A3K_N);
    for (i = 0; i < n; i++)
        if (c[i] >= A3_LK && c[i] < A3_LK + A3K_N)
            a3_lk[vi][c[i] - A3_LK] = v[i] > A3K_MAX[c[i] - A3_LK] ? A3K_MAX[c[i] - A3_LK] : v[i];
}
static void a3v_trigger(uint32_t vi, uint32_t note)
{
    int32_t pitch = ((int32_t)note - 60) * (1 << 24);
    uint32_t acc = a3_x(vi, A3K_ACC), on = a3_accent[vi] && acc, wave = a3_x(vi, A3K_WAVE);
    a3_note(&a3v[vi], pitch, on ? acc : 0u, on, wave);
    a3_tap_ev(vi, 0, pitch, on ? acc : 0u, on, wave);
    a3_tmo[vi] = (uint8_t)(a3_owned[vi] ? 0u : A3_AUTO_OFF);
    a3_owned[vi] = a3_accent[vi] = 0;
}
static void a3v_legato(uint32_t vi, uint32_t note)
{
    int32_t pitch = ((int32_t)note - 60) * (1 << 24);
    a3_slide(&a3v[vi], pitch);
    a3_tap_ev(vi, 1, pitch, 0, 0, 0);
}
static void a3v_off(uint32_t vi)
{
    a3_gate_off(&a3v[vi]);
    a3_tap_ev(vi, 2, 0, 0, 0, 0);
    a3_tmo[vi] = 0;
}
/* a block: the model's y, then the shell's output stage (clamp at 2^24) one bit hotter than the Octatrack's DRIV 0
 * (>> 5: the BA662 ceiling lands at about -3.5 dBFS of the voice) */
static void a3v_block(uint32_t vi, int16_t *buf)
{
    int32_t y[BLOCK];
    uint32_t i;
    a3v_apply(vi);
    if (a3_tmo[vi] && !--a3_tmo[vi])
        a3v_off(vi);
    a3_render(&a3v[vi], y, BLOCK);
    a3_tap_y(vi, y);
    for (i = 0; i < BLOCK; i++) {
        int32_t v = y[i] > (1 << 24) ? (1 << 24) : y[i] < -(1 << 24) ? -(1 << 24) : y[i];
        v >>= 5;
        buf[i] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
    }
}
