/* SkiZzo F2, PLAN.md 3: a random 303 line through SkiZzo's sequencer and (-DOLD) through FMOnAcid's: the events the 303
 * voice gets (notes, slides, gate ends, with their samples) must be the same; its own samples go to the OCTA303 model
 * (tools/fmonacid/check_acid303.py seq). t_303 <seed> <events.txt> <y.raw>. Claude (Anthropic) for Marko Brajkovic. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define A3_TAP
#ifdef OLD
#include "../engine_host.h"
#else
#include "lib.h"
#endif
static FILE *ev_f, *y_f;
static uint32_t y_n;
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d)
{ if (vi == 1u && ev_f) fprintf(ev_f, "%u %u %d %u %u %u\n", y_n, ev, a, b, c, d); }
static void a3_tap_y(uint32_t vi, const int32_t *y)
{ if (vi == 1u && y_f) { fwrite(y, 4, BLOCK, y_f); y_n += BLOCK; } }
static uint32_t r_;
static uint32_t rnd(uint32_t n) { r_ ^= r_ << 13; r_ ^= r_ >> 17; r_ ^= r_ << 5; return r_ % n; }
int main(int c, char **v)
{
    int32_t blk[BLOCK * 2];
    uint32_t n, s, L, stop, bpm, kn[6], i, mute;
    r_ = (uint32_t)atoi(v[1]) * 7919u + 1u;
    for (i = 0; i < 6; i++) kn[i] = i == 5 ? rnd(2) : rnd(128);
    L = 1 + rnd(64); bpm = 60 + rnd(180); stop = 2000 + rnd(3000); mute = 800 + rnd(1000);
#ifdef OLD
    engine_init();
    par[PAR_BPM] = (uint8_t)bpm;
    ev_f = fopen(v[2], "w"); y_f = fopen(v[3], "wb");
    a3_machine(1, 1);
#else
    web_nor_erase(); web_power_on();
    sg.bpm = (uint16_t)bpm; sk_tempo_new = 1;
    sk_machine(4, 0);
    engine_block(blk);
    ev_f = fopen(v[2], "w"); y_f = fopen(v[3], "wb");
    sk_machine(4, 1);
#endif
    for (i = 0; i < 6; i++) a3_kn[1][i] = (uint8_t)kn[i];
    for (s = 0; s < 64; s++) {
        uint32_t on = s == 0 || rnd(100) < 70, acc = rnd(100) < 30, sld = rnd(100) < 40, note = s ? 45 + rnd(30) : 60;
        if (!on) acc = sld = 0;
#ifdef OLD
        main_set(&pat[0], 1, s, (int)on); pat[0].step[1][s].note = (uint8_t)note;
        pat[0].lhi[1][s] = (uint8_t)((pat[0].lhi[1][s] & 0xCC) | (acc ? A3L_ACC : 0) | (sld ? A3L_SLD : 0));
#else
        sk_pat[0].v[4][s] = (uint8_t)((on ? 128 : 0) | (acc ? SK_VACC : SK_VDEF)); sk_pat[0].n[4][s] = (uint8_t)(note | (sld ? 128 : 0));
#endif
    }
#ifdef OLD
    pat[0].len[1] = (uint8_t)L; pat_backup = pat[0]; seq_start(1);
#else
    sk_pat[0].len[4] = (uint8_t)L; sk_play();
#endif
    for (n = 0; n < stop + 2200; n++) {                  /* (the last second silent, as the checker wants) */
        if (n == stop)
#ifdef OLD
            seq_stop_now();
#else
            sk_stop();
#endif
        engine_block(blk);
    }
    fclose(ev_f); fclose(y_f);
    printf("%u %u\n", bpm, stop);
    return 0;
}
