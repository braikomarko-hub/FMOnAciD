/* SkiZzo F0b, test 1: tests/skizzo_f0's script (the six voices of FMOnAcid 0.3.1, one a 303, the effects) on the
 * engine as it is now, SKIZZO 0 or 1 (the tracks as FMOnAcid numbers them; voices 6 and 7 silent): the same files as
 * the reference's. */
#include "host.h"
#define capbuf script_capbuf
#include "../skizzo_f0/script.h"
int main(void)
{
    int16_t ml[BLOCK], mr[BLOCK];
    uint32_t b;
    fcap = fopen("cut_cap.bin", "wb"); fmix = fopen("cut_mix.bin", "wb");
    eng_init();
#if SKIZZO
    {                                                /* (FMOnAcid's tracks: D1 D2 D3 SN CY CH OH on one hi-hat) */
        static const uint8_t V[8] = {0, 1, 2, 3, 4, 5, 5, 7}, O[8] = {0, 0, 0, 0, 0, 0, 1, 0};
        memcpy(sk_trk_v, V, 8); memcpy(sk_trk_open, O, 8);
    }
#endif
    script_setup();
    for (b = 0; b < NBLK; b++) {
        script_hits(b);
        host_stems_on = 1; host_stem_w = 0;
        eng_block(ml, mr);
        fwrite(capbuf_, 1, 6 * sizeof capbuf_[0], fcap);
        fwrite(host_stems, sizeof host_stems[0], BLOCK, fmix);
    }
    fclose(fcap); fclose(fmix);
    return 0;
}
