/* SkiZzo F0b, test 7: what the review of F0b found, each by itself. Written by Claude (Anthropic) for Marko Brajkovic. */
#include "host.h"
static int16_t ml[BLOCK], mr[BLOCK];
static int bad;
static void ok(int c, const char *s) { printf("%s: test 7: %s\n", c ? "ok" : "FAIL", s); bad |= !c; }
static void run(uint32_t n) { while (n--) eng_block(ml, mr); }
static int32_t level(uint32_t v)
{
    int32_t s = 0; uint32_t i;
    for (i = 0; i < BLOCK; i++) s += iabs(capbuf_[v][i]);
    return s;
}
int main(void)
{
    uint32_t i, j;
    int32_t a, b;
    eng_init();
    run(4);
    {                                                /* a lock on the open hat's track leaves the closed hat alone */
        uint16_t c[1] = {(uint16_t)par_to_autodest(PAR_FILTER_FREQ_6)}; uint8_t v[1] = {127};
        uint32_t f5 = vc[5].flt.fval;
        auto_step(2, 1, c, v);
        ok(vc[5].flt.fval == f5, "a lock on T3 does not move T4's voice");
    }
    {                                                /* a new project: bank B the init kit's, whatever it was */
        uint8_t k[KIT_LEN];
        kit_init_values(k);
        a3_machine(7, 1); a3_machine(6, 1);
        for (i = 0; i < 6u; i++) { sk_par_set_b(PAR_VOL1 + i, 3); sk_par_set_b(PAR_AMOUNT_LFO1 + i, 99); }
        a3_defaults(); kit_load_ram(0); run(3);
        for (i = j = 0; i < KIT_LEN; i++) j += par_bk[1][kit_par(i)] != k[i];
        ok(!j && !a3_any(), "a new project puts the new voices' knobs back");
    }
    for (i = 0; i < 2u; i++) {                       /* a held 303 note lives through a refresh of every knob */
        uint32_t t = i ? 7u : 4u, v = TRK_V(t);
        a3_machine(v, 1); run(3);
        a3_owned[v] = 1; voice_trigger(t, 100, 48); run(20);
        snd_post_all(); sk_all_b = 1; run(40);
        ok(level(v) > 1000, i ? "a 303 note on voice 7 held through a refresh" : "a 303 note on Drum 2 held through a refresh");
        voice_hold(t, 0); a3_machine(v, 0); run(3);
    }
    for (j = 0; j < 2u; j++) {                       /* the kick ducks the fourth drum (source 1), not itself (8) */
        eng_init();
        sk_par_set_b(PAR_XSRC1, j ? 8 : 1); sk_par_set_b(PAR_XMODE1, XM_DUCK); sk_par_set_b(PAR_XAMT1, 127);
        par_set(PAR_VOL1, 0);                        /* (the kick itself not heard in the sum below) */
        run(3);
        for (i = 0; i < 2u; i++) {
            int32_t s = 0; uint32_t n, q;
            voice_trigger(7, 127, SEQ_DEFAULT_NOTE);
            for (n = 0; n < 40u; n++) { run(1); for (q = 0; q < BLOCK; q++) s += iabs(ml[q]); }
            run(700);
            if (i) b = s; else a = s;
            vc[0].xsrc = 0;
            par_set(PAR_VOL1, 127); par_set(PAR_AUDIO_OUT1, R_ST1); par_set(PAR_PAN1, 127); run(200);
            if (!i) voice_trigger(0, 127, SEQ_DEFAULT_NOTE);   /* (right side; the sum is the left) */
        }
        if (!j) ok(b < a * 9 / 10, "the kick ducks T8 (source 1)");
        else ok(b > a * 9 / 10, "source 8, itself: no ducking");
    }
    return bad;
}
