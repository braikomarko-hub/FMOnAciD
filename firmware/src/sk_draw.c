/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the screens. Each is a few regions; a region is drawn when what it shows has changed (its signature).
 * The header 0 .. 22, the body 24 .. 180, the four knobs' cards 182 .. 239. The 303's roll follows FMOnAcid's
 * (its idea is ACID-1's: Seppo L., GPL-3.0-only). Code written by Claude (Anthropic) for Marko Brajkovic. */
#define C_NOTE RGB(255, 176, 48)
#define C_ACC RGB(255, 84, 40)
#define C_SLD RGB(64, 208, 232)
#define C_OFF RGB(80, 80, 86)
#define BODY_Y 24
#define BODY_H 157
#define NREG 40u
static uint32_t rsig[NREG];
static uint8_t d_page = 255;
static const char *const TN[NTRACK] = {"BD", "SN", "OH", "CH", "P1", "P2", "CY", "P3"};
static const char *tname(uint32_t t) { return sk_a3(t) ? "303" : TN[t]; }

static uint32_t sg_add(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u ^ (h >> 15); }
static uint32_t sg_str(uint32_t h, const char *s)
{
    while (*s)
        h = sg_add(h, (uint8_t)*s++);
    return sg_add(h, 1);
}
static int region(uint32_t i, uint32_t s)            /* 1: draw it */
{
    s |= 1u;
    if (rsig[i] == s)
        return 0;
    rsig[i] = s;
    return 1;
}
static uint32_t bar16(uint32_t v, uint32_t mn, uint32_t mx, uint32_t w) { return mx > mn ? (v - mn) * w / (mx - mn) : 0u; }

/* ------------------------------------------------------------- header --- */
static void draw_header(void)
{
    static const char *const PN[7] = {"", "SOUND", "MIXER", "FX", "PATTERN", "PROJECTS", "INFO"};
    char a[12], pg[32], r[16];
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t t = sk_sel, h, i, nb = (sk_len(p, t) + 15u) / 16u, msg = 0, wr = ui_wr(), bars = ui.page == PG_HOME, rec = wr;
    put_str(a, "T", sizeof a);
    put_int(a + 1, (int32_t)t + 1);
    put_str(a + 2, " ", 3);
    put_str(a + 3, tname(t), sizeof a - 3u);
    if (ui.clear_ask) {
        put_str(pg, "CLEAR IT?   OCT+ = YES", sizeof pg);
        msg = 2;
    } else if (ui.new_ask) {
        put_str(pg, "NEW PROJECT?  OCT+ = YES", sizeof pg);
        msg = 2;
    } else if (ui.over_ask) {
        put_str(pg, "WRITE OVER IT?  SAVE = YES", sizeof pg);
        msg = 2;
    } else if (ui.load_ask) {
        put_str(pg, "NOT SAVED!  OCT+ = LOAD", sizeof pg);
        msg = 2;
    } else if (ui.pick) {
        put_str(pg, ui.pick == 2u ? "MACHINE:  303" : "MACHINE:  LXR", sizeof pg);
        msg = 1;
    } else if (ui.copy) {
        put_str(pg, ui.copy_src ? "COPY TO: A BLACK KEY" : "COPY: A BLACK KEY, 1-8", sizeof pg);
        msg = 1;
    } else if (ui.msg_len && fm1_ms - ui.msg_ms < ui.msg_len) {
        put_str(pg, ui.msg, sizeof pg);
        msg = 1;
    } else if (ui.pre_show && sk_pre[t] < sk_pre_n(t)) {
        sk_pre_name(t, sk_pre[t], pg);
        if (sk_ed[t])
            put_str(pg + str_len(pg), ", YOURS", 8);
        msg = 1;
    } else if (ui.page == PG_HOME) {
        put_str(pg, wr ? "WRITE" : sk_a3(t) ? "LINE" : "GRID", sizeof pg);
    } else {
        put_str(pg, PN[ui.page], sizeof pg);
        if (ui.page == PG_SOUND || ui.page == PG_FX) {
            put_str(pg + str_len(pg), " ", 2);
            put_int(pg + str_len(pg), (int32_t)(ui.page == PG_SOUND ? ui.row : ui.fxrow) + 1);
            put_str(pg + str_len(pg), "/", 2);
            put_int(pg + str_len(pg), (int32_t)ui_rows());
        }
    }
    r[0] = 'P';
    r[1] = (char)('0' + (sk.pat + 1u) / 10u);
    r[2] = (char)('0' + (sk.pat + 1u) % 10u);
    put_str(r + 3, "  ", 3);
    if (sk.ext)
        put_str(r + 5, "MIDI", 8);
    else
        put_int(r + 5, sg.bpm);
    h = sg_str(sg_str(sg_str(7, a), pg), r);
    h = sg_add(h, msg | (bars ? ui.bar + 1u : 0u) << 4 | nb << 8 | rec << 12 |
                  (bars && sk.running && sk.play[t] != 255u ? sk.play[t] / 16u + 1u : 0u) << 16);
    if (!region(0, h))
        return;
    cv_begin(240, 23, T_BG);
    cv_rrect(2, 2, 62, 19, 4, rec ? T_REC : T_SEL, T_BG);
    cv_text_on(6, 4, &AF_M, a, T_INK, rec ? T_REC : T_SEL);
    if (msg) {
        cv_text(70, 6, &AF_S, pg, msg == 2u ? T_REC : T_ACCENT);
    } else {
        cv_text(70, 6, &AF_S, pg, T_MID);
        cv_text_r(236, 6, &AF_S, r, T_TEXT, T_BG);
        for (i = 0; i < 4u && bars; i++) {
            int play = sk.running && sk.play[t] != 255u && sk.play[t] / 16u == i;
            cv_rect(122 + (int32_t)i * 10, 8, 8, 8, i == ui.bar ? T_ACCENT : i < nb ? (play ? T_TEXT : T_MID) : T_LINE);
        }
    }
    cv_blit(0, 0);
}

/* -------------------------------------------------------------- cards --- */
static void draw_cards(void)
{
    uint16_t kn[4];
    uint32_t i;
    ui_knobs(kn);
    for (i = 0; i < 4u; i++) {
        uint32_t c = kn[i], v = kn_get(c, sk_sel), mn = kn_min(c), mx = kn_max(c), dead = (uint32_t)kn_dead(c);
        int hot = ui.hot == i + 1u;
        const char *nm = kn_name(c, sk_sel);
        char b[20];
        uint32_t h;
        kn_fmt(b, c, sk_sel, sizeof b);
        if (dead)
            b[0] = 0;
        h = sg_add(sg_str(sg_str(11, nm), b), v | (uint32_t)hot << 16 | dead << 17 | (uint32_t)(c == KX(X_SVEL)) << 18);
        if (!region(1u + i, h))
            continue;
        cv_begin(60, 58, T_BG);
        cv_rrect(1, 2, 57, 54, 5, T_SURF, T_BG);
        if (c != KN_NONE) {
            uint16_t nc = hot || c == KX(X_SVEL) ? T_ACCENT : T_MID;
            cv_text_on(5, 6, &AF_S, nm, dead ? T_DIM : nc, T_SURF);
            if (!dead) {
                cv_text_on(5, 22, text_w(&AF_M, b) <= 52 ? &AF_M : &AF_S, b, T_TEXT, T_SURF);
                cv_rect(5, 47, 48, 3, T_LINE);
                cv_rect(5, 47, (int32_t)bar16(v, mn, mx, 48), 3, hot ? T_ACCENT : T_THEME);
            }
        }
        cv_blit(i * 60u, 182);
    }
}

/* ------------------------------------------------- the grid, 8 tracks --- */
static void draw_grid(void)
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t t, s;
    for (t = 0; t < NTRACK; t++) {
        uint32_t L = sk_len(p, t), a3 = sk_a3(t), mute = (sg.mute >> t) & 1u, sel = t == sk_sel, play = 255, h, b0 = ui.bar * 16u;
        uint16_t bg = sel ? T_TINT : T_BG;
        char lb[4];
        if (sk.running && sk.play[t] != 255u && sk.play[t] / 16u == ui.bar)
            play = sk.play[t] & 15u;
        h = sg_add(21, t | L << 4 | a3 << 12 | mute << 13 | sel << 14 | play << 16 | ui.bar << 24);
        for (s = 0; s < 16u; s++)
            h = sg_add(h, p->v[t][b0 + s] | (uint32_t)(p->n[t][b0 + s] & SK_SLD) << 8);
        h = sg_add(h, sel && ui.held >= 0 ? (uint32_t)ui.held + 1u : 0u);
        if (!region(5u + t, h))
            continue;
        cv_begin(240, 19, T_BG);
        if (sel)
            cv_rrect(0, 0, 240, 18, 3, T_TINT, T_BG);
        put_int(lb, (int32_t)t + 1);
        cv_text_on(3, 1, &AF_S, mute ? "M" : lb, mute ? T_REC : sel ? T_ACCENT : T_MID, bg);
        cv_text_on(14, 1, &AF_S, tname(t), mute ? T_DIM : sel ? T_TEXT : T_MID, bg);
        for (s = 0; s < 16u; s++) {
            int32_t x = 39 + (int32_t)s * 12 + (int32_t)(s / 4u) * 3;
            uint32_t v = p->v[t][b0 + s], n = p->n[t][b0 + s];
            if (b0 + s >= L) {                       /* (past the track's end) */
                cv_rect(x + 4, 8, 2, 2, T_LINE);
                continue;
            }
            cv_rrect(x, 3, 10, 12, 2, sel ? ux_mix(T_TINT, T_TEXT, 14) : T_RAISE, bg);
            if (v & SK_ON) {
                uint16_t col = mute ? T_DIM : a3 ? (sk_isacc(v) ? C_ACC : C_NOTE) : sel ? T_ACCENT : T_THEME;
                int32_t hh = a3 ? 12 : 4 + (int32_t)((v & SK_VEL) * 8u / 127u);   /* (an LXR hit as tall as it is loud) */
                cv_rrect(x, 15 - hh, 10, hh, hh > 4 ? 2 : 1, col, bg);
                if (a3 && (n & SK_SLD))
                    cv_rect(x + 5, 12, 8, 3, C_SLD);
            }
            if (sel && ui.held == (int32_t)(b0 + s))
                cv_frame(x - 1, 2, 12, 14, T_TEXT);
            if (s == play)
                cv_rect(x, 16, 10, 2, T_TEXT);
        }
        cv_blit(0, BODY_Y + 1u + t * 19u);
    }
}

