/* SkiZzo F2, the sequencer: PLAN.md 1, 2, 4, 5, 6, 7. Written by Claude (Anthropic) for Marko Brajkovic. */
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define A3_TAP
#include "lib.h"
static int32_t blk[BLOCK * 2];
static uint32_t r_ = 1;
static uint32_t rnd(uint32_t n) { r_ ^= r_ << 13; r_ ^= r_ >> 17; r_ ^= r_ << 5; return r_ % n; }
static void blocks(uint32_t n) { while (n--) { engine_block(blk); tap_now += BLOCK; } }
static unsigned long step_at(uint32_t k, uint32_t sw)   /* the sample of the block where 16th k must be heard: its tick's time, up to the block */
{
    uint64_t tk = (uint64_t)(k / 2u) * 48u + ((k & 1u) ? 24u + (sw - 50u) * 48u / 100u : 0u);
    uint64_t q = tk * sk.tick_q16;                       /* (tick n at n x tick_q16; the first at once) */
    return (unsigned long)((q + (BLOCK << 16) - 1) / (BLOCK << 16) * BLOCK);
}
static int a3_open[8];                               /* each 303's gate, from what its voice is told */
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d)
{ (void)a; (void)b; (void)c; (void)d; if (ev == 0u) a3_open[vi] = 1; if (ev == 2u) a3_open[vi] = 0; }
static void a3_tap_y(uint32_t vi, const int32_t *y) { (void)vi; (void)y; }
static uint32_t open303(void) { uint32_t i, n = 0; for (i = 0; i < 8; i++) n += a3_on[i] && a3_open[i]; return n; }
static void clean(void) { proj_new(); tap_n = 0; blocks(4); }
static int play_check(uint32_t steps, uint32_t sw, const char *what)   /* every hit = a written step, at its time; none missing */
{
    uint32_t k, t, n = 0, bad = 0;
    unsigned long t0 = tap_now;
    uint8_t *seen;
    tap_n = 0;
    sk_play();
    blocks((uint32_t)(((uint64_t)steps * 24u * sk.tick_q16 >> 16) / BLOCK) + 2u);
    seen = calloc(tap_n + 1, 1);
    for (k = 0; k < steps; k++)
        for (t = 0; t < NTRACK; t++) {
            uint32_t L = P->len[t], s = k % L, i, hit = 0;
            unsigned long at = t0 + step_at(k, sw);
            for (i = 0; i < tap_n; i++)
                if (!seen[i] && tap[i].t == t && tap[i].at == at) { hit = 1; seen[i] = 1; break; }
            if (hit != ((P->v[t][s] >> 7) & !((sg.mute >> t) & 1u)) || (hit && (tap[i].s != s || tap[i].v != P->v[t][s] || tap[i].n != P->n[t][s])))
                bad++;
            n += hit;
        }
    for (k = 0; k < tap_n; k++)                          /* (past the last step asked: not judged) */
        if (!seen[k] && tap[k].at < t0 + step_at(steps, sw))
            bad++;
    sk_stop();
    blocks(4);
    printf("    %s: %u hits, %u wrong\n", what, n, bad);
    free(seen);
    return !bad && n > 0;
}
static void fill(void)
{
    uint32_t t, s;
    for (t = 0; t < 8; t++)
        for (s = 0; s < 64; s++) {
            P->v[t][s] = (uint8_t)((rnd(100) < 55 ? 128 : 0) | (1 + rnd(127)));
            P->n[t][s] = (uint8_t)(48 + rnd(24) | (rnd(4) ? 0 : 128));
        }
}
int main(void)
{
    static const uint8_t LN[4] = {1, 16, 17, 64};
    uint32_t i, t, s;
    char b[80];
    web_nor_erase();
    boot();
    for (i = 0; i < 4; i++) {
        clean(); fill();
        for (t = 0; t < 8; t++) P->len[t] = LN[i];
        snprintf(b, sizeof b, "1: length %u, 300 steps", LN[i]);
        check(play_check(300, 50, b), b);
    }
    clean(); fill();
    for (t = 0; t < 8; t++) P->len[t] = (uint8_t)(3 + 7 * t);
    check(play_check(400, 50, "mixed"), "1: eight lengths at once (3, 10, 17 .. 52), 400 steps");
    for (i = 30; i <= 300; i += 45) {
        sg.bpm = (uint16_t)i; sk_tempo_new = 1; blocks(1);
        snprintf(b, sizeof b, "1: at %u BPM", i);
        check(play_check(120, 50, b), b);
    }
    for (i = 50; i <= 80; i += 6) {
        clean(); fill(); sg.swing = (uint8_t)i;
        snprintf(b, sizeof b, "2: swing %u %%", i);
        check(play_check(200, i, b), b);
    }
    {   /* the swing turned at random while it plays: each step once, in order */
        uint32_t bad = 0, want = 0;
        clean();
        for (s = 0; s < 64; s++) P->v[0][s] = 228;
        P->len[0] = 64;
        tap_n = 0; sk_play();
        for (i = 0; i < 20000; i++) { if (!rnd(7)) sg.swing = (uint8_t)(50 + rnd(31)); blocks(1); }
        for (i = 0; i < tap_n; i++, want = (want + 1) & 63) bad += tap[i].s != want;
        printf("    %lu steps, %u out of order\n", tap_n, bad);
        check(!bad && tap_n > 240, "2: swing turned while playing: no step lost or doubled");
        sk_stop();
    }
    {   /* 4: STOP at any moment: gates closed, silence after */
        uint32_t bad = 0, g = 0;
        for (i = 0; i < 60; i++) {
            clean(); fill(); sk_play(); blocks(200 + rnd(900)); sk_stop();
            blocks(1);
            for (t = 0; t < 8; t++) g += sk.glen[t] || sk.hear_left[t];
            g += open303();                              /* (the 303s' own gates, not the sequencer's counters) */
            g += sk.tie != 0;
            par_bk[0][PAR_REV_LEVEL] = 0; par_bk[0][PAR_DLY_LEVEL] = 0; snd_post_all();
            blocks(FS * 12 / BLOCK);                     /* (the longest LXR decay is its own) */
            if (quiet_blocks < 200) bad++;
        }
        printf("    60 stops: %u gates left open, %u not silent 12 s later\n", g, bad);
        check(!g && !bad, "4: STOP: nothing hangs");
    }
    {   /* 5: the next pattern waits for the longest track */
        clean();
        for (s = 0; s < 64; s++) { sk_pat[0].v[0][s] = 228; sk_pat[3].v[1][s] = 228; }
        sk_pat[0].len[0] = 24;
        tap_n = 0; sk_play(); blocks(300); sk_pat_go(3); blocks(6000);
        for (i = 0; i < tap_n && tap[i].t == 0; i++) ;
        check(i == 24 && tap[i].t == 1 && tap[i].s == 0 && sk.pat == 3, "5: pattern 4, asked at once, starts after 24 steps, from its first");
        sk_stop();
        tap_n = 0; sk_pat_go(0); sk_play(); blocks(300); sk_pat_go(5); sk_pat_go(0); blocks(6000);
        check(sk.pat == 0 && sk.next == 255, "5: the playing one pressed again: the change taken back");
        sk_stop();
    }
    {   /* 6: a mute takes its track away and nothing else */
        int16_t (*cap)[4000][2] = mmap(0, 2 * sizeof *cap, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); uint32_t m; int same = 1;
        for (m = 0; m < 2; m++) {
            if (fork()) { wait(0); continue; }          /* (each from the same state) */
            r_ = 99; clean(); fill();
            sg.mute = m ? 4 : 0;
            if (!m) for (s = 0; s < 64; s++) P->v[2][s] &= 127;
            tap_n = 0; sk_play();
            for (i = 0; i < 4000; i++) { blocks(1); cap[m][i][0] = (int16_t)(blk[7] >> 2); cap[m][i][1] = (int16_t)(blk[40] >> 2); }
            _exit(0);
        }
        same = !memcmp(cap[0], cap[1], sizeof cap[0]);
        for (i = m = 0; i < 4000; i++) m += cap[0][i][0] != 0;
        same = same && m > 3000;
        r_ = 99; clean(); fill(); sg.mute = 4;
        check(same, "6: T3 muted sounds the same as T3 empty");
        check(play_check(64, 50, "muted"), "6: the others play their steps");
    }
    {   /* 7: MIDI clock */
        uint32_t clk = 0, c;
        clean(); sg.bpm = SK_BPM_EXT; blocks(2);
        for (s = 0; s < 16; s++) P->v[0][s] = 228;
        tap_n = 0;
        check(sk.ext && !sk.running, "7: the tempo knob at MIDI");
        midi_enqueue(0xF | 0xFA << 8, 1); blocks(3);
        check(sk.running && !tap_n, "7: start waits for the first clock");
        for (c = 0; c < 24 * 8; c++) {                   /* 8 quarters at 125 BPM: 20 ms a clock, jittered */
            midi_enqueue(0xF | 0xF8 << 8, 1);
            for (clk += FS / 50; clk >= BLOCK; clk -= BLOCK) blocks(1);
            if (!(c % 5)) blocks(1);
        }
        printf("    %lu steps in %u clocks; tempo read %u.%u\n", tap_n, c, sk.ext_x10 / 10, sk.ext_x10 % 10);
        check(sk.ext_x10 > 1225 && sk.ext_x10 < 1240, "7: the tempo read within 1 % of the 123.2 sent");
        check(tap_n == 32, "7: 192 clocks are 32 steps");
        {   int inorder = 1; for (i = 0; i < tap_n; i++) inorder &= tap[i].s == i % 16; check(inorder, "7: in order"); }
        midi_enqueue(0xF | 0xFC << 8, 1); blocks(2);
        check(!sk.running, "7: stop");
        tap_n = 0; midi_enqueue(0xF | 0xFB << 8, 1); midi_enqueue(0xF | 0xF8 << 8, 1); blocks(2);
        check(sk.running && tap_n == 1 && tap[0].s == 0, "7: continue starts it again");
        midi_enqueue(0xF | 0xFC << 8, 1); blocks(2);
        sg.bpm = 120; blocks(2);
        mo_w = mo_r = 0; usb.config = 1;
        {   uint32_t n = 0, first; sk_play(); blocks(1); first = midi_out_q[0];
            for (i = 0; i < FS * 2 / BLOCK; i++) { blocks(1); while (mo_r != mo_w) { n += (midi_out_q[mo_r % MQ] >> 8 & 255) == 0xF8; mo_r++; } }
            sk_stop(); printf("    clocks sent in 2 s at 120: %u\n", n);
            check((first >> 8 & 255) == 0xFA && n >= 96 && n <= 97, "7: out: start, then 48 clocks a second"); }
        midi_enqueue(0x9 | 0x94 << 8 | 40u << 16 | 100u << 24, 1); blocks(3);
        check(sk.mkey[4] == 41, "7: a note on channel 5 plays T5");
        c = trig_count[4];
        midi_enqueue(0x9 | 0x94 << 8 | 30u << 16 | 100u << 24, 1); blocks(2);
        midi_enqueue(0x8 | 0x84 << 8 | 30u << 16, 1); blocks(2);
        check(trig_count[4] == c + 1 && !sk.mkey[4], "7: a note below the 303's range: played at its lowest, and let go");
    }
    {   /* the review's: gates at a start, a lost clock, the swing after an odd pattern, TEMPO left, PUMP */
        clean(); sk_hear(4, 57, 100); blocks(3); i = open303(); memset(P->v, 0, sizeof P->v); sk_play(); blocks(2);
        check(i == 1 && !open303(), "4: PLAY over a note heard while stopped: its gate closed");
        sk_stop(); sg.bpm = SK_BPM_EXT; blocks(2); P->v[4][0] = 228; P->n[4][0] = 57 | 128;
        midi_enqueue(0xF | 0xFA << 8, 1); midi_enqueue(0xF | 0xF8 << 8, 1); blocks(3); i = open303(); blocks(FS * 11 / 10 / BLOCK);
        check(i == 1 && !open303() && sk.running, "7: the clock lost in a slide: the gate closed after a second");
        sk_stop(); P->v[4][0] = 228; P->n[4][0] = 57; midi_enqueue(0xF | 0xFA << 8, 1); midi_enqueue(0xF | 0xF8 << 8, 1); blocks(3); i = open303(); blocks(FS * 11 / 10 / BLOCK);
        check(i == 1 && !open303(), "7: .. and in a plain note"); sk_stop();
        sg.bpm = 120; blocks(2); midi_enqueue(9 | 0x94 << 8 | 60u << 16 | 90u << 24, 1); blocks(2); i = sk.mkey[4]; sk_play(); check(i && !sk.mkey[4] && !open303(), "7: PLAY lets a held MIDI key go"); sk_stop();
        clean();
        for (i = 50; i <= 80; i += 10) {
            uint32_t k, bad = 0, d1, d2; double tk;
            clean(); sg.swing = (uint8_t)i; tk = sk.tick_q16 / 65536.0;
            for (s = 0; s < 64; s++) sk_pat[0].v[0][s] = sk_pat[1].v[0][s] = 228;
            for (t = 0; t < 8; t++) sk_pat[0].len[t] = 15; sk_pat[0].len[0] = 17;
            tap_n = 0; sk_play(); blocks(400); sk_pat_go(1); while (sk.pat == 0) blocks(1); blocks(3000);
            for (k = 17; k + 2 < tap_n; k += 2) { d1 = tap[k + 1].at - tap[k].at; d2 = tap[k + 2].at - tap[k + 1].at;
                bad += d1 + 130 < (24 + (i - 50) * 48 / 100) * tk || d2 > (24 - (i - 50) * 48 / 100) * tk + 130; }
            bad += tap[17].at - tap[16].at > 24 * tk + 130 || tap[17].at - tap[16].at + 130 < 24 * tk;
            sprintf(b, "2: swing %u %% kept after a pattern of 17 steps", i); check(!bad && tap_n > 25, b); sk_stop();
        }
        clean(); sk_play(); blocks(10); for (i = 0; i < 300; i++) kn_turn(KX(X_TEMPO), 0, -1, 4); blocks(5);
        check(sk.running && sg.bpm == 30, "8: TEMPO all the way left while playing: 30, still playing"); sk_stop(); kn_turn(KX(X_TEMPO), 0, -1, 1); check(sg.bpm == SK_BPM_EXT, "8: .. stopped: MIDI");
        clean(); for (s = 0; s < 16; s += 4) P->v[0][s] = 228; sg.pump = 127; sk_play(); blocks(3); i = pump_g1; blocks((uint32_t)(50 * (sk.tick_q16 >> 16) / BLOCK)); 
        check(i < 200 && pump_g1 > 32700, "PUMP 127: the kick takes the others down, back after an 8th"); sg.pump = 0; blocks(100); check(pump_g1 == 32768, "PUMP 0: nothing"); sk_stop();
    }
    printf("t_seq: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
