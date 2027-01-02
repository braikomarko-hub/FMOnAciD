/* SkiZzo F2's tests: the simulated panel's hands and eyes. Written by Claude (Anthropic) for Marko Brajkovic. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define SKIZZO 1
#define NTAP 400000
static struct { unsigned long at; unsigned char t, s, v, n; } tap[NTAP];
static unsigned long tap_n, tap_now;
#define SK_TAP(T, S, V, N) do { if (tap_n < NTAP) { tap[tap_n].at = tap_now; tap[tap_n].t = (unsigned char)(T); \
    tap[tap_n].s = (unsigned char)(S); tap[tap_n].v = (unsigned char)(V); tap[tap_n++].n = (unsigned char)(N); } } while (0)
#include "panel.h"
static int fails, oks;
static uint32_t btns, keys;
static int16_t last_pk;
static clock_t slowest;                          /* the longest pass of the main loop (a simulated millisecond), CPU time */
static void run_ms(uint32_t ms)
{
    while (ms--) {
        clock_t a = clock();
        web_ms();
        ring_r = ring_w;
        a = clock() - a;
        slowest = a > slowest ? a : slowest;
    }
}
static void down(uint32_t b) { btns |= 1u << b; web_buttons(btns); run_ms(20); }
static void up(uint32_t b) { btns &= ~(1u << b); web_buttons(btns); run_ms(20); }
static void press(uint32_t b) { down(b); up(b); }
static void kdown(uint32_t k) { keys |= 1u << k; web_keys(keys); run_ms(20); }
static void kup(uint32_t k) { keys &= ~(1u << k); web_keys(keys); run_ms(20); }
static void white(uint32_t w) { kdown(WHITE_KEY[w]); kup(WHITE_KEY[w]); }
static void black(uint32_t b) { kdown(BLACK_KEY[b]); kup(BLACK_KEY[b]); }
static void turn(uint32_t r, int32_t n) { int32_t i; for (i = 0; i < (n < 0 ? -n : n); i++) { web_enc(r, n < 0 ? -1 : 1); run_ms(60); } }
static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    ok ? oks++ : fails++;
}
static void boot(void)                           /* the power on: everything in the RAM that matters is set by it */
{
    web_booted = 0;
    sk_up = 0;
    memset(&pj, 0, sizeof pj);
    memset(&ui, 0, sizeof ui);
    memset(&sk, 0, sizeof sk);
    memset(rsig, 0, sizeof rsig);
    d_page = 255;
    data_locked = 0;
    fx_found = 0;
    btns = keys = 0;
    web_buttons(0);
    web_keys(0);
    web_boot();
    run_ms(1300);
}
static void shot(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    uint32_t i;
    run_ms(80);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t px = (uint16_t)((web_fb[i] >> 8) | (web_fb[i] << 8));
        uint8_t rgb[3] = {(uint8_t)((px >> 11) * 255 / 31), (uint8_t)(((px >> 5) & 63) * 255 / 63), (uint8_t)((px & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
#define P (&sk_pat[sk.pat])