/* ------------------------------------------------------- the 303's line --- */
#define RL_X 16
#define RL_W 14
#define RL_H 118
static uint8_t r_lo, r_hi;
static void roll_range(const sk_pat_t *p, uint32_t t)
{
    uint32_t s, L = sk_len(p, t), lo = 127, hi = 0;
    for (s = 0; s < L; s++)
        if (p->v[t][s] & SK_ON) {
            uint32_t n = p->n[t][s] & 0x7Fu;
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    if (lo > hi)
        lo = hi = 60;
    if (hi - lo < 15u) {                             /* (the same place while the line stays near: by sixes) */
        lo = (lo - 4u) / 6u * 6u;
        hi = hi + 2u > lo + 19u ? hi + 2u : lo + 19u;
    } else {
        lo--;
        hi++;
    }
    r_lo = (uint8_t)lo;
    r_hi = (uint8_t)(hi > 127u ? 127u : hi);
}
static int32_t roll_y(uint32_t n)
{
    int32_t span = (int32_t)r_hi - r_lo + 1;
    return 2 + RL_H - ((clamp32((int32_t)n, r_lo, r_hi) - r_lo) * 2 + 1) * RL_H / (2 * span);
}
static void roll_lanes(int32_t x, int32_t w, int keys)
{
    int32_t n, span = (int32_t)r_hi - r_lo + 1;
    for (n = r_lo; n <= r_hi; n++) {
        int32_t y1 = 2 + RL_H - (n - r_lo) * RL_H / span, y0 = 2 + RL_H - (n + 1 - r_lo) * RL_H / span;
        int b = (0x54A >> n % 12) & 1;
        if (keys)
            cv_rect(x, y0, w, y1 - y0 > 2 ? y1 - y0 - 1 : y1 - y0, b ? RGB(44, 44, 50) : RGB(150, 150, 156));
        else if (!b)
            cv_rect(x, y0, w, y1 - y0 > 2 ? y1 - y0 - 1 : y1 - y0, RGB(16, 16, 24));
    }
}
static void roll_col(uint32_t c)
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t t = sk_sel, L = sk_len(p, t), s = ui.bar * 16u + c, pv = s ? s - 1u : L - 1u, nx = s + 1u < L ? s + 1u : 0u, h;
    int play = sk.running && sk.play[t] == s, on, into, cur = ui_wr() && s == ui.st, held = ui.held == (int32_t)s;
    uint32_t v, n;
    if (s >= L) {
        if (!region(6u + c, sg_add(31, c | 1u << 8)))
            return;
        cv_begin(RL_W, 131, T_BG);
        cv_rect(0, 2, 1, RL_H, (c & 3u) == 0u ? T_LINE : T_BG);
        cv_blit(RL_X + c * RL_W, BODY_Y);
        return;
    }
    v = p->v[t][s];
    n = p->n[t][s];
    on = (v & SK_ON) != 0u;
    into = (p->v[t][pv] & SK_ON) && (p->n[t][pv] & SK_SLD);
    h = sg_add(sg_add(32, v | n << 8 | (uint32_t)p->v[t][pv] << 16 | (uint32_t)p->n[t][pv] << 24),
               (uint32_t)(p->v[t][nx] & SK_ON) | (uint32_t)p->n[t][nx] << 8 | (uint32_t)r_lo << 16 | (uint32_t)r_hi << 24);
    h = sg_add(h, s | (uint32_t)play << 8 | (uint32_t)cur << 9 | (uint32_t)held << 10 | (uint32_t)ui.mod << 11 | t << 13);
    if (!region(6u + c, h))
        return;
    cv_begin(RL_W, 131, T_BG);
    roll_lanes(0, RL_W, 0);
    if (play || cur)
        cv_rect(0, 2, RL_W, RL_H, cur ? RGB(40, 40, 64) : RGB(44, 40, 30));
    if ((c & 3u) == 0u)
        cv_rect(0, 2, 1, RL_H, RGB(60, 60, 66));
    cv_rect(5, 124, 4, 3, play ? T_ACCENT : c & 3u ? RGB(60, 60, 66) : T_MID);
    if (cur)
        cv_rect(1, 123, RL_W - 2, 6, T_TEXT);
    if (into && on) {                                /* the slide that comes in */
        int32_t a = roll_y(p->n[t][pv] & 0x7Fu), b = roll_y(n & 0x7Fu);
        cv_rect(0, (a < b ? a : b) - 2, 2, (a < b ? b - a : a - b) + 4, ui.mod == 1u ? C_OFF : C_SLD);
    }
    if (on) {
        int acc = sk_isacc(v), sld = (n & SK_SLD) != 0u;
        int32_t y = roll_y(n & 0x7Fu), hh = acc ? 8 : 5, w = sld ? RL_W - 1 : RL_W - 3;
        uint16_t col = ui.mod == 1u ? (acc ? C_ACC : C_OFF) : ui.mod == 2u ? (sld ? C_SLD : C_OFF) : acc ? C_ACC : C_NOTE;
        if (acc && into) {                           /* (an accent slid into: unheard: hollow) */
            cv_rect(1, y - hh / 2, w, hh, T_BG);
            cv_frame(1, y - hh / 2, w, hh, col);
        } else {
            cv_rect(1, y - hh / 2, w, hh, col);
        }
        if (sld) {
            int32_t b = p->v[t][nx] & SK_ON ? roll_y(p->n[t][nx] & 0x7Fu) : y;
            cv_rect(RL_W - 1, (y < b ? y : b) - 2, 1, (y < b ? b - y : y - b) + 4, ui.mod == 1u ? C_OFF : C_SLD);
        }
    }
    if (held)
        cv_frame(0, 1, RL_W, RL_H + 2, T_TEXT);
    cv_blit(RL_X + c * RL_W, BODY_Y);
}
static void note_str(char *b, uint32_t n)            /* the 303's own name of a note: 60 is its C2 */
{
    put_str(b, NOTE12[n % 12u], 4);
    put_int(b + str_len(b), (int32_t)(n / 12u) - 3);
}
static void draw_line(void)
{
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t c, t = sk_sel, h, s;
    char a[24], b[16];
    roll_range(p, t);
    if (region(5, sg_add(33, (uint32_t)r_lo | (uint32_t)r_hi << 8))) {
        cv_begin(RL_X, 131, T_BG);
        roll_lanes(0, RL_X - 2, 1);
        cv_blit(0, BODY_Y);
    }
    for (c = 0; c < 16u; c++)
        roll_col(c);
    a[0] = b[0] = 0;
    s = ui_wr() ? ui.st : ui.held >= 0 ? (uint32_t)ui.held : 255u;
    if (s != 255u) {
        put_str(a, "St. ", sizeof a);
        put_int(a + 4, (int32_t)s + 1);
        if (p->v[t][s] & SK_ON)
            note_str(b, p->n[t][s] & 0x7Fu);
        else
            put_str(b, "rest", sizeof b);
    } else {
        put_str(a, NOTE12[p->root % 12u], sizeof a);
        put_str(a + str_len(a), " ", 2);
        put_str(a + str_len(a), SCALE_NAME[p->scale < NSCALE ? p->scale : 0u], 9);
    }
    h = sg_add(sg_str(sg_str(34, a), b), (uint32_t)ui_wr() | (s != 255u) << 1 | (uint32_t)(ui.oct + 3) << 2);
    if (region(22, h)) {
        cv_begin(240, 25, T_BG);
        if (s != 255u) {
            cv_text(16, 2, &AF_M, a, T_TEXT);
            cv_text(70, 2, &AF_M, b, C_NOTE);
            cv_text(112, 5, &AF_S, ui_wr() ? "key = note   LFO = rest" : "PRESETS, OCT = note", T_MID);
        } else {
            cv_rect(4, 9, 10, 5, C_NOTE);
            cv_text(17, 5, &AF_S, "note", T_MID);
            cv_rect(50, 7, 10, 8, C_ACC);
            cv_text(63, 5, &AF_S, "accent", T_MID);
            cv_rect(108, 10, 12, 2, C_SLD);
            cv_text(123, 5, &AF_S, "slide", T_MID);
            cv_text_r(236, 5, &AF_S, a, T_THEME, T_BG);
        }
        cv_blit(0, BODY_Y + 131u);
    }
}

