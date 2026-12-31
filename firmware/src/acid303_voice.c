/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the TB-303 voice (acid303.c) as a MODEL of Drum 1-3, in ENSEMBLE's model number (MD_EN: a kit with it
 * plays ENSEMBLE on Elixir, the 303 here).  The voice's own oscillator, filter, envelopes and VCA are the 303's: of
 * Elixir's voice only the shape, the mixer volume, pan and sends follow.
 * The MODEL page's six knobs: CUT RES ENV DEC ACC WAVE (0..63 saw, 64..127 square).
 * Notes: a3v_trigger (voice_trigger), a3v_legato (voice_legato: a slide), a3v_off (voice_hold off: the gate's end).
 * The step's accent is said before its trigger (a3_accent); a trigger the sequencer's 303 step did not make (a key,
 * a roll, MIDI) ends by itself after A3_AUTO_OFF blocks, so no note hangs.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include "acid303.c"

#define A3_INC0 6370029u                             /* note 60 plays C2, 65.406 Hz: floor(f / 44100 * 2^32) */
#define A3_AUTO_OFF 60u                              /* blocks (87 ms) */
static a3_t a3v[3];                                 /* (plain RAM: .ram_buf is full) */
static uint8_t a3_on[3], a3_kraw[3][6], a3_accent[3], a3_owned[3], a3_tmo[3];
#ifdef A3_TAP                                        /* (tests/acid303_seq_test.c: the voice's events and samples) */
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d);
static void a3_tap_y(uint32_t vi, const int32_t *y);
#else
#define a3_tap_ev(vi, ev, a, b, c, d) ((void)0)
#define a3_tap_y(vi, y) ((void)0)
#endif

/* dEVILish's twelve knobs and its switch live in the track's LXR knobs that a 303 never sounds (the kit's format is
 * Elixir's): {the first voice's parameter, its step a voice}.  OVDR FM TRCK VDEC SLID ADEC / SATK SWP SPD MUFF CUTX
 * ENVX, the switch (A3_DV_ON: on; A3_DV_SET: off, the knobs set; else: never set) */
static const uint8_t A3_DVP[13][2] = {{82, 2}, {197, 1}, {209, 1}, {37, 1}, {43, 1}, {128, 1}, {49, 2},
                                      {20, 1}, {203, 1}, {191, 1}, {134, 1}, {50, 2}, {62, 1}};
#define A3_DV_PAR(i, vi) ((uint32_t)A3_DVP[i][0] + (uint32_t)A3_DVP[i][1] * (vi))
#define A3_DV_ON 101u
#define A3_DV_SET 100u
static uint8_t a3_dvc[3][13] = {{255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255},
                                {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255},
                                {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255}};
static void a3v_knobs(uint32_t vi)
{
    static const uint8_t K[4] = {A3_CUT, A3_RES, A3_ENV, A3_DEC};
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        a3_knob(&a3v[vi], K[i], a3_kraw[vi][i]);
        a3_tap_ev(vi, 3, (int32_t)K[i], a3_kraw[vi][i], 0, 0);
    }
}
static __attribute__((noinline)) void a3v_knob(uint32_t vi, uint32_t which, uint32_t v)
{
    if (vi > 2u || which > 5u)
        return;
    a3_kraw[vi][which] = (uint8_t)(v > 127u ? 127u : v);
    if (a3_on[vi] && which < 4u)
        a3v_knobs(vi);
}
static __attribute__((noinline)) void a3v_set(uint32_t vi, int on)             /* the model picked or left */
{
    if (vi > 2u || a3_on[vi] == (uint8_t)(on != 0))
        return;
    a3_on[vi] = (uint8_t)(on != 0);
    if (on) {
        a3_reset(&a3v[vi], A3_INC0);
        a3_tune(&a3v[vi], -16777219);             /* (C2 from the model's C3, 130.8128 Hz: TRCK's zero point) */
        {
            uint32_t i;
            for (i = 0; i < 13u; i++)                 /* (the knobs again, to the fresh voice) */
                a3_dvc[vi][i] = 255;
        }
        a3v_knobs(vi);
        a3_tmo[vi] = a3_owned[vi] = a3_accent[vi] = 0;
    }
}
static void a3v_trigger(uint32_t vi, uint32_t note)
{
    int32_t pitch = ((int32_t)note - 60) * (1 << 24);
    uint32_t acc = a3_kraw[vi][4], on = a3_accent[vi] && acc, wave = a3_kraw[vi][5] >= 64u;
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
static void a3v_dv(uint32_t vi);                     /* (sound.c: the edit buffer is declared there) */
static void a3v_block(uint32_t vi, int16_t *buf)
{
    int32_t y[BLOCK];
    uint32_t i;
    a3v_dv(vi);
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
