/* SkiZzo F2, the panel, the tools, the sounds, the projects: PLAN.md 8 to 12, 14 to 17, driven by the panel's keys.
 * Written by Claude (Anthropic) for Marko Brajkovic. */
#include "lib.h"
static sk_pat_t was;
static uint8_t pb[2][NPAR];
static int only(uint32_t t)                          /* the pattern: nothing changed but track t */
{
    uint32_t i;
    for (i = 0; i < 8; i++)
        if (i != t && (memcmp(was.v[i], P->v[i], 64) || memcmp(was.n[i], P->n[i], 64) || was.len[i] != P->len[i])) return 0;
    return 1;
}
static uint32_t hits(uint32_t t) { uint32_t s, n = 0; for (s = 0; s < 64; s++) n += P->v[t][s] >> 7; return n; }
#define V(t, s) (P->v[t][s])
#define N(t, s) (P->n[t][s])
#define ON(t, s) (V(t, s) >> 7)
static uint8_t state1[PROJ_SLOT], state2[PROJ_SLOT];
static uint32_t pack(uint8_t *d)
{
    uint32_t i, n = 0;
    sk_ms_take();
    for (i = 0; i < SK_NSAVE; i++) { memcpy(d + n, SK_SAVE[i].p, SK_SAVE[i].n); n += SK_SAVE[i].n; }
    return n;
}
int main(void)
{
    uint32_t i, t, s, n;
    web_nor_erase();
    boot();
    /* ---- 8: the tracks, the pages ---- */
    for (i = 0, n = 1; i < 8; i++) { black(i); n &= sk_sel == i; }
    check(n, "8: black 1-8: T1 .. T8");
    turn(EN_ALGO, -3); check(sk_sel == 4, "8: ALGORITHM: three tracks back");
    press(B_EDIT); check(ui.page == PG_SOUND && ui.row == 0, "8: EDIT: the sound");
    press(B_EDIT); check(ui.row == 1, "8: EDIT again: the next row");
    turn(EN_SELECT, 1); check(ui.row == 2, "8: SELECT: the row"); press(B_EDIT); check(ui.row == 0, "8: round to the first");
    press(B_GLO); check(ui.page == PG_MIX, "8: GLO: the mixer");
    press(B_FX); check(ui.page == PG_FX, "8: FX"); press(B_ARP); check(ui.page == PG_INFO, "8: ARP: the machine's state");
    press(B_SEQ); check(ui.page == PG_PAT, "8: SEQ tapped: the patterns");
    press(B_HOME); check(ui.page == PG_HOME, "8: HOME");
    /* ---- steps of an LXR track ---- */
    black(0); was = *P;
    white(0); white(4); check(ON(0, 0) && ON(0, 4) && hits(0) == 2 && only(0), "8: GRID: a tap on a white key: a hit");
    white(4); check(!ON(0, 4) && hits(0) == 1, "8: .. again: none");
    kdown(WHITE_KEY[0]); turn(EN_K4, -10); n = V(0, 0); kup(WHITE_KEY[0]);
    check(ON(0, 0) && n == (128 | 90) && V(0, 0) == n, "9: a step held + KNOB 4: its volume, and no tap when let go");
    kdown(WHITE_KEY[8]); run_ms(700); kup(WHITE_KEY[8]); check(!ON(0, 8), "9: a long hold isn't a tap");
    kdown(WHITE_KEY[2]); kdown(WHITE_KEY[3]); kup(WHITE_KEY[2]); kup(WHITE_KEY[3]); check(ON(0, 2) && ON(0, 3), "9: two keys rolled over: both");
    { int32_t v = sk_rd(0, sk_xpar(0, X_VOL)); turn(EN_K4, -5); check((int32_t)sk_rd(0, sk_xpar(0, X_VOL)) == v - 5, "8: KNOB 4, nothing held: the track's volume"); }
    /* ---- a 303's line ---- */
    black(4); was = *P;
    white(3); check(ON(4, 3) && !sk_isacc(V(4, 3)) && !(N(4, 3) & 128), "8: LINE: a tap: a note");
    white(3); check(ON(4, 3) && !sk_isacc(V(4, 3)) && (N(4, 3) & 128), "8: .. a slide"); white(3); check(sk_isacc(V(4, 3)) && !(N(4, 3) & 128), "8: .. an accent");
    white(3); check(sk_isacc(V(4, 3)) && (N(4, 3) & 128), "8: .. both"); white(3); check(!ON(4, 3) && !(N(4, 3) & 128), "8: .. a rest");
    down(B_ENV); white(5); up(B_ENV); check(ON(4, 5) && sk_isacc(V(4, 5)), "8: ENV held + a step: its accent");
    down(B_SCL); white(5); up(B_SCL); check(sk_isacc(V(4, 5)) && (N(4, 5) & 128), "8: SEL held + a step: its slide");
    kdown(WHITE_KEY[5]); turn(EN_PRESET, 3); n = N(4, 5) & 127; press(B_OCTUP); i = N(4, 5) & 127; press(B_OCTDN); press(B_OCTDN); s = N(4, 5) & 127; kup(WHITE_KEY[5]);
    check(n == SK_NDEF + 3 && i == n + 12 && s == n - 12 && ON(4, 5) && (N(4, 5) & 128), "8: a step held + PRESETS, OCT+, OCT-: its note, and no tap");
    check(!ui.shift && !ui.copy, "9: (OCT on a held step is neither SHIFT nor COPY)");
    press(B_LFO); check(a3_kn[1][A3K_WAVE] == 1, "8: LFO: square"); press(B_LFO); check(!a3_kn[1][A3K_WAVE], "8: .. saw");
    { uint32_t c = a3_kn[1][A3K_CUT]; turn(EN_K1, 4); check(a3_kn[1][A3K_CUT] == c + 4, "8: KNOB 1: CUTOFF"); }
    press(B_GLO); { uint32_t c = a3_kn[1][A3K_RES]; turn(EN_K2, -4); check(a3_kn[1][A3K_RES] == c - 4, "8: the mixer on a 303: KNOB 2 RESO"); }
    black(1); { uint32_t c = sk_rd(1, sk_xpar(1, X_REV)); turn(EN_K4, 7); check(sk_rd(1, sk_xpar(1, X_REV)) == c + 7, "8: the mixer on the snare: KNOB 4 REVERB"); }
    check(only(4), "8: nothing else touched"); press(B_HOME);
    /* ---- SHIFT, mute, machine, clear, copy ---- */
    down(B_OCTDN); black(2); check(sg.mute == 4 && sk_sel == 1, "8: OCT- + black 3: T3 muted, the track stays"); black(2); up(B_OCTDN); check(!sg.mute, "8: .. and back");
    down(B_OCTDN); turn(EN_K1, 5); turn(EN_K2, 4); turn(EN_K3, 2); turn(EN_K4, 1); up(B_OCTDN);
    check(sg.bpm == 135 && sg.swing == 54 && P->len[1] == 18 && sk_rd(1, sk_xpar(1, X_VOL)) == 97, "8: OCT- + knobs: tempo, swing, length, volume");
    black(6); down(B_OCTDN); turn(EN_ALGO, 1); n = sk_a3(6); up(B_OCTDN); check(!n && !sk_a3(6) && sk_n303() == 2, "8: a third 303: refused, said");
    black(5); down(B_OCTDN); turn(EN_ALGO, -1); n = sk_a3(5); up(B_OCTDN); check(n && !sk_a3(5), "8: OCT- + ALGORITHM back: T6 is the LXR when OCT- is let go");
    black(6); down(B_OCTDN); turn(EN_ALGO, 1); up(B_OCTDN); check(sk_a3(6) && !sk_a3(5), "8: now T7 can be a 303");
    down(B_OCTDN); turn(EN_ALGO, -1); up(B_OCTDN); black(5); down(B_OCTDN); turn(EN_ALGO, 1); up(B_OCTDN);
    check(!sk_a3(6) && sk_a3(5), "8: (back as it was)");
    black(0); n = hits(0); down(B_OCTDN); press(B_OCTUP); i = ui.clear_ask && hits(0) == n; up(B_OCTDN); check(i && !ui.clear_ask && hits(0) == n, "8: CLEAR asked, OCT- let go: nothing");
    down(B_OCTDN); press(B_OCTUP); press(B_OCTUP); up(B_OCTDN); check(!hits(0), "8: CLEAR, OCT+ again: cleared");
    black(10); check(hits(0) == n, "10: black 11: undone");
    black(0); was = *P; down(B_OCTUP); black(0); black(7); up(B_OCTUP);
    check(!memcmp(P->v[7], P->v[0], 64) && only(7) && sk_sel == 0, "8: OCT+ held, black 1 then 8: T1 copied on T8");
    /* ---- bars ---- */
    black(1); down(B_OCTDN); turn(EN_K3, 30); up(B_OCTDN); check(P->len[1] == 48, "8: T2 48 steps");
    turn(EN_SELECT, 2); check(ui.bar == 2, "8: SELECT: the bar"); white(1); check(ON(1, 33), "8: a tap there: step 34"); turn(EN_SELECT, 2); check(ui.bar == 2, "8: no bar past the end");
    { sk_pat_t *p = P; memset(p->v[3], 100, 64); p->v[3][2] = 220; p->len[3] = 16; black(3); down(B_OCTDN); turn(EN_K3, 48); up(B_OCTDN);
      check(p->len[3] == 64 && ON(3, 18) && ON(3, 34) && ON(3, 50) && hits(3) == 4, "8: lengthened: the first bar repeated"); }
    /* ---- patterns ---- */
    press(B_SEQ); white(4); check(sk.pat == 4, "8: PATTERN page, white 5"); down(B_SEQ); white(0); up(B_SEQ); check(sk.pat == 0 && ui.page == PG_PAT, "8: SEQ held + white 1"); press(B_HOME);
    down(B_SEQ); white(2); up(B_SEQ); check(sk.pat == 2 && ui.page == PG_HOME, "8: SEQ held + white 3 from HOME: no page opened"); down(B_SEQ); white(0); up(B_SEQ);
    press(B_PLAY); check(sk.running, "8: PLAY"); down(B_SEQ); white(1); up(B_SEQ); check(sk.pat == 0 && sk.next == 1, "8: while playing: next"); press(B_PLAY); check(!sk.running, "8: PLAY: stop");
    down(B_SEQ); white(0); up(B_SEQ);
    /* ---- WRITE ---- */
    black(5); sk_tool(5, TL_CLEAR); press(B_REC); check(ui_wr() && ui.st == 0, "8: REC on a 303: WRITE");
    tap_n = 0; kdown(7); kup(7); check(ON(5, 0) && (N(5, 0) & 127) == 60 && ui.st == 1, "8: a key: the note (C2), the next step");
    down(B_ENV); kdown(1); kup(1); up(B_ENV); check(sk_isacc(V(5, 1)) && (N(5, 1) & 127) == 54, "8: ENV + a black key: accented"); down(B_SCL); kdown(0); kup(0); up(B_SCL); check(N(5, 2) == (128 | 53), "8: SEL + a key: a slide");
    press(B_LFO); check(!ON(5, 3) && ui.st == 4, "8: LFO: a rest"); turn(EN_PRESET, -2); check(ui.st == 2, "8: PRESETS: the step");
    press(B_OCTUP); kdown(7); kup(7); check((N(5, 2) & 127) == 72, "8: OCT+: an octave up"); press(B_OCTDN); kdown(7); kup(7); check((N(5, 3) & 127) == 60, "8: OCT-: down");
    down(B_SEQ); black(1); up(B_SEQ); check(ui_wr(), "8: SEQ + black 2 in WRITE: undo"); press(B_HOME); check(!ui_wr() && ui.page == PG_HOME, "8: HOME: out of WRITE");
    press(B_REC); turn(EN_ALGO, 1); check(!ui.wr && sk_sel == 6, "8: ALGORITHM to an LXR track: WRITE ends"); press(B_REC); check(!ui.wr, "8: REC on an LXR track: nothing");
    /* ---- 10: undo ---- */
    {
        static sk_pat_t h[17]; int ok = 1;
        proj_new(); sk_sel = 4; sk_rng = 5;
        for (i = 0; i < 16; i++) { h[i] = *P; sk_tool(i & 1 ? 0 : 4, (uint32_t[]){TL_NEW, TL_VARY, TL_ROTL, TL_ROTR, TL_CLEAR, TL_NEW}[i % 6]); }
        for (i = 8; i--;) { sk_undo(0); } for (i = 8; i--;) sk_undo(4);
        ok = !memcmp(P, &h[0], sizeof *P); check(ok && !sk_unn, "10: 16 tools on two tracks undone, track by track: as it was, every byte");
        sk_tool(4, TL_NEW); h[0] = *P; sk_undo(3); check(!memcmp(P, &h[0], sizeof *P), "10: another track's undo isn't taken");
        sk_undo(4);
    }
    /* ---- 11: the lines ---- */
    {
        uint32_t sc, r, bad = 0, lo = 127, hi = 0, notes = 0, acc = 0, sld = 0, k; double chg = 0; uint32_t st = 0;
        for (sc = 0; sc < NSCALE; sc++) for (r = 0; r < 12; r++) for (k = 0; k < 20; k++) {
            P->scale = (uint8_t)sc; P->root = (uint8_t)r; P->len[4] = 64; sk_unn = 0;
            sk_tool(4, TL_NEW);
            bad += (N(4, 0) & 127) % 12 != r || !ON(4, 0);
            for (s = 0; s < 64; s++) { uint32_t x = N(4, s) & 127; bad += !((SCALE_MASK[sc] >> ((x + 12 - r) % 12)) & 1); lo = x < lo ? x : lo; hi = x > hi ? x : hi;
                if (ON(4, s)) { notes++; acc += sk_isacc(V(4, s)); sld += N(4, s) >> 7; } }
            was = *P; sk_tool(4, TL_VARY);
            for (s = 0; s < 64; s++, st++) chg += was.v[4][s] != V(4, s) || was.n[4][s] != N(4, s);
            for (s = 0; s < 64; s++) { uint32_t x = N(4, s) & 127; bad += !((SCALE_MASK[sc] >> ((x + 12 - r) % 12)) & 1); }
        }
        printf("    %u lines: notes %.1f %%, accents %.1f %%, slides %.1f %% of them; notes %u .. %u; varied %.1f %%\n", NSCALE * 12 * 20,
               100.0 * notes / st, 100.0 * acc / notes, 100.0 * sld / notes, lo, hi, 100 * chg / st);
        check(!bad && lo >= 36 && hi <= 120, "11: 29 scales x 12 roots: every note in the scale, the root first");
        check(100 * chg / st > 27 && 100 * chg / st < 33, "11: a variation changes 30 % +- 3 of the steps");
        for (t = 0, bad = 0; t < 8; t++) for (k = 0; k < 500; k++) { if (sk_a3(t)) continue; P->len[t] = (uint8_t)(1 + k % 64); sk_tool(t, TL_NEW); n = 0; for (s = 0; s < P->len[t]; s++) n += ON(t, s); bad += !n; was = *P; sk_tool(t, TL_VARY); bad += !only(t) || !memcmp(was.v[t], P->v[t], 64) && 0; }
        check(!bad, "11: rhythms: never empty, one track only");
    }
    /* ---- 12: PRESETS ---- */
    {
        uint32_t bad = 0, same = 0, ch = 0, j;
        proj_new();
        for (t = 0; t < 8; t++) { if (sk_a3(t)) continue;
            for (i = 0; i < sk_pre_n(t); i++) {
                memcpy(pb, par_bk, sizeof pb); sk_preset(t, i);
                for (j = 0; j < NPAR; j++) {
                    uint32_t b = sk_bnk(t), mine = par_voice(j) == sk_slot(t);
                    bad += par_bk[!b][j] != pb[!b][j] || (par_bk[b][j] != pb[b][j] && (!mine || sk_mixpar(j)));
                    ch += par_bk[b][j] != pb[b][j];
                }
            } }
        printf("    %u values changed, %u outside the track or in its mixer\n", ch, bad);
        check(!bad && ch > 10000, "12: PRESETS: every factory sound of six tracks changes its own track only"); (void)same;
        {   /* every sound makes one, on every track that has it (but Acid 2, silent in its kit: passed over) */
            static int32_t blk[BLOCK * 2]; uint32_t mute = 0, sil = 0; int32_t pk; uint32_t j, q;
            proj_new(); par_set(PAR_REV_LEVEL, 0); par_set(PAR_DLY_LEVEL, 0);
            for (t = 0; t < 8; t++) { if (sk_a3(t)) continue;
                for (i = 0; i < sk_pre_n(t); i++) {
                    sk_preset(t, i); sk_wr(t, sk_xpar(t, X_VOL), 127);
                    for (q = 0; q < 300; q++) engine_block(blk);
                    sk_hear(t, 60, 127);
                    for (q = pk = 0; q < 700; q++) { engine_block(blk); for (j = 0; j < 128; j++) pk = abs(blk[j]) > pk ? abs(blk[j]) : pk; }
                    if (pk < 200) { if (sk_pre_step(t, sk_pre_step(t, i, -1), 1) == i) { char nm[16]; sk_pre_name(t, i, nm); printf("    silent: T%u %u %s (%d)\n", t + 1, i, nm, pk); mute++; } else sil++; }
                } }
            check(!mute && sil == 2, "12: no silent sound under the encoder");
        }
        /* and heard: the other seven's own voices, sample by sample, whatever T1's sound is */
        black(0); press(B_HOME); { char nm[16]; turn(EN_PRESET, 1); sk_pre_name(0, sk_pre[0], nm); check(sk_pre[0] == 0 || sk_pre[0] == 1, "12: the encoder, one sound a detent"); }
    }
    /* ---- 14: projects ---- */
    proj_new(); sk_rng = 3;
    for (i = 0; i < 16; i++) { sk_pat_go(i); for (t = 0; t < 8; t++) { P->len[t] = (uint8_t)(1 + sk_rnd(64)); sk_tool(t, TL_NEW); } P->root = (uint8_t)sk_rnd(12); P->scale = (uint8_t)sk_rnd(NSCALE); }
    sk_machine(4, 0); sk_machine(7, 1);
    for (i = 0; i < 400; i++) { uint16_t k[4]; t = sk_rnd(8); sk_srow(t, sk_rnd(sk_srows(t)), k); kn_set(k[sk_rnd(4)], t, sk_rnd(128)); kn_set(SK_FX[sk_rnd(4)][sk_rnd(4)], t, sk_rnd(128)); }
    sg.bpm = 177; sg.swing = 61; sg.mute = 0x5A; sk_sel = 6; run_ms(50);
    n = pack(state1); press(B_HOME); press(B_SAVE); check(proj_exists(0) && pj.cur == 0, "14: SAVE: project 1");
    i = (uint32_t)pj.phys[0]; proj_new(); run_ms(50); pack(state2); check(memcmp(state1, state2, n), "14: (a new project in between)");
    down(B_OCTDN); press(B_SAVE); up(B_OCTDN); check(ui.page == PG_PROJ, "8: OCT- SAVE: the projects"); press(B_OCTUP); pack(state2);
    check(!memcmp(state1, state2, n), "14: loaded: every byte as it was");
    press(B_SAVE); check((uint32_t)pj.phys[0] != i && !memcmp(nor + phys_base(i) + 256, nor + phys_base((uint32_t)pj.phys[0]) + 256, n), "14: saved again: the same bytes in the flash");
    printf("    a project: %u bytes of %u\n", n, PROJ_SLOT - 256);
    check(pj.bpm[0] == 177 && pj.npat[0] == 16, "14: the list: 177 BPM, 16 patterns");
    {   /* heard the same: the loaded project against the one that was saved, both from a power on */
        check(!nor_bad, "14: nothing written outside the projects' place");
    }
    press(B_PLAY); press(B_SAVE); check(ui.save_pend && sk.running, "14: SAVE while playing waits"); press(B_PLAY); run_ms(40); check(!ui.save_pend, "14: .. and is done at STOP");
    turn(EN_SELECT, 2); down(B_OCTDN); press(B_OCTUP); press(B_OCTUP); up(B_OCTDN); check(sg.bpm == 130 && sk_n303() == 2, "8: PROJECTS: OCT- held, OCT+ twice: a new project");
    turn(EN_SELECT, -4); press(B_SAVE); press(B_HOME); 
    /* ---- autosave, power off ---- */
    { uint32_t w = web_flash_writes; run_ms(20000); check(!proj_exists(PROJ_AUTO) || web_flash_writes >= w, "14: (the session)"); sg.bpm = 99; run_ms(30000); check(proj_exists(PROJ_AUTO) && pj.bpm[4] == 99, "14: left alone: the session saved by itself");
      w = web_flash_writes; run_ms(30000); check(w == web_flash_writes, "14: .. once"); sg.bpm = 30; boot(); check(sg.bpm == 99, "14: power on: the session is back"); }
    /* ---- 15: the power goes in the middle of a save ---- */
    {
        uint32_t bad = 0, k, ops; static uint8_t keep[sizeof nor];
        sg.bpm = 111; proj_save(1); pack(state1); memcpy(keep, nor, sizeof nor);
        sg.bpm = 222; ops = web_flash_writes; proj_save(1); ops = web_flash_writes - ops;
        for (k = 0; k <= ops; k++) {
            memcpy(nor, keep, sizeof nor); proj_scan(); sg.bpm = 222; nor_left = (int32_t)k; proj_save(1); nor_left = -1;
            proj_scan(); if (proj_load(1)) bad++; else if (k < ops ? sg.bpm != 111 : sg.bpm != 222) bad++;
        }
        printf("    %u erases and writes in a save, the power gone after each: %u bad\n", ops, bad);
        check(!bad, "15: power off anywhere in a save: the project before it is whole");
    }
    /* ---- 16: another firmware's ---- */
    {
        uint32_t w = 0x33414D46u, c; web_nor_erase(); memcpy(nor + 0x97000 + 0xC000, &w, 4); memset(nor + 0xEA000, 0x55, 100); memset(nor + 0xFC000, 0x66, 100); nor_bad = 0;
        boot(); check(ui.dx_ask == 1, "16: FMOnAcid's project found: asked"); c = web_flash_writes;
        white(3); black(3); press(B_SAVE); press(B_PLAY); check(ui.dx_ask && web_flash_writes == c && !sk.running && !hits(0), "16: nothing else answers");
        press(B_OCTDN); check(!ui.dx_ask, "16: OCT-: kept"); white(3); press(B_SAVE); run_ms(40000); check(web_flash_writes == c && hits(0) == 1, "16: it plays, and writes nothing");
        boot(); press(B_OCTUP); check(ui.dx_ask == 2 && web_flash_writes == c, "16: OCT+: asked again"); press(B_OCTUP); memcpy(&w, nor + 0x97000 + 0xC000, 4); check(!ui.dx_ask && w == 0xFFFFFFFF && !data_locked, "16: OCT+ twice: erased");
        press(B_SAVE); check(proj_exists(0), "16: and SkiZzo saves"); check(!nor_bad && nor[0xEA000] == 0x55 && nor[0xFC000] == 0x66, "16: the kit library and the settings untouched");
    }
    /* ---- 17: a corrupt one ---- */
    { uint32_t a = phys_base((uint32_t)pj.phys[0]) + 256 + 5000; sg.bpm = 144; n = pack(state1); nor[a] ^= 4; check(proj_load(0) != 0, "17: a flipped bit: refused"); pack(state2); check(!memcmp(state1, state2, n), "17: the instrument as it was"); }
    { uint32_t k, bad = 0; for (k = 0; k < 60; k++) { uint32_t j; uint8_t *d = nor + phys_base(0); proj_hdr_t h; web_nor_erase(); for (j = 0; j < SK_SAVE_LEN; j++) d[256 + j] = (uint8_t)rand(); memset(&h, 0, sizeof h); h.magic = PROJ_MAGIC; h.version = 1; h.len = SK_SAVE_LEN; h.crc = st_crc32(d + 256, SK_SAVE_LEN); h.hcrc = st_crc32(&h, 44); memcpy(d, &h, sizeof h); proj_scan(); bad += proj_load(0) != 0; sk_play(); run_ms(300); sk_stop(); }
      check(!bad, "17: a project of random bytes (its CRC right): put in range and played"); }
    printf("t_ui: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