/* ------------------------------------------------ pages of rows (SOUND, FX) --- */
static void draw_rows(uint32_t n, uint32_t sel, int fxp)
{
    static const char *const TT[4] = {"DELAY", "REVERB", "FX BUS", "MASTER"};
    uint32_t r, i, h = n > 5u ? 25u : 30u;
    int32_t x0 = fxp ? 62 : 10, pw = fxp ? 45 : 58, bw = fxp ? 38 : 46;
    for (r = 0; r < n; r++) {
        uint16_t kn[4];
        uint32_t g = sg_add(41, r | (uint32_t)(r == sel) << 4 | n << 5 | sk_sel << 8 | sk_a3(sk_sel) << 12 | (uint32_t)fxp << 13);
        uint16_t bg = r == sel ? T_TINT : T_SURF;
        if (fxp)
            memcpy(kn, SK_FX[r], 8);
        else
            sk_srow(sk_sel, r, kn);
        for (i = 0; i < 4u; i++)
            g = sg_str(sg_add(g, kn_get(kn[i], sk_sel)), kn_name(kn[i], sk_sel));
        if (!region(5u + r, g))
            continue;
        cv_begin(240, h, T_BG);
        cv_rrect(2, 0, 236, (int32_t)h - 3, 4, bg, T_BG);
        if (r == sel)
            cv_rect(2, 3, 3, (int32_t)h - 9, T_ACCENT);
        if (fxp)
            cv_text_on(10, 5, &AF_S, TT[r], r == sel ? T_ACCENT : T_THEME, bg);
        for (i = 0; i < 4u; i++) {
            int32_t x = x0 + (int32_t)i * pw;
            uint32_t v = kn_get(kn[i], sk_sel);
            int dead = kn_dead(kn[i]);
            cv_text_on(x, 2, &AF_S, kn_name(kn[i], sk_sel), dead ? T_DIM : r == sel ? T_TEXT : T_MID, bg);
            cv_rect(x, (int32_t)h - 8, bw, 2, T_LINE);
            if (!dead)
                cv_rect(x, (int32_t)h - 8, (int32_t)bar16(v, kn_min(kn[i]), kn_max(kn[i]), (uint32_t)bw), 2, r == sel ? T_ACCENT : T_THEME);
        }
        cv_blit(0, BODY_Y + 2u + r * h);
    }
}

