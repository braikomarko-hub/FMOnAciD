/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the T-8 bass gestures on a 303 track, driven through the panel as a user would (the browser build run
 * natively, as tests/ui_test.c): the step keys, a step held with the knobs, the accent and slide layers, the tracks'
 * order, a project saved and loaded.  Writes the screens to <dir>/a3-NN-name.ppm.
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
static uint32_t fl(uint32_t t, uint32_t s) { return P->lhi[t][s] & (A3L_ACC | A3L_SLD | A3L_TIE); }

int main(int argc, char **argv)
{
    uint16_t pp[4];
    uint32_t k;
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
    /* ---- Drum 2 on the 303 ---- */
    par_set(PAR_MODEL1 + D2, MD_EN);
    black(5);
    seq_clear_track(D2, P);
    run_ms(60);
    check(A3_ON(D2) && !A3_ON(D3) && !A3_ON(0), "Drum 2 on the 303 model, the others not");
    page_params(pp);
    check(pp[0] == PAR_BPM && pp[1] == PAR_SHUFFLE && pp[2] == PAR_TRACK_LENGTH && pp[3] == VP_A3_LAYER,
          "a 303 track's grid: Tempo, Shuffle, Length, Layer");
    /* ---- T1: a step key puts a note (C2 first), again takes it; the note deleted is the next new step's ---- */
    white(0);
    check(main_on(P, D2, 0) && snote(P, D2, 0) == 60u && !fl(D2, 0), "T1: an empty step tapped: C2 (note 60), no accent, slide or tie");
    /* ---- T2: the step held: KNOB 1 its note, KNOB 2 its accent, KNOB 3 its slide ---- */
    white(2);
    key_hold(2);
    page_params(pp);
    check(pp[0] == VP_A3_NOTE && pp[1] == VP_A3_ACC && pp[2] == VP_A3_SLD && pp[3] == VP_NONE, "T2: a step held: Note, Accent, Slide");
    slow(EN_K1, 7);
    check(snote(P, D2, 2) == 67u, "T2: KNOB 1 seven up: G2 (note 67)");
    turn(EN_K2, 1);
    turn(EN_K3, 1);
    shot("step-held");
    key_up(2);
    check(main_on(P, D2, 2) && fl(D2, 2) == (A3L_ACC | A3L_SLD), "T2: accent and slide on; let go, the step stays on");
    key_hold(3);
    turn(EN_K1, 200);
    key_up(3);
    check(main_on(P, D2, 3) && (fl(D2, 3) & A3L_TIE), "T2: KNOB 1 to the top on an empty step: n.tie, the step on");
    key_hold(3);
    slow(EN_K1, -1);
    key_up(3);
    check(main_on(P, D2, 3) && !(fl(D2, 3) & A3L_TIE) && snote(P, D2, 3) == 120u, "T2: one down from the tie: C7 (note 120)");
    key_hold(3);
    turn(EN_K1, -200);
    key_up(3);
    check(!main_on(P, D2, 3), "T2: KNOB 1 to the bottom: n.oFF, the step off");
    white(5);
    check(main_on(P, D2, 5) && snote(P, D2, 5) == 60u, "T1: a new step after the knob's n.oFF: still C2 (no step key has deleted a note)");
    white(2);
    check(!main_on(P, D2, 2), "T1: a full step tapped: off");
    white(2);
    check(main_on(P, D2, 2) && snote(P, D2, 2) == 67u && !fl(D2, 2), "T1: tapped again: the note it lost (G2), born with no accent or slide");
    white(6);
    check(main_on(P, D2, 6) && snote(P, D2, 6) == 67u, "T1: a new step takes the note last deleted (G2)");
    white(6);
    /* ---- T4: the layers: b.ACC, the step keys put and take the accents; b.SLd, the slides ---- */
    turn(EN_K4, 1);
    check(ui.a3_layer == 1u, "T4: KNOB 4 one up: the b.ACC layer");
    white(9);
    check(!main_on(P, D2, 9) && !fl(D2, 9), "T4 b.ACC: an empty step's key: nothing (no accent kept for later)");
    white(0); white(5);
    check(fl(D2, 0) == A3L_ACC && fl(D2, 5) == A3L_ACC && main_on(P, D2, 0), "T4 b.ACC: two step keys: their accents on, the steps as they were");
    white(5);
    check(!fl(D2, 5), "T4 b.ACC: again: the accent off");
    shot("layer-acc");
    turn(EN_K4, 1);
    check(ui.a3_layer == 2u, "T4: KNOB 4 again: the b.SLd layer");
    white(0); white(2);
    check(fl(D2, 0) == (A3L_ACC | A3L_SLD) && fl(D2, 2) == A3L_SLD, "T4 b.SLd: the slides on, the accent kept");
    shot("layer-sld");
    turn(EN_K4, -2);
    check(ui.a3_layer == 0u, "T4: KNOB 4 back: the NOTE layer");
    /* ---- a tie drawn, a line of it ---- */
    key_hold(1); turn(EN_K1, 200); key_up(1);
    white(8); white(10); white(12);
    key_hold(10); turn(EN_K1, -200); slow(EN_K1, 13); turn(EN_K2, 1); key_up(10);   /* C1, accented */
    check(snote(P, D2, 10) == 48u && fl(D2, 10) == A3L_ACC, "T2: from n.oFF thirteen up: C1 (note 48), accented");
    shot("grid-303");
    /* ---- another track is Elixir's as it was ---- */
    black(0);
    page_params(pp);
    check(pp[3] == VP_TRACK_VOL, "D1's grid: Volume on KNOB 4, as Elixir's");
    k = P->lhi[0][4];
    white(4);
    check(main_on(P, 0, 4) && P->lhi[0][4] == k, "D1: a step key is a step, nothing else");
    black(5);
    /* ---- the layers leave a drum track alone ---- */
    turn(EN_K4, 1);
    black(1);
    white(6);
    check(main_on(P, 3, 6) && !fl(3, 6), "SN with Drum 2 left on b.ACC: its step key still puts a step");
    black(5);
    turn(EN_K4, -1);
    /* ---- a project saved and loaded: the three bits come back ---- */
    {
        uint8_t before[64];
        for (k = 0; k < 64u; k++)
            before[k] = P->lhi[D2][k];
        check(proj_save(0, "A3TEST  ") == 0, "a project saved");
        seq_clear_track(D2, P);
        check(!fl(D2, 0), "(the track cleared: no bits)");
        check(proj_load(0) == 0, "the project loaded");
        run_ms(100);
        check(!memcmp(before, P->lhi[D2], 64) && fl(D2, 0) == (A3L_ACC | A3L_SLD) && (fl(D2, 1) & A3L_TIE),
              "accent, slide and tie come back as saved");
    }
    /* ---- an empty step held: Accent and Slide do nothing; a step off loses its switches ---- */
    key_hold(9); turn(EN_K2, 1); turn(EN_K3, 1); key_up(9);
    check(!main_on(P, D2, 9) && !fl(D2, 9), "T2: an empty step held, Accent and Slide turned: nothing");
    check(fl(D2, 0) == (A3L_ACC | A3L_SLD), "(step 1 has its accent and slide)");
    white(0);
    check(!main_on(P, D2, 0) && !fl(D2, 0), "a step off: no accent or slide left");
    key_hold(0); slow(EN_K1, 5); key_up(0);
    check(main_on(P, D2, 0) && !fl(D2, 0), "T2: the Note knob puts a step there: plain");
    /* ---- a generator's track: the live copy follows the knobs ---- */
    P->gen[D2][0] = GEN_TURING;
    run_ms(200);
    if (gen_live(P, D2)) {
        key_hold(12); slow(EN_K1, 5); turn(EN_K2, 1); key_up(12);
        check(main_on(P, D2, 12) && main_on(&gpat, D2, 12) && gpat.lhi[D2][12] == P->lhi[D2][12] && fl(D2, 12) == A3L_ACC,
              "generator on: the Note knob's step and its accent are in the live copy too");
        key_hold(12); turn(EN_K1, -200); key_up(12);
        check(!main_on(P, D2, 12) && !main_on(&gpat, D2, 12) && !(gpat.lhi[D2][12] & 0x13u),
              "generator on: the Note knob's OFF is in the live copy too");
        key_hold(13); turn(EN_K1, 200); key_up(13);
        check(main_on(&gpat, D2, 13) && (gpat.lhi[D2][13] & A3L_TIE), "generator on: a TIE is in the live copy too");
    } else
        check(0, "(the generator did not go live: the three checks above did not run)");
    P->gen[D2][0] = 0;
    run_ms(100);
    /* ---- T3: the step keyboard: KEYS + REC, stopped: a key writes the step shown and goes on ---- */
    seq_clear_track(D2, P);
    press(B_HOME);
    btns |= 1u << B_OCTDN; web_buttons(btns); run_ms(40);
    press(B_EDIT);
    btns &= ~(1u << B_OCTDN); web_buttons(btns); run_ms(40);
    check(ui.mode == M_KEYS && ui.track == D2 && !a3_stepkb(), "SHIFT + EDIT: KEYS on Drum 2; REC off: the keys only play");
    tap_key(WHITE_KEY[0]);
    check(!main_on(P, D2, 0), "KEYS without REC: a key writes nothing");
    press(B_REC);
    page_params(pp);
    check(sq.rec && a3_stepkb() && ui.a3_st == 0 && pp[0] == VP_KOCT && pp[1] == VP_A3_ST && pp[2] == VP_A3_ACC && pp[3] == VP_A3_SLD,
          "REC on: the step keyboard at St. 1; Octave, Step, Accent, Slide");
    {
        uint32_t n0 = 53u + WHITE_KEY[0] + 12u * (ui.koct - 3u), n1 = 53u + WHITE_KEY[2] + 12u * (ui.koct - 3u);
        tap_key(WHITE_KEY[0]);
        check(main_on(P, D2, 0) && snote(P, D2, 0) == n0 && !fl(D2, 0) && ui.a3_st == 1, "a key: its note in step 1, plain; on to St. 2");
        turn(EN_K3, 1);
        check(fl(D2, 0) == A3L_ACC && !fl(D2, 1), "Accent turned: the step just written takes it");
        tap_key(WHITE_KEY[2]);
        turn(EN_K4, 1);
        check(main_on(P, D2, 1) && snote(P, D2, 1) == n1 && fl(D2, 1) == A3L_SLD && ui.a3_st == 2, "the next key: step 2; Slide turned: its slide");
        btns |= 1u << B_OCTDN; web_buttons(btns); run_ms(40);
        tap_key(WHITE_KEY[5]);
        btns &= ~(1u << B_OCTDN); web_buttons(btns); run_ms(40);
        check(main_on(P, D2, 2) && fl(D2, 2) == A3L_TIE && ui.a3_st == 3, "OCT- + a key: a tie in step 3; on to St. 4");
        tap_key(BLACK_KEY[0]);
        check(main_on(P, D2, 3) && snote(P, D2, 3) == 53u + BLACK_KEY[0] + 12u * (ui.koct - 3u) && ui.a3_st == 4, "a black key is a note too (step 4)");
        slow(EN_K2, 3);
        check(ui.a3_st == 7 && !main_on(P, D2, 4) && !main_on(P, D2, 5) && !main_on(P, D2, 6), "Step three up: St. 8, the steps passed left empty (rests)");
        slow(EN_K2, -7);
        turn(EN_K3, -1);
        check(ui.a3_st == 0 && !fl(D2, 0) && snote(P, D2, 0) == n0, "Step back to St. 1, Accent off: that step's accent off, its note kept");
        tap_key(WHITE_KEY[2]);
        check(snote(P, D2, 0) == n1 && !fl(D2, 0) && ui.a3_st == 1, "a key there: the step's note replaced");
        ui.a3_st = 15;
        tap_key(WHITE_KEY[0]);
        check(main_on(P, D2, 15) && ui.a3_st == 0, "after the last step: St. 1 again");
        ui.force = 1; run_ms(120);
        shot("step-keyboard");
    }
    press(B_REC);
    check(!sq.rec && !a3_stepkb(), "REC off: the keys play again");
    btns |= 1u << B_OCTDN; web_buttons(btns); run_ms(40);
    press(B_EDIT);
    btns &= ~(1u << B_OCTDN); web_buttons(btns); run_ms(40);
    check(ui.mode != M_KEYS && !ui.kplay, "SHIFT + EDIT again: KEYS off");
    /* ---- the 303's MODEL page ---- */
    press(B_HOME);
    press(B_EDIT);
    for (k = 0; k < 12u && ui.sect != S_MODEL; k++)
        press(B_EDIT);
    check(ui.mode == M_SOUND && ui.sect == S_MODEL && ui.track == D2, "EDIT to Drum 2's MODEL page");
    ui.force = 1;
    run_ms(120);
    shot("model-303");
    /* ---- dEVILish: two pages on a 303 track, kept in the LXR knobs a 303 never sounds ---- */
    {
        static const uint8_t SS[4] = {S_FM, S_CLICK, S_FILTER, S_AEG};
        uint8_t l[NSPG][2];
        uint32_t v, i, j, q, n, found, bad = 0, hasfm = 0, hascl = 0, hasflt = 0;
        for (v = 0; v < 3u; v++)
            for (i = 0; i < 13u; i++) {
                for (found = 0, j = 0; j < 4u; j++)
                    for (q = 8; q < 16u; q++)
                        found |= LXR_PAGES[v][SS[j]][q] == A3_DV_PAR(i, v);
                bad += !found;
                for (j = 0; j < i; j++)
                    bad += A3_DV_PAR(j, v) == A3_DV_PAR(i, v);
            }
        check(!bad, "dEVILish's 13 places: each one of the track's own FM, TRANSIENT, FILTER or AMP EG knobs, no two the same");
        check(ui.mode == M_SOUND && ui.track == D2 && A3_ON(D2), "(on Drum 2's sound pages)");
        n = sound_pages(l);
        for (i = 0; i < n; i++) {
            hasfm |= l[i][0] == S_FM;
            hascl |= l[i][0] == S_CLICK;
            hasflt |= l[i][0] == S_FILTER || l[i][0] == S_AEG;
        }
        check(hasfm && hascl && !hasflt, "a 303 track's pages: dEVILish's two sections; no FILTER, no AMP EG");
        ui.sect = S_FM; ui.half = 0; ui.force = 1; run_ms(60);
        page_params(pp);
        check(pp[0] == VP_DV + 12u && pp[1] == VP_DV && pp[2] == VP_DV + 1u && pp[3] == VP_DV + 2u, "dEVILish 1/2: the switch, OVDR, FM, TRCK");
        check(vp_get(VP_DV + 12u) == 0 && vp_get(VP_DV) == 25u && vp_get(VP_DV + 3u) == 64u && vp_get(VP_DV + 5u) == 50u,
              "never touched: off, and the TB-303's values shown (OVDR 25, VDEC 64, ADEC 50)");
        run_ms(50);
        check(!a3v[D2].k[A3_DFON], "the voice: dEVILish off");
        turn(EN_K1, 1);
        for (bad = 0, i = 0; i < 12u; i++)
            bad += par[A3_DV_PAR(i, D2)] != A3_NEUTRAL[i];
        check(par[A3_DV_PAR(12u, D2)] == A3_DV_ON && !bad, "the switch turned on: on, the twelve set to the TB-303's");
        slow(EN_K2, 5);
        run_ms(50);
        check(par[A3_DV_PAR(0, D2)] == 30u && a3v[D2].k[A3_DFON] == 1u && a3v[D2].k[A3_DF] == 30u, "OVDR five up: 30, in the voice too");
        ui.force = 1; run_ms(80);
        shot("devilish-1");
        ui.sect = S_CLICK; ui.half = 0; ui.force = 1; run_ms(60);
        page_params(pp);
        check(pp[0] == VP_DV + 7u && pp[3] == VP_DV + 10u, "dEVILish 2: SWP, SPD, MUFF, CUTX");
        turn(EN_K1, 5);
        run_ms(50);
        check(par[A3_DV_PAR(7u, D2)] == 2u && a3v[D2].k[A3_DF + 7] == 2u, "SWP to the end: SELF (2), no further");
        ui.force = 1; run_ms(80);
        shot("devilish-2");
        ui.sect = S_FM; ui.half = 0;
        turn(EN_K1, -1);
        run_ms(50);
        check(par[A3_DV_PAR(12u, D2)] == A3_DV_SET && !a3v[D2].k[A3_DFON] && par[A3_DV_PAR(0, D2)] == 30u, "the switch off: the voice plain, the knobs kept");
        turn(EN_K1, 1);
        check(par[A3_DV_PAR(12u, D2)] == A3_DV_ON && par[A3_DV_PAR(0, D2)] == 30u && par[A3_DV_PAR(7u, D2)] == 2u, "on again: as they were left");
        check(sect_half_used(0, S_FILTER, 0) && sect_par(0, S_FM, 0, 0) == LXR_PAGES[0][S_FM][8], "D1 (LXR): its FILTER and FM pages as Elixir's");
        for (bad = 0, i = 0; i < 13u; i++)
            bad += par_unheard(D2, A3_DV_PAR(i, D2)) != 2u;
        check(!bad && !par_unheard(0, A3_DV_PAR(3u, 0)), "dEVILish's 13 places read as unheard on the 303 track (SPELLS and WANDER skip them); on D1 they are the LXR's");
    }
    /* ---- Control All leaves a 303 track's dEVILish alone ---- */
    {
        uint32_t i, bad = 0, sw = par[A3_DV_PAR(12u, D2)];
        uint8_t was[13];
        static const uint8_t SS[4] = {S_FM, S_CLICK, S_FILTER, S_AEG};
        for (i = 0; i < 13u; i++)
            was[i] = par[A3_DV_PAR(i, D2)];
        for (i = 0; i < 4u; i++) {
            uint32_t h, k;
            for (h = 0; h < 2u; h++)
                for (k = 0; k < 4u; k++)
                    bad += ca_par_at(0, SS[i], h, k, D2) != 0u;
        }
        check(!bad, "Control All from Drum 1's FM, TRANSIENT, FILTER, AMP EG pages: nothing of the 303 track's");
        check(ca_par_at(0, S_MIX, 0, 0, D2) != 0u, "(its MIX page is still reached)");
        ui.track = D2; ui.sect = S_FM; ui.half = 0;
        btns |= 1u << B_OCTUP; web_buttons(btns); run_ms(40);
        turn(EN_K3, 2);
        btns &= ~(1u << B_OCTUP); web_buttons(btns); run_ms(40);
        for (bad = 0, i = 0; i < 13u; i++)
            bad += i != 1u && par[A3_DV_PAR(i, D2)] != was[i];
        check(!bad && par[A3_DV_PAR(12u, D2)] == sw, "OCT+ and a knob on dEVILish's page: that knob at most, nothing else");
    }
    /* ---- RUMBLE: a model of Drum 1 (LXRACK's DR): the LXR kick and its rumble ---- */
    {
        uint32_t i, mx = 0, e0 = 0, e1 = 0;
        static int16_t blk[BLOCK * 2];
        check(model_ok(0, MD_NOISE) && !model_ok(1, MD_NOISE) && !model_ok(3, MD_NOISE) && model_ok(0, MD_EN),
              "RUMBLE: Drum 1's alone; the 303 still on Drum 1-3");
        press(B_HOME);
        black(0);
        press(B_EDIT);
        for (i = 0; i < 12u && ui.sect != S_MODEL; i++)
            press(B_EDIT);
        check(ui.mode == M_SOUND && ui.sect == S_MODEL && ui.track == 0, "(Drum 1's MODEL page)");
        page_params(pp);
        check(pp[0] == PAR_MODEL1, "(KNOB 1: the model)");
        par_set(PAR_MDECAY1, 3); par_set(PAR_MDECAY1 + 18u, 99);
        vp_set(PAR_MODEL1, MD_NOISE);
        run_ms(60);
        check(par[PAR_MODEL1] == MD_NOISE && rum_on && par[PAR_MDECAY1] == 64u && par[PAR_MDECAY1 + 18u] == 64u && par[PAR_MDECAY1 + 30u] == 0u,
              "the model turned to RUMBLE: on, its knobs at the middle, the style WASH");
        check(rum_kn[K_RUMB] == 64u && rum_kn[K_PTCH] == 64u && rum_kn[K_STYL] == WASH + 1, "the rumble has them");
        check(!lxr_unheard(0) && sect_half_used(0, S_OSC, 0) && sect_half_used(0, S_FILTER, 0), "Drum 1's LXR pages stay: it is the LXR's kick");
        page_params(pp);
        check(pp[1] == PAR_MDECAY1 && pp[2] == PAR_MDECAY1 + 6u, "the MODEL page: RUMB, LEN ..");
        ui.force = 1; run_ms(100);
        shot("rumble");
        par_set(PAR_MDECAY1 + 30u, 127);
        run_ms(40);
        check(rum_kn[K_STYL] == SWEL + 1, "STYL at the top: SWEL");
        par_set(PAR_MDECAY1 + 30u, 20);              /* ROLL */
        run_ms(40);
        /* a kick, then silence where the kick alone has ended: with RUMBLE on something still sounds */
        seq_clear_track(0, P);
        voice_trigger(0, 127, SEQ_DEFAULT_NOTE);
        for (i = 0; i < 44100u / BLOCK; i++) {
            uint32_t k;
            web_render(BLOCK);
            for (k = 0; k < BLOCK; k++) {
                int32_t a = (int32_t)((out_l[k] < 0 ? -out_l[k] : out_l[k]) * 32768.0f);
                if (i >= 44100u / BLOCK / 4u && i < 44100u / BLOCK / 2u)
                    e1 += (uint32_t)a;
            }
        }
        check(rumb.alive || rumb.ncap >= CAPN, "a hit: the rumble captured the kick");
        vp_set(PAR_MODEL1, 0);
        run_ms(500);
        check(!rum_on, "the model back to LXR: the rumble off");
        voice_trigger(0, 127, SEQ_DEFAULT_NOTE);
        for (i = 0; i < 44100u / BLOCK; i++) {
            uint32_t k;
            web_render(BLOCK);
            for (k = 0; k < BLOCK; k++) {
                int32_t a = (int32_t)((out_l[k] < 0 ? -out_l[k] : out_l[k]) * 32768.0f);
                if (i >= 44100u / BLOCK / 4u && i < 44100u / BLOCK / 2u)
                    e0 += (uint32_t)a;
            }
        }
        printf("     (the sum of |out| from 250 to 500 ms after a kick: LXR %u, RUMBLE %u)\n", e0, e1);
        check(e1 > 2u * e0 + 1000u, "between 250 and 500 ms after the hit: with RUMBLE far more sounds than the kick alone");
        (void)mx; (void)blk;
    }
    printf("acid303_ui_test: %s (%d shots)\n", fails ? "FAILED" : "ok", shot_n);
    if (fails)
        printf("acid303_ui_test: %d FAILED\n", fails);
    return fails != 0;
}
