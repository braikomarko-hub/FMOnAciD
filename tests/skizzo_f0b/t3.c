/* SkiZzo F0b, test 3: the 303 on each of the eight voices. t3 <voice> <prefix> [n]: an LXR sound on the voice (a factory
 * kit's, its LFO on), then the machine turned to 303, its mix knobs set, a line of notes, accents, slides and gate ends
 * with the knobs moving; voice, stereo mix and the 303 core's own y (with its events, for the model:
 * tools/fmonacid/check_acid303.py seq) go to files. Every voice must give voice 1's (Drum 2: FMOnAcid's place for it).
 * m instead of n: for the model: from the machine's start, the base note first, one wave, the last second silent.
 * Then the machine back to LXR: every parameter as it was. n: the control, one knob a step off.
 * Written by Claude (Anthropic) for Marko Brajkovic. */
#define A3_TAP
#include <unistd.h>
#include "host.h"
static FILE *fev, *fy;
static uint32_t now, tapv;
static void a3_tap_ev(uint32_t vi, uint32_t ev, int32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    if (vi == tapv)
        fprintf(fev, "%u %u %d %u %u %u\n", now, ev, a, b, c, d);
}
static void a3_tap_y(uint32_t vi, const int32_t *y)
{
    if (vi == tapv)
        fwrite(y, 4, BLOCK, fy);
}
static void setp(uint32_t vi, uint32_t i, uint32_t v)
{
    uint32_t p = a3_pp(i, SK_SLOT[vi]);
    if (SK_BANK(vi))
        sk_par_set_b(p, v);
    else
        par_set(p, v);
}
int main(int argc, char **argv)
{
    /* vol pan drive decim bits shape tilt ins insa insb insc fx rev dly out | then the LXR's alone: must not be heard */
    static const uint8_t V[A3_NPOST] = {101, 30, 44, 120, 3, 2, 80, 2, 70, 50, 40, 60, 50, 45, 0,
                                        90, 90, 90, 1, 1, 90, 1, 0, 1};
    int16_t ml[BLOCK], mr[BLOCK];
    static uint8_t was[2][NPAR];
    uint32_t vi = (uint32_t)atoi(argv[1]), b, i, neg = argc > 3 && argv[3][0] == 'n', mod = argc > 3 && argv[3][0] == 'm', nb = FS * 8u / BLOCK, t0 = 0;
    char fn[64];
    FILE *fc, *fm;
#define OPEN(x) (snprintf(fn, sizeof fn, "%s_" x, argv[2]), fopen(fn, "wb"))
    fc = OPEN("cap.bin"); fm = OPEN("mix.bin"); fev = OPEN("ev.txt"); fy = OPEN("y.raw");
    tapv = vi;
    eng_init();
    kit_factory_load(3);
    sk_b_take(0);
    sk_b_take(5);
    for (b = 0; b < 4; b++)
        eng_block(ml, mr);
    for (i = 0; i < 6u; i++) {                       /* (nobody else's LFO, velocity: as the kit's other voices differ) */
        par_set(PAR_AMOUNT_LFO1 + i, 0); par_set(PAR_L2AMT1 + i, 0); par_set(PAR_VELO_MOD_AMT_1 + i, 0);
    }
    sk_par_set_b(PAR_AMOUNT_LFO1, 0); sk_par_set_b(PAR_AMOUNT_LFO1 + 5, 0);
    sk_par_set_b(PAR_L2AMT1, 0); sk_par_set_b(PAR_L2AMT1 + 5, 0);
    sk_par_set_b(PAR_VELO_MOD_AMT_1, 0); sk_par_set_b(PAR_VELO_MOD_AMT_1 + 5, 0);
    par_set(PAR_FX_TYPE, FX_PHASER); par_set(PAR_DLY_LEVEL, 100u); par_set(PAR_REV_LEVEL, 100u);
    memcpy(was, par_bk, sizeof was);
    a3_machine(vi, 1);
    for (i = 0; i < A3_NPOST; i++)
        setp(vi, i, V[i]);
    for (i = A3_NHEARD; i < A3_NPOST; i++)           /* (the LXR's alone: turned now, they wait for the LXR's return) */
        was[SK_BANK(vi)][a3_pp(i, SK_SLOT[vi])] = V[i];
    memset(sk_trk_v, (int)vi, 8);
    vc[vi].vol_s = vc[vi].dks = 0;                   /* (the smoothers rest up to 99 steps short of the knob, on the side
                                                      * they came from: every voice's from the same) */
    for (b = 0; b < 700; b++, now += BLOCK)
        eng_block(ml, mr);
    if (mod)
        t0 = now;
    else
        rewind(fev), rewind(fy);
    if (!mod && (ftruncate(fileno(fev), 0) || ftruncate(fileno(fy), 0)))
        return 2;
    for (b = 0; b < nb; b++) {
        uint32_t k = b / 41u;
        now = t0 + b * BLOCK;
        if (b % 97u == 50u) a3_kn[vi][A3K_CUT] = (uint8_t)((k * 29u + neg) % 128u);
        if (b % 131u == 60u) a3_kn[vi][A3K_RES] = (uint8_t)(k * 17u % 128u);
        if (!mod && b % 211u == 70u) a3_kn[vi][A3K_WAVE] ^= 1u;
        if (b % 53u == 20u) {                        /* (the GATE knob of another voice, turned: no business of this one) */
            uint32_t o = (vi + 1u + b / 53u % 5u) % 6u;
            if (o != vi) par_set(PAR_GATE1 + o, 0);
        }
        switch (b % 41u) {
        case 3: if (mod && b + FS * 2u / BLOCK > nb) break; a3_owned[vi] = 1; a3_accent[vi] = k % 3u == 1u; sk_trigger(0, 100, mod && !k ? 60u : 48u + k * 7u % 25u); break;
        case 17: if (k & 1u && !(mod && b + FS * 2u / BLOCK > nb + 14u)) voice_legato(0, 50u + k * 5u % 20u); break;
        case 29: voice_hold(0, 0); break;
        }
        eng_block(ml, mr);
        fwrite(capbuf_[vi], 1, sizeof capbuf_[0], fc);
        fwrite(ml, 1, sizeof ml, fm); fwrite(mr, 1, sizeof mr, fm);
    }
    a3_machine(vi, 0);
    if (memcmp(was, par_bk, sizeof was)) {
        printf("FAIL: voice %u: the LXR's parameters not as they were\n", vi);
        return 1;
    }
    return 0;
}