/* -------------------------------------------------------------- mixer --- */
static void draw_mix(void)
{
    uint32_t t;
    for (t = 0; t < NTRACK; t++) {
        uint32_t v = kn_get(KX(X_VOL), t), m = (sg.mute >> t) & 1u, sel = t == sk_sel, a3 = sk_a3(t),
                 hit = sk.running && sk.play[t] != 255u && (sk_pat[sk_shown()].v[t][sk.play[t] & 63u] & SK_ON) && !m;
        int32_t h = (int32_t)(118u * v / 127u);
        uint16_t bg = sel ? T_TINT : T_SURF;
        if (!region(5u + t, sg_add(51, v | m << 8 | sel << 9 | a3 << 10 | hit << 11)))
            continue;
        cv_begin(29, 155, T_BG);
        cv_rrect(1, 2, 27, 151, 4, bg, T_BG);
        cv_rect(10, 8, 8, 118, T_LINE);
        cv_rect(10, 8 + 118 - h, 8, h, m ? T_DIM : a3 ? C_NOTE : sel ? T_ACCENT : T_THEME);
        if (hit)
            cv_rect(21, 120, 4, 6, T_TEXT);
        cv_text_on(a3 ? 3 : 6, 133, &AF_S, tname(t), m ? T_DIM : sel ? T_TEXT : T_MID, bg);
        if (m)
            cv_text_on(3, 6, &AF_S, "M", T_REC, bg);
        cv_blit(4u + t * 29u, BODY_Y);
    }
}

