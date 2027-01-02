/* SkiZzo F2: every screen, as pictures. shots <dir>. Written by Claude (Anthropic) for Marko Brajkovic. */
#include "lib.h"
int main(int c, char **v)
{
    const char *d = c > 1 ? v[1] : ".";
    uint32_t t;
    web_nor_erase();
    web_boot();
    run_ms(100);
    shot(d, "00_splash");
    run_ms(1500);
    sk_rng = 77;
    for (t = 0; t < 8; t++) { black(t); black(8); }
    sg.mute = 64;
    black(0);
    run_ms(2000); shot(d, "01_grid");
    press(B_PLAY); run_ms(500); shot(d, "02_grid_play"); press(B_PLAY);
    kdown(WHITE_KEY[4]); turn(EN_K4, -20); shot(d, "03_grid_held"); kup(WHITE_KEY[4]);
    turn(EN_PRESET, 3); shot(d, "04_preset");
    black(4); run_ms(2000); shot(d, "05_line");
    kdown(WHITE_KEY[2]); turn(EN_PRESET, 2); shot(d, "06_line_held"); kup(WHITE_KEY[2]);
    press(B_REC); run_ms(2000); white(3); shot(d, "07_write"); press(B_REC);
    press(B_EDIT); shot(d, "08_sound303"); black(0); press(B_EDIT); shot(d, "09_soundlxr");
    black(1); shot(d, "10_soundsnare"); black(2); shot(d, "10b_soundhat"); black(6); shot(d, "10c_soundcym");
    press(B_GLO); shot(d, "11_mixer"); black(4); shot(d, "12_mixer303");
    press(B_FX); shot(d, "13_fx"); press(B_FX); press(B_FX); turn(EN_K1, 3); shot(d, "14_fxbus"); press(B_FX); shot(d, "15_master");
    press(B_PLAY); press(B_SEQ); white(2); run_ms(1500); shot(d, "16_pattern"); press(B_PLAY);
    press(B_SAVE); run_ms(50); shot(d, "17_saved");
    down(B_OCTDN); press(B_SAVE); up(B_OCTDN); run_ms(1500); shot(d, "18_projects");
    press(B_ARP); shot(d, "19_info");
    press(B_HOME); down(B_OCTDN); press(B_OCTUP); shot(d, "20_clear"); up(B_OCTDN);
    down(B_OCTDN); turn(EN_ALGO, -1); shot(d, "21_machine"); turn(EN_ALGO, 1); up(B_OCTDN);
    { uint32_t w = 0x33414D46u; memcpy(nor + 0x97000, &w, 4); boot(); shot(d, "22_others"); press(B_OCTUP); shot(d, "23_others2"); press(B_OCTDN); shot(d, "24_kept"); }
    return 0;
}
