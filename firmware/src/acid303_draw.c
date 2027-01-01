/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: a 303 track's screens (in ui_draw.c): the line as a piano roll, the tools, the machine picker, the SOUND
 * page's wave. The roll's idea (the accents, the slides to the next note, a hollow accent where a note is slid into)
 * is ACID-1's (Seppo L., GPL-3.0-only), drawn anew here.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#define A3C_NOTE RGB(255, 176, 48)
#define A3C_ACC RGB(255, 84, 40)
#define A3C_SLD RGB(64, 208, 232)
#define A3C_OFF RGB(80, 80, 86)
#define A3R_X 16                                     /* the keyboard's width; 16 steps of 14 after it */
#define A3R_W 14
#define A3R_Y 2                                      /* the roll: rows A3R_Y .. + A3R_H of the body */
#define A3R_H 110
static uint8_t a3_lo, a3_hi;                         /* the notes shown: the line's, 20 at least */
static void a3_range(const pattern_t *p, uint32_t t)
{
    uint32_t s, L = track_len(p, t), lo = 127, hi = 0;
    for (s = 0; s < L; s++)
        if (main_on(p, t, s)) {
            uint32_t n = snote(p, t, s);
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    if (lo > hi)
        lo = hi = 62;
    if (hi - lo < 15u) {                             /* (the same place while the line stays near: by sixes) */
        lo = lo >= 4u ? (lo - 4u) / 6u * 6u : 0u;
        hi = hi + 2u > lo + 19u ? hi + 2u : lo + 19u;
    } else {
        lo = lo ? lo - 1u : 0u;
        hi++;
    }
    a3_lo = (uint8_t)lo;
    a3_hi = (uint8_t)hi;
}
static int32_t a3_y(uint32_t n)                      /* a note's middle row */
{
    int32_t span = (int32_t)a3_hi - (int32_t)a3_lo + 1, n1 = clamp32((int32_t)n, a3_lo, a3_hi);
    return A3R_Y + A3R_H - ((n1 - (int32_t)a3_lo) * 2 + 1) * A3R_H / (2 * span);
}
static int a3_black(uint32_t n) { return (0x54Au >> n % 12u) & 1u; }   /* C# D# F# G# A# */
static void a3_lanes(int32_t x, int32_t w, int keys)
{
    int32_t n, span = (int32_t)a3_hi - (int32_t)a3_lo + 1;
    for (n = a3_lo; n <= (int32_t)a3_hi; n++) {
        int32_t y1 = A3R_Y + A3R_H - (n - (int32_t)a3_lo) * A3R_H / span,
                y0 = A3R_Y + A3R_H - (n + 1 - (int32_t)a3_lo) * A3R_H / span;
        int b = a3_black((uint32_t)n);
        if (keys)
            cv_rect(x, y0, w, y1 - y0 > 2 ? y1 - y0 - 1 : y1 - y0, b ? RGB(44, 44, 50) : RGB(150, 150, 156));
        else if (!b)
            cv_rect(x, y0, w, y1 - y0 > 2 ? y1 - y0 - 1 : y1 - y0, RGB(16, 16, 24));
    }
}
static void a3_vline(int32_t x, int32_t ya, int32_t yb, uint16_t c)   /* a slide's upright, 1 px: rows ya .. yb */
{
    int32_t a = ya < yb ? ya : yb, b = ya < yb ? yb : ya;
    cv_rect(x, a - 2, 1, b - a + 4, c);
}
/* column c of the shown bar, its left edge at x0 */
static void a3_col(int32_t x0, uint32_t c)
{
    const pattern_t *p = view_pat(ui.track);
    uint32_t t = ui.track, L = track_len(p, t), s = ui.bar * 16u + c, pv = s ? s - 1u : L - 1u, nx = s + 1u < L ? s + 1u : 0u;
    int play = sq.running && sq.idx[t] == (int8_t)s, on = s < L && main_on(p, t, s);
    int into = s < L && main_on(p, t, pv) && (p->lhi[t][pv] & A3L_SLD);
    if (s >= L) {                                    /* (past the line's end) */
        cv_rect(x0, A3R_Y, 1, A3R_H, (c & 3u) == 0u ? T_LINE : T_BG);
        return;
    }
    a3_lanes(x0, A3R_W, 0);
    if (play)
        cv_rect(x0, A3R_Y, A3R_W, A3R_H, RGB(44, 40, 30));
    if ((c & 3u) == 0u)
        cv_rect(x0, A3R_Y, 1, A3R_H, RGB(60, 60, 66));
    cv_rect(x0 + 5, A3R_Y + A3R_H + 4, 4, 3, play ? T_ACCENT : c & 3u ? RGB(60, 60, 66) : T_MID);
    if (a3_wr() && s == a3u.st)
        cv_rect(x0 + 1, A3R_Y + A3R_H + 2, A3R_W - 2, 6, T_TEXT);
    if (into && on)                                  /* the slide that comes in: this column's half of its upright */
        a3_vline(x0, a3_y(snote(p, t, pv)), a3_y(snote(p, t, s)), a3u.mod == 1u ? A3C_OFF : A3C_SLD);
    if (on) {
        uint32_t f = p->lhi[t][s];
        int32_t y = a3_y(snote(p, t, s)), h = f & A3L_ACC ? 8 : 4, w = f & A3L_SLD ? A3R_W - 1 : A3R_W - 3;
        uint16_t col = a3u.mod == 1u ? (f & A3L_ACC ? A3C_ACC : A3C_OFF) : a3u.mod == 2u ? (f & A3L_SLD ? A3C_SLD : A3C_OFF)
                     : f & A3L_ACC ? A3C_ACC : A3C_NOTE;
        if ((f & A3L_ACC) && into) {                 /* (an accent slid into: no START, unheard: hollow) */
            cv_rect(x0 + 1, y - h / 2, w, h, play ? RGB(44, 40, 30) : T_BG);
            cv_frame(x0 + 1, y - h / 2, w, h, col);
        } else {
            cv_rect(x0 + 1, y - h / 2, w, h, col);
        }
        if (f & A3L_SLD) {
            uint16_t sc = a3u.mod == 1u ? A3C_OFF : A3C_SLD;
            a3_vline(x0 + A3R_W - 1, y, main_on(p, t, nx) ? a3_y(snote(p, t, nx)) : y, sc);
        }
        if (lk_has(p, t, s))                         /* a lock: a dot */
            cv_rect(x0 + 5, A3R_Y, 4, 2, T_ACCENT);
    }
    if (ui.held_step == (int8_t)s && a3_steps())
        cv_frame(x0, A3R_Y - 1, A3R_W, A3R_H + 2, T_TEXT);
}
static uint32_t a3_colsig(uint32_t c)
{
    const pattern_t *p = view_pat(ui.track);
    uint32_t t = ui.track, L = track_len(p, t), s = ui.bar * 16u + c, pv = s ? s - 1u : L - 1u, nx = s + 1u < L ? s + 1u : 0u;
    uint32_t g = sig_add(303, s | t << 8 | (uint32_t)a3u.mod << 12 | (uint32_t)(sq.running && sq.idx[t] == (int8_t)s) << 14 |
                                  (uint32_t)(a3_wr() && s == a3u.st) << 15 | (uint32_t)(ui.held_step == (int8_t)s) << 16);
    g = sig_add(g, (uint32_t)a3_lo | (uint32_t)a3_hi << 8 | L << 16);
    if (s >= L)
        return g;
    g = sig_add(g, a3_flags(p, t, s) | snote(p, t, s) << 8 | lk_has(p, t, s) << 16);
    g = sig_add(g, a3_flags(p, t, pv) | snote(p, t, pv) << 8);
    return sig_add(g, a3_flags(p, t, nx) | snote(p, t, nx) << 8);
}
static void draw_a3_line(void)                       /* the roll: a region a column, so the playing step is two of them */
{
    uint32_t c;
    a3_range(view_pat(ui.track), ui.track);
    if (body_is_grid != 2u) {
        body_is_grid = 2;
        rsig[R_LABELS] = 0;
        for (c = 0; c < 16u; c++)
            rsig[R_COL0 + c] = 0;
    }
    if (region(R_LABELS, sig_add(304, (uint32_t)a3_lo | (uint32_t)a3_hi << 8))) {
        cv_begin(A3R_X, BODY_H, T_BG);
        a3_lanes(0, A3R_X - 2, 1);
        cv_blit(0, BODY_Y);
    }
    for (c = 0; c < 16u; c++)
        if (region(R_COL0 + c, a3_colsig(c))) {
            cv_begin(A3R_W, BODY_H, T_BG);
            a3_col(0, c);
            cv_blit(A3R_X + c * A3R_W, BODY_Y);
        }
}
static void draw_a3_tools(int32_t y0)                /* SEQ held: the line behind, the six tools over it */
{
    static const char *const N[6] = {"1  NEW LINE", "2  UNDO", "3  VARY", "4  ROTATE <", "5  ROTATE >", "6  CLEAR"};
    uint32_t c;
    (void)y0;
    a3_range(view_pat(ui.track), ui.track);
    a3_lanes(0, A3R_X - 2, 1);
    for (c = 0; c < 16u; c++)
        a3_col(A3R_X + (int32_t)c * A3R_W, c);
    cv_rrect(22, 6, 196, 104, 6, T_RAISE, T_BG);
    cv_text_on(32, 11, &AF_S, "SEQ held + a black key", T_MID, T_RAISE);
    for (c = 0; c < 6u; c++)
        cv_text_on(32 + (int32_t)(c / 3u) * 94, 32 + (int32_t)(c % 3u) * 24, &AF_S, N[c], c < 3u ? A3C_NOTE : T_TEXT, T_RAISE);
}
static uint32_t a3_toolsig(void)
{
    uint32_t c, g = 305;
    a3_range(view_pat(ui.track), ui.track);
    for (c = 0; c < 16u; c++)
        g = sig_add(g, a3_colsig(c));
    return g;
}
static void draw_a3_pick(int32_t y0)                 /* OCT- held, ALGORITHM turned */
{
    int on = a3u.pick == 2u;
    uint16_t a = on ? T_RAISE : A3C_NOTE, b = on ? A3C_NOTE : T_RAISE, k = RGB(16, 16, 24);
    (void)y0;
    cv_text(8, 8, &AF_S, "WHAT PLAYS ON THIS TRACK", T_MID);
    cv_rrect(8, 28, 108, 84, 6, a, T_BG);
    cv_rrect(124, 28, 108, 84, 6, b, T_BG);
    cv_text_on(22, 36, &AF_M, "LXR", on ? T_TEXT : k, a);
    cv_text_on(22, 64, &AF_S, "the drum voice,", on ? T_MID : k, a);
    cv_text_on(22, 80, &AF_S, "as it was left", on ? T_MID : k, a);
    cv_text_on(138, 36, &AF_M, "303", on ? k : T_TEXT, b);
    cv_text_on(138, 64, &AF_S, "the bass line,", on ? k : T_MID, b);
    cv_text_on(138, 80, &AF_S, "dEVILish inside", on ? k : T_MID, b);
}
/* the title's two texts on a 303 track; 0: Elixir's */
static int a3_title(char *b, uint32_t n, char *r, uint32_t rn)
{
    const pattern_t *p = shown_pat();
    uint32_t t = ui.track, L;
    r[0] = 0;
    if (a3u.pick) {
        put_str(b, "MACHINE", n);
        put_str(r, "turn, let go", rn);
        return 1;
    }
    if (ui.mode == M_SOUND && A3_ON(t) && !ui.copy && !ca_rm) {
        static const char *const P[7] = {"303 SOUND", "dEVILish", "dEVILish", "dEVILish", "303 SHAPE", "303 INSERT FX", "303 SENDS"};
        put_str(b, P[a3_page()], n);
        put_int(r, (int32_t)a3_page() + 1);
        put_str(r + str_len(r), "/7", rn - str_len(r));
        return 1;
    }
    if (!a3_line() || ui.kb_open || ui.clear_open)
        return 0;
    L = track_len(p, t);
    if (ui.shift && !a3_wr()) {
        put_str(b, "OCT- held: TEMPO, LENGTH", n);
    } else if (a3u.seq) {
        put_str(b, "SEQ held: TOOLS", n);
    } else if (a3_wr()) {
        put_str(b, a3u.mod == 1u ? "WRITE ACCENT  St. " : a3u.mod ? "WRITE SLIDE  St. " : "WRITE   St. ", n);
        put_int(b + str_len(b), (int32_t)a3u.st + 1);
        put_str(r, "oct ", rn);
        if (a3u.oct > 0)
            put_str(r + 4, "+", rn - 4u);
        put_int(r + str_len(r), a3u.oct);
    } else if (a3u.mod) {
        put_str(b, a3u.mod == 1u ? "ENV held: ACCENTS" : "SEL held: SLIDES", n);
        put_str(r, "press the steps", rn);
    } else if (ui.held_step >= 0) {
        uint32_t s = (uint32_t)ui.held_step, f = a3_flags(p, t, s);
        put_str(b, "St. ", n);
        put_int(b + 4, (int32_t)s + 1);
        put_str(b + str_len(b), "   ", n - str_len(b));
        if (f) {
            note_name(b + str_len(b), snote(p, t, s) >= 36u ? snote(p, t, s) - 24u : 12u);   /* (note 60 plays C2 and
                                                      * is named so: note_name's 36) */
            put_str(b + str_len(b), f & A3L_ACC ? (f & A3L_SLD ? "   ACC + SLIDE" : "   ACCENT") : f & A3L_SLD ? "   SLIDE" : "",
                    n - str_len(b));
        } else {
            put_str(b + str_len(b), "REST", n - str_len(b));
        }
        put_str(r, "held", rn);
    } else {
        put_str(b, "303 LINE", n);
        put_str(r, "bar ", rn);
        put_int(r + 4, (int32_t)ui.bar + 1);
        put_str(r + str_len(r), "/", rn - str_len(r));
        put_int(r + str_len(r), (int32_t)((L + 15u) / 16u));
    }
    return 1;
}