/* ----------------------------------------------------------- patterns --- */
static void draw_pats(void)
{
    uint32_t i;
    char b[24];
    for (i = 0; i < SK_NPAT; i++) {
        uint32_t used = (uint32_t)pat_used(&sk_pat[i]), cur = i == sk.pat, nxt = i == sk.next;
        uint16_t bg = cur ? T_SEL : used ? T_RAISE : T_SURF;
        char s[4];
        if (!region(5u + i, sg_add(61, i | used << 4 | cur << 5 | nxt << 6)))
            continue;
        cv_begin(28, 52, T_BG);
        cv_rrect(0, 0, 26, 50, 5, bg, T_BG);
        if (nxt)
            cv_frame(0, 0, 26, 50, T_ACCENT);
        put_int(s, (int32_t)i + 1);
        cv_text_on(13 - text_w(&AF_M, s) / 2, 8, &AF_M, s, cur ? T_INK : used ? T_TEXT : T_DIM, bg);
        if (used)
            cv_rect(10, 36, 6, 3, cur ? T_INK : T_THEME);
        cv_blit(6u + i % 8u * 29u, BODY_Y + 24u + i / 8u * 62u);
    }
    put_int(b, sk.pat + 1);
    put_str(b + str_len(b), sk.running ? " plays" : " chosen", 9);
    if (sk.next < SK_NPAT) {
        put_str(b + str_len(b), "   ", 4);
        put_int(b + str_len(b), sk.next + 1);
        put_str(b + str_len(b), " next", 6);
    }
    if (region(21, sg_str(62, b)))
        draw_text_line(6, BODY_Y + 4u, 228, &AF_S, b, T_MID, T_BG, 0);
}

