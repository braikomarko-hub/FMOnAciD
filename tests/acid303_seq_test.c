/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: a 303 line played by Elixir's own sequencer (Drum 2 a 303), with the voice's events and
 * samples tapped (A3_TAP), for the comparison with the OCTA303 vFable model (tools/fmonacid/check_acid303.py seq).
 * Code written by Claude (Anthropic) for Marko Brajkovic.
 *
 * acid303_seq_test <events.txt> <y.raw> [mix.wav]
 *   events.txt: "<position> <event> a b c d", position = the voice's samples rendered before the event (events act
 *   at the control step there); events: 0 note (pitch Q24, acc, on, wave), 1 slide (pitch Q24), 2 off, 3 knob
 *   (which, raw)
 *   y.raw: the voice's int32 samples (a3_render's, before anything of Elixir's)
 *   mix.wav: the stereo mix, 16 bit */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define FMONACID 1
#define A3_TAP 1
#include "engine_host.h"

static FILE *ev_f, *y_f;
static uint32_t y_n;
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    if (vi == 1u)
        fprintf(ev_f, "%u %u %d %u %u %u\n", y_n, ev, a, b, c, d);
}
static void a3_tap_y(uint32_t vi, const int32_t *y)
{
    if (vi == 1u) {
        fwrite(y, 4, BLOCK, y_f);
        y_n += BLOCK;
    }
}
#define T 1u                                         /* Drum 2 */
static void step(uint32_t s, int note, uint32_t flags)
{
    main_set(&pat[0], T, s, 1);
    pat[0].step[T][s].note = (uint8_t)note;
    pat[0].lhi[T][s] = (uint8_t)((pat[0].lhi[T][s] & 0xCCu) | flags);
}
#define A A3L_ACC
#define S A3L_SLD

int main(int argc, char **argv)
{
    static int16_t mix[44100 * 2 * 12];
    int32_t blk[BLOCK * 2];
    uint32_t n = 0, i, k;
    if (argc < 3 || !(ev_f = fopen(argv[1], "w")) || !(y_f = fopen(argv[2], "wb")))
        return 2;
    engine_init();
    master_q12 = 4096;
    a3_machine(T, 1);                                /* the 303 */
    {
        static const uint8_t K[6] = {60, 100, 90, 40, 110, 0};   /* CUT RES ENV DEC ACC, WAVE: saw */
        memcpy(a3_kn[T], K, 6);
    }
    pat[0].len[T] = 32;
    step(0, 60, 0);          step(1, 60, A);          step(2, 72, S);          step(3, 63, S);
    step(4, 67, 0);          /* 5 off */              step(6, 60, A | S);      step(7, 60, 0);
    step(8, 58, S);          step(9, 58, S);          step(10, 58, S);    step(11, 65, 0);
    step(12, 60, S);         /* 13 off: 12's note ends by itself */
    step(14, 62, S);         step(15, 64, 0);         /* 15 never plays (chance 0): 14's note ends by itself */
    pat[0].step[T][15].prob = (uint8_t)(pat[0].step[T][15].prob & ~PROB_MASK);
    step(16, 60, A);         step(17, 72, S);         step(18, 72, 0);         /* 19 off */
    step(20, 60, 0);
    step(21, 48, A | S);     step(22, 60, A);         step(23, 55, 0);
    step(24, 60, 0);         /* 25 off */             step(26, 67, S);         step(27, 67, S);
    step(28, 70, 0);         step(29, 60, A | S);     step(30, 60, 0);         step(31, 60, 0);
    (void)lk_put(&pat[0], T, 4, A3_LK + A3K_CUT, 110);   /* (a step's locks of the 303's own knobs; 6 has none: back) */
    (void)lk_put(&pat[0], T, 4, A3_LK + A3K_WAVE, 1);
    (void)lk_put(&pat[0], T, 14, A3_LK + A3K_DEC, 120);
    for (k = 0; k < 16; k += 4)                      /* a kick under it, for the mix */
        main_set(&pat[0], 0, k, 1);
    pat_backup = pat[0];
    seq_start(1);
    while (n + BLOCK <= 44100u * 12u) {
        if (n == 64u * 3000u)                        /* a knob turned while it plays */
            a3_kn[T][A3K_CUT] = 95;
        if (n == 64u * 4300u)
            a3_kn[T][A3K_RES] = 127;
        if (n == 64u * 2000u) {                      /* dEVILish switched on while it plays, as its pages do it */
            static const uint8_t D[12] = {70, 0, 40, 64, 20, 50, 30, 1, 1, 1, 0, 1};
            memcpy(&a3_kn[T][A3K_DV], D, 12);
            a3_kn[T][A3K_DVON] = 1;
        }
        if (n == 64u * 3600u) {
            a3_kn[T][A3K_DV + 1] = 50;               /* FM */
            a3_kn[T][A3K_DV + 8] = 2;                /* SPD SLOW */
        }
        if (n == 64u * 4800u)
            a3_kn[T][A3K_DVON] = 0;                  /* .. and off again */
        if (n == 64u * 5600u)                        /* two loops and a bit, then STOP: what sounds lets go */
            seq_stop_now();
        engine_block(blk);
        for (i = 0; i < BLOCK * 2u; i++)
            mix[2u * n + i] = (int16_t)sat16(blk[i]);
        n += BLOCK;
    }
    fclose(ev_f);
    fclose(y_f);
    if (argc > 3) {
        FILE *f = fopen(argv[3], "wb");
        uint32_t bytes = n * 4u, v;
        uint16_t h;
        fwrite("RIFF", 1, 4, f); v = 36u + bytes; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
        v = 16; fwrite(&v, 4, 1, f); h = 1; fwrite(&h, 2, 1, f); h = 2; fwrite(&h, 2, 1, f);
        v = 44100; fwrite(&v, 4, 1, f); v = 44100u * 4u; fwrite(&v, 4, 1, f); h = 4; fwrite(&h, 2, 1, f);
        h = 16; fwrite(&h, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f); fwrite(mix, 4, n, f);
        fclose(f);
    }
    printf("acid303_seq_test: %u voice samples\n", y_n);
    return 0;
}
