/* SkiZzo F2, PLAN.md 18: random actions on the panel, MIDI and the power, with invariants. t_fuzz <seed> <actions>.
 * Built with ASan and UBSan. Written by Claude (Anthropic) for Marko Brajkovic. */
#include "lib.h"
static uint32_t r_;
static uint32_t rnd(uint32_t n) { r_ ^= r_ << 13; r_ ^= r_ >> 17; r_ ^= r_ << 5; return r_ % n; }
static void die(const char *w, uint32_t i) { printf("FAIL: %s at action %u\n", w, i); exit(1); }
int main(int c, char **v)
{
    uint32_t i, j, n = (uint32_t)atoi(v[2]), t, b;
    r_ = (uint32_t)atoi(v[1]) * 2654435761u | 1u;
    web_nor_erase();
    if (rnd(2)) { uint32_t w = 0x4A52504Bu; memcpy(nor + 0x97000, &w, 4); }
    boot();
    for (i = 0; i < n; i++) {
        switch (rnd(24)) {
        case 0: case 1: case 2: case 3: btns ^= 1u << rnd(NB); web_buttons(btns); break;
        case 4: case 5: btns = 0; web_buttons(0); break;
        case 6: case 7: case 8: case 9: keys ^= 1u << rnd(27); web_keys(keys); break;
        case 10: keys = 0; web_keys(0); break;
        case 11: case 12: case 13: case 14: case 15: web_enc(rnd(7), (int32_t)rnd(9) - 4); break;
        case 16: web_enc(rnd(7), (int32_t)rnd(400) - 200); break;
        case 17: midi_enqueue(0xF | (uint32_t[]){0xF8, 0xF8, 0xF8, 0xFA, 0xFB, 0xFC}[rnd(6)] << 8, 1); break;
        case 18: midi_enqueue(9 | (0x80 + rnd(0x20)) << 8 | rnd(128) << 16 | rnd(128) << 24, 2); break;
        case 19: for (j = rnd(80); j--;) midi_enqueue(rnd(0x7FFFFFFF), 1); break;
        case 20: if (!rnd(40)) { nor_left = (int32_t)rnd(60); run_ms(rnd(30)); nor_left = -1; } break;
        case 21: if (!rnd(120)) { uint32_t w; boot(); memcpy(&w, nor + 0x97000, 4); } break;
        case 22: if (!rnd(60)) run_ms(11000); break;
        default: break;
        }
        run_ms(1 + rnd(rnd(4) ? 8 : 60));
        if (par != par_bk[0]) die("bank A not back", i);
        if (sk_sel >= 8 || ui.page > PG_INFO || ui.bar > 3 || ui.row >= 6 || ui.slot >= PROJ_NLOG || ui.st >= 64) die("the panel's state", i);
        if (sk.pat >= 16 || sg.bpm < 29 || sg.bpm > 300 || sg.swing < 50 || sg.swing > 80) die("the sequencer's state", i);
        if (ui.bar * 16u >= sk_len(P, sk_sel) && ui.page == PG_HOME) die("a bar past the end", i);
        if (sk_n303() > SK_303_MAX) die("too many 303s", i);
        if (lk_cs) die("the interrupt held", i);
        for (t = 0; t < 8; t++) {
            if (P->len[t] < 1 || P->len[t] > 64) die("a length", i);
            if (sk.glen[t] > 14) die("a gate", i);
        }
        for (b = 0; b < 2; b++) for (t = 1; t < NPAR; t++) if (par_bk[b][t] > sk_pmax(t)) { printf("bank %u par %u = %u > %u\n", b, t, par_bk[b][t], sk_pmax(t)); die("a parameter's range", i); }
        if (nor_bad) die("a write outside the projects' place", i);
    }
    btns = keys = 0; web_buttons(0); web_keys(0); run_ms(50);
    if (ui.dx_ask) press(B_OCTDN);
    if (sk.running) press(B_PLAY);
    while (mi_r != mi_w) run_ms(10);
    for (t = 0; t < 8; t++) { midi_enqueue(0xB | 0xFC << 8, 1); if (sk.mkey[t]) midi_enqueue(8 | (0x80 + t) << 8 | (sk.mkey[t] - 1u) << 16, 1); }
    run_ms(400);                                     /* (a note heard at 30 BPM lasts 292 ms) */
    for (t = 0; t < 8; t++) if (sk.glen[t] || sk.hear_left[t] || sk.mkey[t]) { printf("track %u glen %u hear %u key %u run %u ext %u page %u save_pend %u muted %u\n", t, sk.glen[t], sk.hear_left[t], sk.mkey[t], sk.running, sk.ext, ui.page, ui.save_pend, sg.mute); die("a note left open", n); }
    if (slowest > CLOCKS_PER_SEC) die("a pass of the main loop over a second", n);
    printf("ok: seed %s: %u actions, the longest pass %.3f s\n", v[1], n, (double)slowest / CLOCKS_PER_SEC);
    return 0;
}