/* ----------------------------------------------------------- projects --- */
static void draw_proj(void)
{
    uint32_t r;
    for (r = 0; r < PROJ_NLOG; r++) {
        char b[40];
        uint32_t sel = r == ui.slot, ex = (uint32_t)proj_exists(r), cur = r == pj.cur;
        uint16_t bg = sel ? T_TINT : T_SURF;
        b[0] = r < PROJ_USER ? (char)('1' + r) : 'S';
        put_str(b + 1, r == PROJ_AUTO ? "   session (auto)   " : "   ", sizeof b - 1u);
        if (ex) {
            if (pj.bpm[r] <= SK_BPM_EXT)
                put_str(b + str_len(b), "MIDI", 5);
            else
                put_str(put_int(b + str_len(b), pj.bpm[r]), " BPM", 5);
            if (r < PROJ_USER) {
                put_str(b + str_len(b), "   ", 4);
                put_str(put_int(b + str_len(b), pj.npat[r]), pj.npat[r] == 1u ? " pattern" : " patterns", 10);
            }
        } else {
            put_str(b + str_len(b), "(empty)", 8);
        }
        if (!region(5u + r, sg_add(sg_str(71, b), sel | ex << 1 | cur << 2)))
            continue;
        cv_begin(240, 23, T_BG);
        cv_rrect(2, 0, 236, 20, 4, bg, T_BG);
        if (sel)
            cv_rect(2, 3, 3, 14, T_ACCENT);
        cv_text_on(10, 3, &AF_S, b, sel ? T_TEXT : ex ? T_MID : T_DIM, bg);
        if (cur)
            cv_text_r(232, 3, &AF_S, "open", T_ACCENT, bg);
        cv_blit(0, BODY_Y + 2u + r * 23u);
    }
    if (region(12, 72)) {
        draw_text_line(6, BODY_Y + 122u, 228, &AF_S, "SAVE = save here     OCT+ = load", T_MID, T_BG, 0);
        draw_text_line(6, BODY_Y + 138u, 228, &AF_S, "OCT- held, OCT+ twice = new project", T_MID, T_BG, 0);
    }
}

