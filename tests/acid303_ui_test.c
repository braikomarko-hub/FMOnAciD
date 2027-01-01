/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: a 303 track's machine, gestures, tools and screens, driven through the panel as a user would (the browser build run
 * natively, as tests/ui_test.c): the machine picker, the line's gestures, WRITE, the tools and undo, the locks, EDIT's
 * pages, what leaves the 303 alone (kits, morph, SPELLS, WANDER, Control All, CCs), a project saved and loaded.  Writes the screens to <dir>/a3-NN-name.ppm.
 *   cc -O1 -I build/gen -I firmware/src tests/acid303_ui_test.c -o build/acid303_ui_test -lm
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../web/emu/elixir_web.c"

static const char *shots = "build/shots";
static int shot_n, fails;
static uint32_t btns, keys;
static void run_ms(uint32_t ms)
{
    uint32_t n = ms * FS / 1000u;
    while (n) {
        uint32_t k = n > 512u ? 512u : n;
        web_render(k);
        n -= k;
    }
}
static void shot(const char *name)
{
    char path[512];
    FILE *f;
    uint32_t i;
    snprintf(path, sizeof path, "%s/a3-%02d-%s.ppm", shots, shot_n++, name);
    if (!(f = fopen(path, "wb"))) {
        perror(path);
        exit(1);
    }
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t px = (uint16_t)((web_fb[i] >> 8) | (web_fb[i] << 8));
        uint8_t rgb[3] = {(uint8_t)((px >> 11) * 255 / 31), (uint8_t)(((px >> 5) & 63) * 255 / 63),
                          (uint8_t)((px & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void press(uint32_t b) { btns |= 1u << b; web_buttons(btns); run_ms(40); btns &= ~(1u << b); web_buttons(btns); run_ms(40); }
static void tap_key(uint32_t k) { keys |= 1u << k; web_keys(keys); run_ms(40); keys &= ~(1u << k); web_keys(keys); run_ms(40); }
static void white(uint32_t w) { tap_key(WHITE_KEY[w]); }
static void black(uint32_t b) { tap_key(BLACK_KEY[b]); }
static void key_hold(uint32_t w) { keys |= 1u << WHITE_KEY[w]; web_keys(keys); run_ms(30); }
static void key_up(uint32_t w) { keys &= ~(1u << WHITE_KEY[w]); web_keys(keys); run_ms(30); }
static void turn(uint32_t role, int32_t n) { int32_t i; for (i = 0; i < (n < 0 ? -n : n); i++) { web_enc(role, n < 0 ? -1 : 1); run_ms(30); } }
static void slow(uint32_t role, int32_t n) { int32_t i; run_ms(80); for (i = 0; i < (n < 0 ? -n : n); i++) { web_enc(role, n < 0 ? -1 : 1); run_ms(80); } }   /* (a detent a step: no acceleration) */
static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
#define P (&pat[sq.active])
#define D2 1u
#define D3 2u
static uint32_t fl(uint32_t t, uint32_t s) { return P->lhi[t][s] & (A3L_ACC | A3L_SLD); }
static void down(uint32_t b) { btns |= 1u << b; web_buttons(btns); run_ms(40); }
static void up(uint32_t b) { btns &= ~(1u << b); web_buttons(btns); run_ms(40); }
static void grab(uint8_t *n, uint8_t *f)             /* Drum 2's line */
{
    uint32_t i;
    for (i = 0; i < 64u; i++) {
        n[i] = P->step[D2][i].note;
        f[i] = (uint8_t)a3_flags(P, D2, i);
    }
}
static int same(const uint8_t *n, const uint8_t *f)
{
    uint8_t a[64], b[64];
    grab(a, b);
    return !memcmp(a, n, 64) && !memcmp(b, f, 64);
}
static int postsame(const uint8_t *p)
{
    uint32_t i;
    for (i = 0; i < A3_NPOST; i++)
        if (par[A3_POST[i] + D2] != p[i])
            return 0;
    return 1;
}

static const uint8_t rum_slapper[247] = {3,5,2,1,0,40,0,0,32,126,54,62,35,42,55,0,58,65,59,0,3,0,0,2,4,0,0,127,102,109,87,63,54,78,104,88,91,17,88,127,72,83,114,0,103,0,91,0,97,0,46,0,21,0,2,11,25,19,17,0,17,68,53,28,48,18,2,3,2,0,66,123,54,20,112,0,127,32,2,29,3,23,17,32,105,18,0,0,117,113,99,108,94,86,66,60,69,41,0,63,62,62,23,59,58,40,0,87,127,127,127,127,127,104,127,16,21,28,9,33,8,67,23,102,45,0,127,0,65,51,97,46,55,111,1,0,0,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,7,0,5,1,1,1,4,4,1,22,5,3,135,40,36,1,0,0,4,1,1,0,0,2,0,4,10,0,101,0,0,0,0,0,0,0,0,1,1,127,0,0,0,0,18,1,3,0,0,0,3,103,33,0,0,0,114,0,6,0,0,6,6,0,0,0,0,0,0,0,108,0,0,0,0,0,2,0,84,0,55,0,0,0,0,0,0,0,0};   /* LXRACK's Slapper (modules/lxr/tables.h) */
int main(int argc, char **argv)
{
    uint16_t pp[4];
    if (argc > 1)
        shots = argv[1];
    ux_still = 1;
    web_nor_erase();
    web_boot();
    run_ms(200);
    shot("splash");
    check(text_w(&AF_S, "FMOnAcid " FMONACID_VERSION ", on Elixir " ELIXIR_VERSION) <= 232, "the splash says FMOnAcid, and its line fits");
    run_ms(1600);                                    /* (the splash) */
    while (ui.mode != M_HOME)
        press(B_HOME);
    /* ---- the order: drums first, Drum 2 and Drum 3 last ---- */
    black(0); check(ui.track == 0u, "black key 1: D1");
    black(1); check(ui.track == 3u, "black key 2: SN");
    black(4); check(ui.track == 6u, "black key 5: OH");
    black(5); check(ui.track == D2, "black key 6: Drum 2");
    black(6); check(ui.track == D3, "black key 7: Drum 3");
    turn(EN_ALGO, -1); check(ui.track == D2, "ALGORITHM back one place: Drum 2");
    turn(EN_ALGO, -1); check(ui.track == 6u, "ALGORITHM back one more: OH");
    /* ---- the machine: OCT- held + ALGORITHM, OCT- let go ---- */
    {
        uint8_t was[NPAR];
        black(5);
        par_set(PAR_VOL1 + D2, 33); par_set(PAR_SHAPE1 + D2, 2); par_set(PAR_AMOUNT_LFO1 + D2, 77); par_set(PAR_COARSE2, 41);
        run_ms(20);
        memcpy(was, par, NPAR);
        seq_clear_track(D2, P);
        down(B_OCTDN); turn(EN_ALGO, 1);
        check(a3u.pick == 2u && !A3_ON(D2) && ui.track == D2, "OCT- held, ALGORITHM turned: the picker on 303, nothing changed yet");
        shot("machine");
        up(B_OCTDN);
        check(A3_ON(D2) && !A3_ON(D3) && !A3_ON(0) && ui.mode == M_HOME, "OCT- let go: Drum 2 is a 303, the others not");
        check(par[PAR_AMOUNT_LFO1 + D2] == 0 && par[PAR_MODEL1 + D2] == 0 && par[PAR_COARSE2] == 41u, "its own mix; the LXR's LFO off on it");
        check(par[PAR_DRIVE1 + D2] == 0, "a new 303: the shape's drive off");
        par_set(PAR_VOL1 + D2, 99);
        down(B_OCTDN); turn(EN_ALGO, -1); up(B_OCTDN); run_ms(40);
        check(!A3_ON(D2) && !memcmp(was, par, NPAR), "back to LXR: the drum's sound as it was, every value");
        down(B_OCTDN); turn(EN_ALGO, 1); up(B_OCTDN); run_ms(40);
        check(A3_ON(D2) && par[PAR_VOL1 + D2] == 99u, "the 303 again: its own volume is there");
        P->step[D2][7].volume = 100; main_set(P, D2, 7, 1); down(B_OCTDN); turn(EN_ALGO, 1); press(B_OCTUP); press(B_OCTUP);
        check(!ui.clear_open && main_on(P, D2, 7), "the picker shown, OCT+: no CLEAR under it"); up(B_OCTDN); main_set(P, D2, 7, 0);
        black(1); down(B_OCTDN); turn(EN_ALGO, 1);
        check(!a3u.pick, "the snare: no 303 there yet"); up(B_OCTDN);
        check(!A3_ON(3) && ui.track == 3u, "(nothing changed on it)");
        black(5);
    }
    /* ---- the line: taps ---- */
    page_params(pp);
    check(pp[0] == VP_A3K && pp[1] == VP_A3K + 1 && pp[2] == VP_A3K + 2 && pp[3] == VP_A3K + 3, "the line: Cutoff, Reso, Env Mod, Decay");
    white(0); check(main_on(P, D2, 0) && !fl(D2, 0) && snote(P, D2, 0) == 60u, "a tap on a rest: a note, C2");
    white(0); check(main_on(P, D2, 0) && fl(D2, 0) == A3L_SLD, "again: slide");
    white(0); check(fl(D2, 0) == A3L_ACC, "again: accent");
    white(0); check(fl(D2, 0) == (A3L_ACC | A3L_SLD), "again: accent and slide");
    white(0); check(!main_on(P, D2, 0) && !fl(D2, 0), "again: a rest");
    white(0);
    /* ---- ENV, SEL held ---- */
    down(B_ENV); check(ui.mode == M_HOME && a3u.mod == 1u, "ENV held opens no page");
    white(0); white(4); check(fl(D2, 0) == A3L_ACC && main_on(P, D2, 4) && fl(D2, 4) == A3L_ACC, "ENV + steps: accents (on a rest: a note with it)");
    white(0); check(main_on(P, D2, 0) && !fl(D2, 0), "ENV + the step again: its accent off, the note stays");
    shot("accents"); up(B_ENV); check(!a3u.mod, "ENV let go");
    down(B_SCL); white(0); white(5); check(fl(D2, 0) == A3L_SLD && fl(D2, 5) == A3L_SLD && fl(D2, 4) == A3L_ACC, "SEL + steps: slides");
    shot("slides"); up(B_SCL);
    /* ---- a step held: PRESETS, OCT-, OCT+, KNOB 1 ---- */
    key_hold(4); slow(EN_PRESET, 3);
    check(snote(P, D2, 4) == 63u && !ui.kb_open, "a step held, PRESETS: three semitones up, no kit browser");
    press(B_OCTUP); check(snote(P, D2, 4) == 75u && !ui.copy, "OCT+: an octave up");
    press(B_OCTDN); press(B_OCTDN); check(snote(P, D2, 4) == 51u && !ui.shift, "OCT- twice: two down");
    press(B_OCTDN); press(B_OCTDN); press(B_OCTDN); check(snote(P, D2, 4) == 39u, "OCT- at the bottom: no further than C0");
    press(B_OCTUP);
    {
        uint32_t c0 = a3_kn[D2][A3K_CUT];
        slow(EN_K1, 5);
        check(lk_get(P, D2, 4, A3_LK + A3K_CUT) == (int32_t)c0 + 5 && a3_kn[D2][A3K_CUT] == c0, "KNOB 1: that step's lock, the knob as it was");
        shot("held");
    }
    key_up(4); check(main_on(P, D2, 4) && fl(D2, 4) == A3L_ACC, "let go: the step as it was set, no tap");
    key_hold(9); slow(EN_PRESET, -2); key_up(9); check(main_on(P, D2, 9) && snote(P, D2, 9) == 58u, "a rest held, PRESETS: its note, on");
    /* ---- the knobs, LFO, OCT- + the knobs, no shortcuts ---- */
    {
        uint32_t c0 = a3_kn[D2][A3K_CUT], b0 = par[PAR_BPM], v0 = par[PAR_VOL1 + D2];
        slow(EN_K1, 4); check(a3_kn[D2][A3K_CUT] == c0 + 4u && a3v[D2].k[A3_CUT] == c0 + 4u, "KNOB 1: Cutoff, in the voice too");
        press(B_LFO); check(ui.mode == M_HOME && a3_kn[D2][A3K_WAVE] == 1u, "LFO: square");
        press(B_LFO); check(a3_kn[D2][A3K_WAVE] == 0u, "LFO again: saw");
        down(B_OCTDN); slow(EN_K1, 2); slow(EN_K4, 3);
        check(vp_get(PAR_BPM) == b0 + 2u && par[PAR_VOL1 + D2] == v0 + 3u && a3_kn[D2][A3K_CUT] == c0 + 4u, "OCT- held: KNOB 1 the tempo, KNOB 4 the volume");
        white(7); white(9); white(12);
        check(ui.mode == M_HOME, "OCT- + steps 8, 10, 13: no LOAD, RESET, RELOAD here");
        up(B_OCTDN); check(!main_on(P, D2, 7) && !main_on(P, D2, 12), "(and no step put)");
    }
    /* ---- the tools: SEQ held + the black keys; undo ---- */
    {
        uint8_t n0[64], f0[64], n1[64], f1[64]; uint32_t i, c;
        press(B_SEQ); check(ui.mode == M_EUCLID, "SEQ tapped: the track's pages, as it is let go");
        press(B_HOME); check(ui.mode == M_HOME, "(HOME: the line)");
        run_ms(2100);
        grab(n0, f0); a3u.rng = 12345u;
        down(B_SEQ); run_ms(60); shot("tools"); black(0);
        check(ui.mode == M_HOME && ui.track == D2, "SEQ held + black key 1: no track change"); grab(n1, f1);
        check(memcmp(f0, f1, 64) != 0 && f1[0] & 0x80, "a new line; its step 1 a note");
        for (i = 0, c = 0; i < 16u; i++) c += n1[i] < 48u || n1[i] > 96u;
        check(!c, "its notes between C1 and C5");
        black(1); up(B_SEQ); check(same(n0, f0), "black key 2: undone, every note and mark");
        check(ui.mode == M_HOME, "SEQ let go after a tool: no page");
        a3u.rng = 12345u; down(B_SEQ); black(0); up(B_SEQ); check(same(n1, f1), "the same seed: the same line");
        shot("line");
        down(B_SEQ); black(3); check(snote(P, D2, 0) == n1[1] && snote(P, D2, 15) == n1[0], "4: rotated <");
        black(4); check(same(n1, f1), "5: rotated > : back"); black(1); black(1); check(same(n1, f1), "two undos: the line before the two");
        (void)lk_put(P, D2, 3, A3_LK + A3K_RES, 9); black(3);
        check(lk_get(P, D2, 2, A3_LK + A3K_RES) == 9, "a rotation takes the locks along"); black(1);
        check(lk_get(P, D2, 3, A3_LK + A3K_RES) == 9 && lk_get(P, D2, 2, A3_LK + A3K_RES) < 0 && same(n1, f1), "its undo brings them back");
        black(5); for (i = 0, c = 0; i < 64u; i++) c += main_on(P, D2, i); check(!c && lk_get(P, D2, 3, A3_LK + A3K_RES) == 9, "6: cleared");
        black(1); check(same(n1, f1), "undone"); black(5); black(5); check(lk_get(P, D2, 3, A3_LK + A3K_RES) < 0, "6 on an empty line: its locks");
        black(1); up(B_SEQ); check(same(n1, f1), "and the line back again");
        /* the depth */
        a3u.un = 0; down(B_SEQ);
        for (i = 0; i < 20u; i++) { if (i == 4u) grab(n0, f0); black(2); }
        for (i = 0; i < 16u; i++) black(1);
        check(same(n0, f0) && !a3u.un, "20 variations, 16 undos: the line before the 5th, byte for byte");
        black(1); check(!strcmp(ui.msg, "NOTHING TO UNDO"), "one more: nothing to undo"); up(B_SEQ);
        /* hand edits merge within 2 s */
        run_ms(2100); a3u.un = 0; grab(n0, f0); white(2); white(2); white(6); check(a3u.un == 1u, "three taps in a row: one undo");
        run_ms(2100); white(8); check(a3u.un == 2u, "after 2 s: another");
        down(B_SEQ); black(1); black(1); up(B_SEQ); check(same(n0, f0), "both undone");
        /* the variation's measure: 16 notes, 1000 seeds */
        for (i = 0; i < 16u; i++) { P->step[D2][i].note = note_keep(D2, 57 + (i * 5u) % 12u); a3_put(P, D2, i, 0x80u | (i % 5u == 0u ? A3L_ACC : 0u)); }
        grab(n0, f0);
        {
            uint32_t ch = 0, rep = 0, s, sd, first = 0, old1 = 0;
            for (sd = 1; sd <= 1000u; sd++) {
                uint32_t said;
                a3u.rng = sd * 2654435761u | 1u; a3u.un = 0;
                said = a3_vary();
                for (s = 0; s < 16u; s++) { int d = P->step[D2][s].note != n0[s] || a3_flags(P, D2, s) != f0[s]; ch += (uint32_t)d; rep += (uint32_t)d; }
                rep -= said; first += !main_on(P, D2, 0);
                for (s = 0; s < 16u; s++) { P->step[D2][s].note = n0[s]; a3_put(P, D2, s, f0[s]); }
            }
            (void)old1;
            printf("     (the variation: %u.%02u %% of the steps changed, 1000 seeds)\n", ch * 100u / 16000u, ch * 10000u / 16000u % 100u);
            check(ch * 100u >= 27u * 16000u && ch * 100u <= 33u * 16000u && !rep && !first, "30 % of the steps, 3 points either way; step 1 never goes");
        }
        {                                            /* the new line's: notes, accents, slides; the root */
            uint32_t sd, s, nn = 0, na = 0, ns = 0, bad = 0;
            for (sd = 1; sd <= 1000u; sd++) {
                a3u.rng = sd * 2246822519u | 1u; a3u.un = 0;
                P->step[D2][0].note = note_keep(D2, 57); a3_put(P, D2, 0, 0x80u);
                a3_new_line();
                bad += !main_on(P, D2, 0) || snote(P, D2, 0) != 57u;
                for (s = 0; s < 16u; s++) { nn += main_on(P, D2, s); na += (fl(D2, s) & A3L_ACC) != 0; ns += (fl(D2, s) & A3L_SLD) != 0;
                    bad += !((0x5ADu >> ((snote(P, D2, s) + 120u - 57u) % 12u)) & 1u); }
            }
            printf("     (new lines: %u notes, %u accents, %u slides in 16000 steps)\n", nn, na, ns);
            check(!bad, "1000 new lines: step 1 the root, every note in its minor");
        }
        for (i = 0; i < 16u; i++) { P->step[D2][i].note = n0[i]; a3_put(P, D2, i, f0[i]); }
    }
    /* ---- WRITE ---- */
    {
        uint32_t i;
        for (i = 0; i < 16u; i++) a3_put(P, D2, i, 0);
        press(B_REC); check(a3_wr() && !sq.rec && a3u.st == 0u, "REC: WRITE, at step 1; no live recording");
        white(0); check(main_on(P, D2, 0) && snote(P, D2, 0) == 53u && a3u.st == 1u, "a white key: its note (F1) in step 1, on to 2");
        black(0); check(snote(P, D2, 1) == 53u + BLACK_KEY[0] && a3u.st == 2u, "a black key too");
        down(B_ENV); white(2); up(B_ENV); check(fl(D2, 2) == A3L_ACC, "ENV held: accented");
        down(B_SCL); white(3); up(B_SCL); check(fl(D2, 3) == A3L_SLD && a3u.st == 4u, "SEL held: a slide");
        a3_put(P, D2, 4, 0x80u); press(B_LFO); check(!main_on(P, D2, 4) && a3u.st == 5u && !a3_kn[D2][A3K_WAVE], "LFO: a rest, and on");
        press(B_OCTUP); white(0); check(snote(P, D2, 5) == 65u, "OCT+: an octave up");
        press(B_OCTDN); press(B_OCTDN); white(0); check(snote(P, D2, 6) == 41u && !ui.shift, "OCT- twice: one below");
        shot("write");
        down(B_OCTDN); white(0); up(B_OCTDN); check(a3u.oct == -1, "OCT- held over a key: no octave as well"); turn(EN_PRESET, -1);
        turn(EN_PRESET, -3); check(a3u.st == 4u && !ui.kb_open, "PRESETS: its step back");
        { uint32_t c0 = a3_kn[D2][A3K_CUT]; slow(EN_K1, 1); check(a3_kn[D2][A3K_CUT] == c0 + 1u, "KNOB 1: still Cutoff"); }
        turn(EN_ALGO, -1); check(ui.track == 6u && !a3u.wr, "ALGORITHM: another track, out of WRITE"); black(5);
        press(B_REC); turn(EN_PRESET, -1); check(a3u.st == 15u, "from step 1 back: 16"); white(1); check(a3u.st == 0u, "after 16: 1");
        down(B_SEQ); black(5); up(B_SEQ); check(!main_on(P, D2, 0) && a3_wr(), "the tools work in WRITE"); press(B_REC); check(!a3u.wr && ui.mode == M_HOME, "REC again: the line");
        white(3); check(main_on(P, D2, 3), "(the keys are steps again)");
    }
    /* ---- a line of 24 steps; a generator's track ---- */
    {
        uint8_t n0[64], f0[64]; uint32_t i, c = 0;
        P->len[D2] = 24; ui.bar = 1; run_ms(30); white(2); check(main_on(P, D2, 18), "bar 2: its steps");
        down(B_SEQ); black(0); grab(n0, f0); for (i = 24; i < 64u; i++) c += f0[i] != 0;
        check(!c && main_on(P, D2, 0), "24 steps: a new line of 24"); black(3); check(P->step[D2][23].note == n0[0], "rotated round the 24"); black(1); check(same(n0, f0), "undone"); up(B_SEQ);
        press(B_REC); check(a3u.st == 16u, "WRITE from bar 2: step 17"); turn(EN_PRESET, 7); white(0); check(a3u.st == 0u && ui.bar == 0u && snote(P, D2, 23) == 53u + 12u * (uint32_t)(a3u.oct + 2) - 24u, "after 24: 1"); press(B_REC);
        P->len[D2] = 16; ui.bar = 0;
        P->gen[D2][0] = GEN_TURING; run_ms(200);
        check(gen_live(P, D2), "(a generator on the 303)"); down(B_ENV); white(5); up(B_ENV);
        check(main_on(&gpat, D2, 5) && (gpat.lhi[D2][5] & A3L_ACC), "a mark there: in what plays too");
        P->gen[D2][0] = GEN_OFF; sq.gsync |= 2u; run_ms(50);
    }
    /* ---- EDIT's seven pages ---- */
    {
        { uint32_t w0 = a3_kn[D2][A3K_WAVE]; press(B_GLO); press(B_LFO); check(ui.mode == M_HOME && a3_kn[D2][A3K_WAVE] == w0, "LFO from another page: the line, the wave as it was"); }
        uint8_t l[NSPG][2]; uint32_t i, seen[A3K_N + 2] = {0}, bad = 0;
        press(B_EDIT); check(ui.mode == M_SOUND && sound_pages(l) == 7u && a3_page() == 0u, "EDIT: seven pages, SOUND first");
        for (i = 0; i < 7u; i++) {
            uint32_t j; page_params(pp);
            for (j = 0; j < 4u; j++) if (pp[j] >= VP_A3K && pp[j] <= VP_A3X) seen[pp[j] - VP_A3K]++;
            ui.force = 1; run_ms(80);
            shot(i == 0u ? "sound" : i < 4u ? "devilish" : i == 4u ? "shape" : i == 5u ? "insert" : "sends");
            if (i < 6u) turn(EN_SELECT, 1);
        }
        turn(EN_SELECT, 1); check(a3_page() == 6u, "SELECT past the last: there");
        for (i = A3K_ACC; i < A3K_N; i++) bad += i == A3K_DV + 10u || i == A3K_DV + 11u ? 0u : seen[i] != 1u;
        check(!bad && seen[A3K_N] == 1u, "every knob of the 303 on one page, once (CUTX and ENVX in Range X)");
        turn(EN_SELECT, -3); page_params(pp); check(pp[0] == VP_A3K + A3K_DV + 7u && pp[3] == VP_A3X, "dEVILish 3: SWP, SPD, MUFF, Range X");
        vp_set(VP_A3X, 3); check(a3_kn[D2][A3K_DV + 10] && a3_kn[D2][A3K_DV + 11] && vp_get(VP_A3X) == 3u, "Range X: BOTH");
        vp_set(VP_A3X, 0); vp_set(VP_A3K + A3K_DV, 70); run_ms(10); check(a3v[D2].k[A3_DF] == 25u, "dEVILish off: the voice has the TB-303's");
        vp_set(VP_A3K + A3K_DVON, 1); run_ms(10); check(a3v[D2].k[A3_DF] == 70u, "on: the knobs as they were set"); vp_set(VP_A3K + A3K_DVON, 0);
        turn(EN_PRESET, 1); check(!ui.sb_open, "PRESETS there: no LXR sound list");
        press(B_HOME);
    }
    /* ---- the step LOCKS page ---- */
    {
        uint32_t i; lk_clear(P, D2, 0, 64); (void)lk_put(P, D2, 3, A3_LK + A3K_ENV, 44);
        ui.step = 3; press(B_SEQ); press(B_SEQ); check(ui.mode == M_STEP, "(the step pages)");
        for (i = 0; i < 3u; i++) turn(EN_SELECT, 1);
        page_params(pp); check(pp[0] == PAR_P1_DEST, "(LOCKS)"); shot("locks");
        check(vp_get(PAR_P2_DEST) == LOCK_RUSH_IDX + 1u + A3K_ENV && vp_get(PAR_P1_VAL) == 44u, "the 303's lock in the list");
        slow(EN_K3, 2); check(lk_get(P, D2, 3, A3_LK + A3K_ENV) == 46, "its value turned");
        slow(EN_K2, 1); check(lk_get(P, D2, 3, A3_LK + A3K_DEC) == 46 && lk_get(P, D2, 3, A3_LK + A3K_ENV) < 0, "its knob turned: Decay");
        press(B_HOME); lk_clear(P, D2, 0, 64);
    }
    /* ---- what leaves the 303 alone ---- */
    {
        uint8_t kn[3][A3K_N], post[A3_NPOST], n0[64], f0[64], lx[NPAR]; uint32_t i, f, bad = 0;
        down(B_SEQ); black(0); up(B_SEQ);
        memcpy(kn, a3_kn, sizeof kn); grab(n0, f0);
        for (i = 0; i < A3_NPOST; i++) post[i] = par[A3_POST[i] + D2];
#define KEPT (A3_ON(D2) && !memcmp(kn, a3_kn, sizeof kn) && postsame(post) && same(n0, f0))
        for (f = 0; f < FACTORY_NKITS && f < 40u; f++) { kit_factory_load(f); run_ms(4); bad += !KEPT; }
        check(!bad, "40 factory kits loaded: the 303's knobs, mix and line as they were");
        for (i = 0; i < KIT_LEN; i++) lx[i] = *kpar(kit_par(i));
        kit_save_ram(5, 0);
        { uint8_t k5[KIT_LEN]; kit_get(5, k5); check(!memcmp(k5, lx, KIT_LEN) && k5[kit_idx(PAR_VOL1 + D2)] == a3_oth[D2][0], "a kit saved has the LXR's values, not the 303's"); }
        kit_load_morph(5); kit_factory_load(7); kit_set_morph(255); run_ms(60);
        check(KEPT && par_base(PAR_VOL1 + D2) == post[0] && par_base(PAR_SHAPE1 + D2) == par[PAR_SHAPE1 + D2], "morph at 100 %: not the 303");
        kit_set_morph(0); run_ms(40);
        for (i = 0; i < 4u; i++) { kit_factory_load(20 + i); kit_save_ram(10 + i, 0); pat_set_voices(&pat[i], PV_KIT, 10 + i); pat_cp(&pat[i == 0u ? 0u : i], &pat[i]); }
        for (i = 1; i < 4u; i++) { seq_set_next_pattern(i); run_ms(60); bad += !(A3_ON(D2) && !memcmp(kn, a3_kn, sizeof kn) && postsame(post)); }
        seq_set_next_pattern(0); run_ms(60); check(!bad && KEPT, "four patterns with a kit each: the machine and its sound stay");
        for (i = 0; i < 4u; i++) pat_set_voices(&pat[i], PV_FREE, 0);
        bad = 0;
        for (i = 0; i < 200u; i++) { sp.tracks = 127; sp.sel = (uint8_t)(i % NSPELL); sp_cast(i * 2654435761u + 1u); run_ms(2); bad += !KEPT; }
        check(!bad, "200 spells on every track: not the 303, sound or line");
        ui.mode = M_SOUND; ui.track = 0; ui.sect = S_SHAPE; ui.half = 0; for (i = 0; i < 4u; i++) ca_move(0, S_SHAPE, 0, i, 5); ca_move(0, S_SENDS, 0, 0, 9);
        check(KEPT && ui.ca, "Control All from Drum 1: not the 303"); control_all_undo(); check(KEPT, "its undo neither"); ui.mode = M_HOME;
        for (i = 1; i < NPAR; i++) if (par_voice(i) == D2 && !(a3_post(i) && !a3_mute(i)) && par_sound(i)) midi_param(i, 99);
        check(KEPT && a3_oth[D2][A3_NHEARD] == 99u, "CCs to Drum 2's LXR knobs: to the LXR waiting, not the 303");
        {                                            /* WANDER: out, and home again */
            uint32_t g; seq_start(1); ui.mode = M_PERF; ui.perf = 1; for (g = 0; g < 64u && !perf_wander(); g++) ui.page = (uint8_t)g;
            check(perf_wander(), "(WANDER's page)"); wd_copy_key(); run_ms(9000); check(wd.state != WS_IDLE && KEPT, "WANDER on the road: not the 303");
            wd_home_go(WF_HOME, 1); run_ms(4000); check(wd.state == WS_IDLE && KEPT, "WANDER home: the 303's mix stays");
            seq_stop_now(); ui.perf = 0; ui.mode = M_HOME;
        }
        {                                            /* the scale, the kits; another drum's LFO; morph's edits; live recording */
            uint32_t n, a = 0; uint8_t m0[KIT_LEN]; uint8_t o = P->scale;
            P->scale = SC_MINPENT; P->sfollow |= 2u;
            for (n = 48; n < 72u; n++) a = a * 31u + scale_fit(D2, n, 0);
            for (i = 0, bad = 0; i < 30u; i++) { uint32_t b = 0; kit_factory_load(i); run_ms(4); for (n = 48; n < 72u; n++) b = b * 31u + scale_fit(D2, n, 0); bad += a != b; }
            check(!bad, "a scale on: 30 kits, the 303 plays the same notes"); P->scale = o;
            kset.medit = 0; kit_set_morph(255); memcpy(m0, morph_par, KIT_LEN); ui.mode = M_HOME; ui.track = D2; press(B_EDIT); ui.sect = S_SHAPE; ui.half = 0; run_ms(20);
            n = par[PAR_DRIVE1 + D2]; slow(EN_K2, 3); check(par[PAR_DRIVE1 + D2] == n + 3u && !memcmp(m0, morph_par, KIT_LEN), "morph at 100 %: the 303's Overdrive turns, not the morph kit's");
            kset.medit = 2; slow(EN_K2, -3); check(par[PAR_DRIVE1 + D2] == n && !memcmp(m0, morph_par, KIT_LEN), "BOTH KITS: the same"); kset.medit = 0; kit_set_morph(0);
            sound_init(D2, 1); press(B_HOME); sq.rec = 1; seq_start(1); run_ms(300); for (i = 0; i < 5u; i++) { key_note_post(D2, 70, 100, KF_REC); run_ms(170); }
            seq_stop_now(); sq.rec = 0; check(KEPT, "REC on elsewhere, a note on the 303: its line as it was");
        }
        sound_init(D2, 1); check(KEPT, "RESET SOUND: not the 303's");
        black(5);
    }
    /* ---- a project ---- */
    {
        uint8_t kn[A3K_N], n0[64], f0[64], p0[NPAR], o0[A3_NPOST]; uint32_t sg;
        kit_factory_load(3); run_ms(10); sg = session_sig();   /* (the CCs' raw 99s out) */
        a3_kn[D2][A3K_CUT] ^= 1u; check(session_sig() != sg, "a knob of the 303's turned: the session has changed (autosave)");
        (void)lk_put(P, D2, 0, A3_LK + A3K_CUT, 101);
        memcpy(kn, a3_kn[D2], A3K_N); memcpy(o0, a3_oth[D2], A3_NPOST); memcpy(p0, par, NPAR); grab(n0, f0);
        check(proj_save(0, "A3TEST  ") == 0, "a project saved");
        white(9); proj_new(); run_ms(30); check(!a3u.un, "a new project: no undo from the old one"); check(!A3_ON(D2) && a3_kn[D2][A3K_CUT] == A3K_DEF[A3K_CUT], "a new project: every track the LXR's");
        check(proj_load(0) == 0, "loaded"); run_ms(30);
        check(A3_ON(D2) && !memcmp(kn, a3_kn[D2], A3K_N) && !memcmp(o0, a3_oth[D2], A3_NPOST) && !memcmp(p0, par, NPAR) && same(n0, f0) &&
              lk_get(P, D2, 0, A3_LK + A3K_CUT) == 101, "the 303, its knobs, mix, line and locks as they were");
        check(proj_save(1, "A3TEST2 ") == 0 && proj_load(1) == 0 && proj_save(0, "A3TEST  ") == 0 &&
              !memcmp(nor + phys_base((uint32_t)pj.phys[0]) + 256, nor + phys_base((uint32_t)pj.phys[1]) + 256, PROJ_SLOT - 256u), "saved, loaded and saved again: the same bytes");
        pat_set_voices(P, PV_KIT, 10); run_ms(20); check(proj_save(0, "A3TEST  ") == 0 && proj_load(0) == 0 && par[PAR_VOL1 + D2] == p0[PAR_VOL1 + D2] && A3_ON(D2),
              "with a pattern's own kit too: the 303's mix is its own"); pat_set_voices(P, PV_FREE, 0);
    }
    /* ---- Elixir's (and 0.1, 0.2's) data: asked before anything is written ---- */
    {
        uint32_t ph, v = 0x4A52504Bu, w; uint8_t used[PROJ_NPHYS] = {0}; uint32_t i;
        for (i = 0; i < PROJ_NLOG; i++) if (pj.phys[i] >= 0) used[pj.phys[i]] = 1;
        for (ph = 0; ph < PROJ_NPHYS && used[ph]; ph++) ;
        check(ph < PROJ_NPHYS, "(a free slot)");
        memset(nor + phys_base(ph), 0x5A, 4096); memcpy(nor + phys_base(ph), &v, 4);
        persist_boot(); ui.dx_seen = 0; run_ms(100);
        check(fx_found == FX_PROJ && data_locked && ui.dx_ask == 1u && !strcmp(fx_name(), "ELIXIR'S"), "power-on with an Elixir project: the screen asks, nothing is written");
        shot("elixir-data"); w = web_flash_writes;
        check(proj_save(2, "NEW     ") == ST_LOCKED && web_flash_writes == w, "until then a save is refused");
        press(B_OCTDN); check(data_locked && nor[phys_base(ph) + 9] == 0x5A, "OCT-: kept, and still nothing saved");
        persist_boot(); ui.dx_seen = 0; run_ms(100); press(B_OCTUP); press(B_OCTUP); run_ms(400);
        check(!data_locked && !fx_found && nor[phys_base(ph)] == 0xFF && proj_exists(0), "OCT+ twice: Elixir's erased, FMOnAcid's own there");
    }
    /* ---- playing ---- */
    {
        uint32_t i, hits = 0; double e = 0;
        ui.track = D2; ui.mode = M_HOME; ui.force = 1; down(B_SEQ); black(0); up(B_SEQ);
        press(B_PLAY); for (i = 0; i < 600u; i++) { uint32_t k2; web_render(BLOCK); for (k2 = 0; k2 < BLOCK; k2++) e += out_l[k2] * out_l[k2]; hits += A3_ON(D2); }
        shot("playing"); check(e > 1.0, "the line sounds"); press(B_PLAY);
    }
    /* ---- RUMBLE on Drum 1: LXRACK's three windows, its own block ---- */
    {
        uint8_t l[NSPG][2], r0[RK_N]; uint32_t i, k, f, bad = 0, seen[RK_N] = {0}, e0 = 0, e1 = 0;
#define VA(p) (card_value(nm, 20, p, vp_get(p)), nm)
        char nm[24];
        proj_new(); run_ms(30); ui.mode = M_HOME; ui.track = 0; ui.perf = 0; ui.kplay = 0;
        press(B_EDIT); for (i = 0; i < 12u && ui.sect != S_MODEL; i++) press(B_EDIT);
        page_params(pp); check(pp[0] == VP_RK && pp[1] == VP_NONE && !rum_on && !strcmp(VA(pp[0]), "LXR"), "Drum 1's MODEL: LXR, no rumble");
        slow(EN_K1, 1); check(rum_on && rk[RK_ON] && par[PAR_MODEL1] == 0u, "KNOB 1: RUMBLE on, the kit's model untouched");
        for (i = 0; i < 5u; i++) {
            page_params(pp); ui.force = 1; run_ms(60); shot("rumble");
            for (k = 0; k < 4u; k++) if (pp[k] >= VP_RK && pp[k] <= VP_RK_LAST) seen[pp[k] - VP_RK]++;
            if (i < 4u) turn(EN_SELECT, 1);
        }
        for (i = 0; i < RK_N; i++) bad += seen[i] != 1u;
        check(!bad && ui.sect == S_MODEL && ui.half == 4u, "its five pages: each of LXRACK's knobs, once");
        turn(EN_SELECT, 1); check(ui.sect == S_OSC, "SELECT on: the kick's own pages"); turn(EN_SELECT, -5); check(ui.sect == S_MODEL && !ui.half, "and back");
        {
            static const char *const SN[10] = {"WASH", "ROLL", "LIMP", "TRIP", "REV", "FAST", "OFFB", "SUB", "SWEL", "AUTO"};
            static const uint8_t E[10] = {WASH + 1, ROLL + 1, LIMP + 1, TRIP + 1, REV + 1, FAST + 1, OFFB + 1, SUB + 1, SWEL + 1, 0};
            page_params(pp); bad = 0;
            for (i = 0; i < 10u; i++) { voice_trigger(0, 100, 60); run_ms(10); bad += strcmp(VA(pp[1]), SN[i]) != 0 || rum_kn[K_STYL] != E[i]; slow(EN_K2, 1); }
            check(!bad, "STYL: one click, one style: nine and AUTO"); slow(EN_K2, -3); check(!strcmp(VA(pp[1]), "OFFB"), "(OFFB)");
        }
        for (i = 2; i < RK_N; i++) vp_set(VP_RK + i, i == RK_CHOK ? 2u : 40u + 5u * i);
        memcpy(r0, rk, RK_N); run_ms(20);
        bad = 0; for (f = 0; f < FACTORY_NKITS; f++) { kit_factory_load(f); run_ms(3); bad += !rum_on || memcmp(rk, r0, RK_N) != 0; }
        check(!bad, "every factory kit loaded: the rumble on, its knobs as they stood");
        kit_save_ram(5, 0); kit_load_ram(5); kit_load_morph(6); kit_set_morph(255); run_ms(40); kit_set_morph(0);
        pat_set_voices(&pat[1], PV_KIT, 5); seq_set_next_pattern(1); run_ms(60); seq_set_next_pattern(0); run_ms(60);
        check(rum_on && !memcmp(rk, r0, RK_N), "a kit of one's own, a morph, a pattern's kit: the same"); pat_set_voices(&pat[1], PV_FREE, 0);
        bad = 0; for (i = 0; i < 200u; i++) { sp.tracks = 127; sp.sel = (uint8_t)(i % NSPELL); sp_cast(i * 2654435761u + 1u); run_ms(2); bad += !rum_on || memcmp(rk, r0, RK_N) != 0; }
        check(!bad, "200 spells: the same");
        /* the kick's knobs, over the kit's */
        kit_factory_load(14); for (i = RK_TUNE; i < RK_CHOK; i++) rk[i] = 64; rk[RK_CHOK] = 0; rk_sync(); run_ms(20);
        bad = 0; for (i = 0; i < 8u; i++) bad += par_base(RK_KICK[i][0]) != par[RK_KICK[i][0]];
        check(!bad, "TUNE .. CLCK at 64: the kit's kick, every value");
        {
            uint32_t d, v; static uint8_t was[NPAR]; bad = 0; memcpy(was, par, NPAR);
            for (d = 0; d < 128u; d++) for (v = 0; v < 128u; v++) {   /* lxctl.c knob() */
                uint32_t w = v << 8, x = w <= 0x4000u ? (d * w) >> 6 : w >= 0x7f00u ? 127u << 8 : (d << 8) + (((127u - d) * (w - 0x4000u) * 65u) >> 12);
                bad += rk_knob(v, d) != x >> 8; }
            check(!bad, "the knobs' curve: LXRACK's, 16384 pairs");
            vp_set(VP_RK + RK_TUNE, 67); vp_set(VP_RK + RK_CUT, 127); vp_set(VP_RK + RK_CHOK, 4); run_ms(20);
            check(par_base(PAR_COARSE1) == par[PAR_COARSE1] + 3u && (vc[0].osc.midi_freq >> 8) == par[PAR_COARSE1] + 3u && par_base(PAR_FILTER_FREQ_1) == 127u && vc[0].choke_grp == 3u && !memcmp(was, par, NPAR),
                  "TUNE +3, CUT, CHOK: in the voice; the kit's values as they were");
            vp_set(VP_RK + RK_CHOK, 0); par_set(PAR_CHOKE1, 2); run_ms(10); i = vc[0].choke_grp; vp_set(VP_RK + RK_CHOK, 1); run_ms(10); check(i == 2u && !vc[0].choke_grp, "CHOK: KIT the kit's group, OFF none"); vp_set(VP_RK + RK_CHOK, 0);
            kit_factory_load(20); run_ms(20); check((vc[0].osc.midi_freq >> 8) == par[PAR_COARSE1] + 3u, "another kit: its kick, 3 semitones up too");
            vp_set(VP_RK, 0); run_ms(20); check(!rum_on && (vc[0].osc.midi_freq >> 8) == par[PAR_COARSE1], "Model on LXR: the kick plain"); vp_set(VP_RK, 1);
        }
        {
            uint32_t set = 0; uint8_t g[FACTORY_NKITS];
            for (f = 0; f < FACTORY_NKITS; f++) { kit_factory_load(f); g[f] = rum_auto; set |= 1u << rum_auto; }
            for (f = 0, bad = 0; f < FACTORY_NKITS; f++) { kit_factory_load(f); bad += g[f] != rum_auto; }
            check(!bad && set == 63u, "AUTO: a kit always has the same groove; the 85 use all six");
            kit_factory_load(14); kit_save_ram(5, 0); i = (kit_load_ram(5), rum_auto); par[PAR_VOL1 + 4] ^= 1u; kit_save_ram(5, 0); kit_load_ram(5); check(rum_auto == i, "AUTO: a fader moved, the kit kept and loaded: its groove");
        }
        /* locks (a fresh pattern: the spells' left aside) */
        proj_new(); run_ms(30); vp_set(VP_RK, 1); ui.track = 0; ui.mode = M_HOME; seq_clear_track(0, P); main_set(P, 0, 0, 1); main_set(P, 0, 8, 1); press(B_EDIT); ui.sect = S_MODEL; ui.half = 0; rk[RK_RUMB] = 50; run_ms(20);
        key_hold(0); slow(EN_K3, 5); key_up(0); check(lk_get(P, 0, 0, RK_LK + RK_RUMB) == 55 && rk[RK_RUMB] == 50u, "a step held, RUMB: that step's lock");
        vp_set(VP_RK, 1); main_set(P, 0, 0, 1);
        (void)lk_put(P, 0, 0, RK_LK + RK_TUNE, 70); vp_set(VP_RK + RK_TUNE, 64); kit_factory_load(14);
        seq_start(1); run_ms(150); check(rum_kn[K_RUMB] == 55u && (vc[0].osc.midi_freq >> 8) == par[PAR_COARSE1] + 6u, "played: RUMB 55, TUNE +6 on step 1");
        run_ms(1100); check(rum_kn[K_RUMB] == 50u && (vc[0].osc.midi_freq >> 8) == par[PAR_COARSE1], "step 9: the knobs' own again"); 
        vp_set(VP_RK, 0); check(rk_lk[RK_TUNE] == 255u, "the rumble off: no lock left"); vp_set(VP_RK, 1);
        lk_clear(P, 0, 0, 64); for (i = 0; i < 16u; i++) main_set(P, 0, i, 1); sq.rec = 1; slow(EN_K3, 12); sq.rec = 0; for (i = k = 0; i < 16u; i++) k += lk_get(P, 0, i, RK_LK + RK_RUMB) >= 0;
        check(k > 3u, "REC, RUMB turned: into the steps"); seq_stop_now(); lk_clear(P, 0, 0, 64);
        { char n1[20], v1[20]; lk_name(n1, 20, RK_LK + RK_STYL); lk_value(v1, 20, RK_LK + RK_STYL, 7); check(!strcmp(n1, "STYL") && !strcmp(v1, "SUB") && lk_idx_code(LOCK_RUSH_IDX + 1u) == RK_LK + RK_STYL && vp_max(PAR_P2_DEST) == LOCK_RUSH_IDX + 16u, "the LOCKS page: STYL first, by name"); }
        /* Drum 1 a 303: no rumble; back: there */
        a3_machine(0, 1); run_ms(20); check(!rum_on && rk[RK_ON], "Drum 1 a 303: the rumble waits"); a3_machine(0, 0); run_ms(20); check(rum_on, "back to LXR: on again");
        { uint32_t sg = session_sig(); rk[RK_RING] ^= 1u; check(session_sig() != sg, "a rumble knob turned: the session has changed"); }
        vp_set(VP_RK + RK_DUCK, 11); vp_set(VP_RK + RK_STYL, 7); memcpy(r0, rk, RK_N); i = rum_auto;
        check(proj_save(0, "RUMTEST ") == 0, "saved"); proj_new(); run_ms(20); check(!rum_on && !memcmp(rk, RK_DEF, RK_N), "a new project: no rumble");
        check(proj_load(0) == 0, "loaded"); run_ms(20); check(rum_on && !memcmp(rk, r0, RK_N) && rum_auto == i, "the rumble, every knob as it stood");
        sound_init(0, 0); check(rum_on && !memcmp(rk + 1, RK_DEF + 1, RK_N - 1u), "CLEAR SOUND: its knobs as new, on as it was");
        /* 0.3's projects */
        {
            FILE *o = fopen("tests/fmonacid_03_rumble.bin", "rb"); static uint8_t b[16384];
            check(o && fread(b, 1, sizeof b, o) == sizeof b, "(two projects saved by 0.3)"); if (o) fclose(o);
            for (k = 0; k < 2u; k++) {
                memset(nor + phys_base((uint32_t)pj.phys[0]), 0xFF, PROJ_SLOT); memcpy(nor + phys_base((uint32_t)pj.phys[0]), b + 8192u * k, 8192);
                proj_new(); check(proj_load(0) == 0, "opened"); run_ms(20);
                check(rk[RK_ON] && rk[RK_RUMB] == 101u && rk[RK_TONE] == 33u && rk[RK_STYL] == 3u && A3_ON(0) == (int)k && (uint32_t)rum_on == !k,
                      k ? "0.3's with the 303 on Drum 1: the rumble waits under it" : "0.3's with RUMBLE: on, its knobs and style");
                if (!k) {
                    uint32_t np = sound_pages(l), dup = 0, q; for (i = 0; i < np; i++) for (q = 0; q < i; q++) dup += l[i][0] == l[q][0] && l[i][1] == l[q][1];
                    ui.track = 0; ui.mode = M_SOUND; ui.sect = S_MODEL; ui.half = 0; for (i = 0; i < 5u; i++) turn(EN_SELECT, 1);
                    check(!dup && ui.sect == S_OSC && par[PAR_MODEL1] == 0u, "its pages: each once; SELECT goes on past the rumble's");
                }
            }
            a3_machine(0, 0); run_ms(10);
            proj_new(); main_set(&pat[3], 0, 5, 1); par[PAR_MODEL1] = MD_NOISE;
            (void)lk_put(&pat[3], 0, 5, par_to_autodest(PAR_MDECAY1 + 6u), 77); (void)lk_put(&pat[3], 0, 5, par_to_autodest(PAR_MDECAY1 + 30u), 127); rk_old();
            check(lk_get(&pat[3], 0, 5, RK_LK + RK_LEN) == 77 && lk_get(&pat[3], 0, 5, RK_LK + RK_STYL) == 8 && lk_get(&pat[3], 0, 5, par_to_autodest(PAR_MDECAY1 + 6u)) < 0, "0.3's step locks of LEN and STYL: the same, in their new place");
        }
        /* it sounds */
        for (k = 0; k < 2u; k++) {
            kit_init_par(); memcpy(rk, RK_DEF, RK_N); vp_set(VP_RK, k); run_ms(900);
            voice_trigger(0, 127, SEQ_DEFAULT_NOTE);
            for (i = 0; i < 44100u / BLOCK; i++) {
                uint32_t q; web_render(BLOCK);
                for (q = 0; q < BLOCK; q++) if (i >= 44100u / BLOCK / 4u && i < 44100u / BLOCK / 2u) { uint32_t a = (uint32_t)((out_l[q] < 0 ? -out_l[q] : out_l[q]) * 32768.0f); if (k) e1 += a; else e0 += a; }
            }
        }
        printf("     (the sum of |out| from 250 to 500 ms after a kick: LXR %u, RUMBLE %u)\n", e0, e1);
        check(e1 > 2u * e0 + 1000u, "between 250 and 500 ms after the hit: with RUMBLE far more sounds than the kick alone");
    }
    printf("acid303_ui_test: %s (%d shots)\n", fails ? "FAILED" : "ok", shot_n);
    if (fails)
        printf("acid303_ui_test: %d FAILED\n", fails);
    return fails != 0;
}