/* --------------------------------------------------------------- info --- */
static void draw_info(void)
{
    static uint32_t ms;
    static const char *const CW[8] = {"two", "one (build)", "one (REC held)", "one: bad read", "one: no answer", "one: a fault",
                                      "one: after a crash", "one: no start"};
    static uint32_t cpu, mx, late, n303;
    char b[40];
    uint32_t i;
    if (!rsig[5] || fm1_ms - ms > 500u) {
        ms = fm1_ms;
        cpu = cpu_q8 * 100u / 256u;
        mx = audio_max_us * 100u / (HALF_FRAMES * 1000000u / FS);
        late = audio_late;
        n303 = sk_n303();
    }
    for (i = 0; i < 7u; i++) {
        switch (i) {
        case 0: put_str(b, "SkiZzo " SKIZZO_VERSION, sizeof b); break;
        case 1: put_str(b, "on Elixir " ELIXIR_VERSION ", LXR-02, OCTA303", sizeof b); break;
        case 2:
            put_str(b, "Load now ", sizeof b);
            put_str(put_int(b + str_len(b), (int32_t)cpu), " %", 3);
            break;
        case 3:
            put_str(b, "Load, highest ", sizeof b);
            put_str(put_int(b + str_len(b), (int32_t)mx), " %", 3);
            break;
        case 4:
            put_str(b, "Late blocks ", sizeof b);
            put_int(b + str_len(b), (int32_t)late);
            break;
        case 5:
            put_str(b, "Cores: ", sizeof b);
            put_str(b + 7, CW[cores_why & 7u], 20);
            break;
        default:
            put_str(b, "303 tracks: ", sizeof b);
            put_int(b + str_len(b), (int32_t)n303);
            put_str(b + str_len(b), data_locked ? "   SAVING LOCKED" : !flash_ok ? "   NO FLASH" : "", 18);
            break;
        }
        if (region(5u + i, sg_add(sg_str(81, b), i)))
            draw_text_line(8, BODY_Y + 6u + i * 20u, 226, i ? &AF_S : &AF_M, b, i == 0u ? T_THEME : T_TEXT, T_BG, 0);
    }
}

/* ------------------------------------------- another firmware's projects --- */
static void draw_dx(void)
{
    if (!region(5, sg_add(91, ui.dx_ask)))
        return;
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 20, 240, &AF_M, "OTHER PROJECTS HERE", T_REC, 1);
    draw_text_box(0, 52, 240, &AF_S, "Another firmware (FMOnAcid, Elixir,", T_TEXT, 1);
    draw_text_box(0, 68, 240, &AF_S, "Wyrd, a newer SkiZzo) left them.", T_TEXT, 1);
    draw_text_box(0, 92, 240, &AF_S, "OCT-  keep them: SkiZzo plays", T_THEME, 1);
    draw_text_box(0, 108, 240, &AF_S, "but saves nothing", T_THEME, 1);
    draw_text_box(0, 136, 240, &AF_S, ui.dx_ask == 2u ? "OCT+ AGAIN: ERASE THEM FOR GOOD" : "OCT+  erase them (asked again)",
                  ui.dx_ask == 2u ? T_REC : T_MID, 1);
    draw_text_box(0, 170, 240, &AF_S, "Back them up first: M-Flasher", T_MID, 1);
}

static void palette_apply(void) { palette_set(1); }
static void draw_splash(void)
{
    static const uint8_t W[6][7] = {                 /* S K I Z Z O, 5 x 7 (the big font has no Z) */
        {15, 16, 16, 14, 1, 1, 30}, {17, 18, 20, 24, 20, 18, 17}, {14, 4, 4, 4, 4, 4, 14},
        {31, 1, 2, 4, 8, 16, 31}, {31, 1, 2, 4, 8, 16, 31}, {14, 17, 17, 17, 17, 17, 14}};
    uint32_t c, x, y;
    lcd_fill(0, 0, 240, 240, T_BG);
    for (c = 0; c < 6u; c++)
        for (y = 0; y < 7u; y++)
            for (x = 0; x < 5u; x++)
                if ((W[c][y] >> (4u - x)) & 1u)
                    lcd_fill(18u + c * 35u + x * 6u, 66u + y * 6u, 5, 5, c == 3u || c == 4u ? T_ACCENT : T_THEME);
    draw_text_box(0, 124, 240, &AF_S, tbl_state == TBL_BAD ? "TABLES BAD" : "eight tracks, LXR or 303", T_TEXT, 1);
    draw_text_box(0, 200, 240, &AF_S, SKIZZO_VERSION ", on Elixir " ELIXIR_VERSION, T_MID, 1);
}
static void ui_draw(void)
{
    uint32_t key = ui.dx_ask ? 100u : ui.page * 4u + (ui.page == PG_HOME ? (sk_a3(sk_sel) ? 1u : 0u) : ui.page == PG_SOUND
                                                       ? (sk_srows(sk_sel) == 6u ? 2u : sk_srows(sk_sel) == 4u ? 1u : 0u) : 0u);
    uint32_t i;
    if (ui.force || key != d_page) {                 /* another page: its body from nothing */
        if (ui.force || ui.dx_ask || d_page == 100u) {
            lcd_fill(0, 0, 240, 240, T_BG);
            for (i = 0; i < NREG; i++)
                rsig[i] = 0;
        } else {
            lcd_fill(0, BODY_Y, 240, BODY_H, T_BG);
            for (i = 5; i < NREG; i++)
                rsig[i] = 0;
        }
        d_page = (uint8_t)key;
        ui.force = 0;
    }
    if (ui.dx_ask) {
        draw_dx();
        return;
    }
    draw_header();
    draw_cards();
    switch (ui.page) {
    case PG_HOME:
        if (sk_a3(sk_sel))
            draw_line();
        else
            draw_grid();
        break;
    case PG_SOUND: draw_rows(sk_srows(sk_sel), ui.row, 0); break;
    case PG_FX: draw_rows(4, ui.fxrow, 1); break;
    case PG_MIX: draw_mix(); break;
    case PG_PAT: draw_pats(); break;
    case PG_PROJ: draw_proj(); break;
    default: draw_info(); break;
    }
}
