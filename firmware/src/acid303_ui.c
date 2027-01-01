/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: a 303 track's line: its gestures, the WRITE mode, the tools and their undo, the machine picker (in ui.c).
 * The gestures, the line maker's weighted scale tones and the variation follow ACID-1 (Seppo L., written with Claude,
 * GPL-3.0-only, github.com/seppolanden-debug/303), written anew here for Elixir's patterns.
 * Code written by Claude (Anthropic) for Marko Brajkovic.
 *
 * The line (HOME on a 303 track):
 *   a step tapped          rest, note, slide, accent, accent + slide, rest
 *   ENV / SEL held, a step its accent / its slide on or off (a rest: a note with it)
 *   a step held            PRESETS its note, OCT- / OCT+ an octave, KNOB 1-4 its lock
 *   LFO                    saw, square
 *   OCT- held, KNOB 1-4    tempo, shuffle, length, volume
 *   SEQ held, a black key  new line, undo, vary, rotate <, rotate >, clear
 *   REC                    WRITE: the keys a keyboard, each note into the step shown, then the next
 *   OCT- held, ALGORITHM   the machine, LXR or 303 (every track) */
#if FMONACID
#define A3_UNDO 16u
typedef struct {
    uint8_t pat, trk, rot, len;                      /* rot: 0 the line before an edit, 1 a rotate <, 2 a rotate > */
    uint8_t note[NUM_STEPS], fl[NUM_STEPS];          /* (the step's note as kept; A3L_ACC, A3L_SLD, 0x80 on) */
} a3_undo_t;
static a3_undo_t a3_un[A3_UNDO];
static struct {
    uint8_t mod;                                     /* held: 1 ENV (accents), 2 SEL (slides) */
    uint8_t seq, seq_used;                           /* SEQ held: the tools */
    uint8_t pick;                                    /* the machine picker: 1 LXR, 2 the 303 */
    uint8_t wr, st, trk;                             /* WRITE, its step, its track */
    int8_t oct;
    uint8_t pass;                                    /* (SEQ's tap: the track pages) */
    uint8_t un;                                      /* undos kept */
    uint8_t edit;                                    /* (the last undo was an edit by hand: more within 2 s join it) */
    uint32_t seq_ms, edit_ms, rng;
} a3u;

static int a3_line(void) { return ui.mode == M_HOME && A3_ON(ui.track); }
static int a3_wr(void) { return a3u.wr && a3_line(); }
/* the pages whose white keys are the 303's steps */
static int a3_steps(void)
{
    return A3_ON(ui.track) && (ui.mode == M_HOME || ui.mode == M_SOUND) && !a3u.wr && !keys_live();
}
static uint32_t a3_rnd(uint32_t n)                   /* 0 .. n - 1 (xorshift32) */
{
    uint32_t x = a3u.rng ? a3u.rng : (fm1_ms * 2654435761u) | 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a3u.rng = x;
    return (uint32_t)(((uint64_t)x * n) >> 32);
}

/* ------------------------------------------------------------- steps --- */
static uint32_t a3_flags(const pattern_t *p, uint32_t t, uint32_t s)   /* A3L_ACC, A3L_SLD, 0x80 on */
{
    return main_on(p, t, s) ? 0x80u | (p->lhi[t][s] & (A3L_ACC | A3L_SLD)) : 0u;
}
static void a3_put(pattern_t *p, uint32_t t, uint32_t s, uint32_t f)   /* (its note stays) */
{
    main_set(p, t, s, (f & 0x80u) != 0u);
    p->lhi[t][s] = (uint8_t)((p->lhi[t][s] & ~(A3L_ACC | A3L_SLD)) | (f & 0x80u ? f & (A3L_ACC | A3L_SLD) : 0u));
    if (p == &pat[sq.active] && gen_live(p, t)) {    /* (a generator's track: what plays takes it too) */
        live_step_sync(p, t, s);
        main_set(&gpat, t, s, (f & 0x80u) != 0u);
    }
    ui.force = 1;
}
static void a3_note_put(pattern_t *p, uint32_t t, uint32_t s, int32_t n)
{
    p->step[t][s].note = note_keep(t, (uint32_t)clamp32(n, (int32_t)A3_NOTE_LO, (int32_t)(A3_NOTE_LO + A3_NOTE_N - 1u)));
}
static void a3_hear(uint32_t t, uint32_t note, uint32_t acc)   /* stopped: the note, as it was put */
{
    if (sq.running)
        return;
    a3_accent[t] = acc != 0u;
    key_note_post(t, note, key_vel, 0);
}

/* -------------------------------------------------------------- undo --- */
static void a3_un_drop(uint32_t i)                   /* undo i gone, the later ones down */
{
    for (; i + 1u < a3u.un; i++)
        a3_un[i] = a3_un[i + 1u];
    a3u.un--;
}
static void a3_keep_line(uint32_t rot)               /* the shown line (rot 0) or a rotation onto the undos */
{
    const pattern_t *p = shown_pat();
    uint32_t t = ui.track, s;
    a3_undo_t *u;
    if (a3u.un == A3_UNDO) {
        a3_un_drop(0);
    }
    u = &a3_un[a3u.un++];
    u->pat = (uint8_t)ui_pattern();
    u->trk = (uint8_t)t;
    u->rot = (uint8_t)rot;
    u->len = (uint8_t)track_len(p, t);
    for (s = 0; s < NUM_STEPS; s++) {
        u->note[s] = p->step[t][s].note;
        u->fl[s] = (uint8_t)a3_flags(p, t, s);
    }
    a3u.edit = 0;
}
static void a3_editing(void)                         /* before an edit by hand: those within 2 s are one undo */
{
    const a3_undo_t *u = a3u.un ? &a3_un[a3u.un - 1u] : 0;
    if (!(a3u.edit && u && u->trk == ui.track && u->pat == ui_pattern() && fm1_ms - a3u.edit_ms < 2000u))
        a3_keep_line(0);
    a3u.edit = 1;
    a3u.edit_ms = fm1_ms;
}
static void a3_undo_do(void)                         /* the last one of the shown line */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, i = a3u.un, s;
    while (i && !(a3_un[i - 1u].trk == t && a3_un[i - 1u].pat == ui_pattern()))
        i--;
    if (!i) {
        ui_message("NOTHING TO UNDO");
        return;
    }
    i--;
    if (a3_un[i].rot)
        trk_rotate(p, t, a3_un[i].rot == 1u ? 1 : -1, a3_un[i].len);   /* (its locks went with it: and come back) */
    for (s = 0; s < NUM_STEPS; s++) {
        p->step[t][s].note = a3_un[i].note[s];
        a3_put(p, t, s, a3_un[i].fl[s]);
    }
    a3_un_drop(i);
    a3u.edit = 0;
    ui_message("UNDONE");
}

/* ------------------------------------------------------------- edits --- */
static void a3_tap(uint32_t s)                       /* rest, note, slide, accent, accent + slide, rest */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, f = a3_flags(p, t, s);
    a3_editing();
    f = !f ? 0x80u : f == 0x80u ? 0x80u | A3L_SLD : f == (0x80u | A3L_SLD) ? 0x80u | A3L_ACC
      : f == (0x80u | A3L_ACC) ? 0x80u | A3L_ACC | A3L_SLD : 0u;
    a3_put(p, t, s, f);
}
static void a3_mark(uint32_t s)                      /* ENV, SEL held: the mark on or off; on a rest, a note with it */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, f = a3_flags(p, t, s), m = a3u.mod == 1u ? A3L_ACC : A3L_SLD;
    a3_editing();
    a3_put(p, t, s, f ? f ^ m : 0x80u | m);
}
static void a3_pitch(int32_t d)                      /* the held step's note d semitones on (a rest: its note, on) */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s = (uint32_t)ui.held_step & 63u, f = a3_flags(p, t, s);
    int32_t n = (int32_t)snote(p, t, s) + d;
    if (d == 12 || d == -12)                         /* (an octave: none past the ends) */
        if (n < (int32_t)A3_NOTE_LO || n >= (int32_t)(A3_NOTE_LO + A3_NOTE_N))
            n -= d;
    a3_editing();
    a3_note_put(p, t, s, n);
    a3_put(p, t, s, f ? f : 0x80u);
    a3_hear(t, snote(p, t, s), f & A3L_ACC);
    ui.tap_pend = 0;                                 /* (a hold, not a tap) */
    ui.lock_turned = 1;
}
static void a3_cursor(int32_t n)                     /* WRITE's step n on, round the line */
{
    int32_t L = (int32_t)track_len(shown_pat(), ui.track);
    a3u.st = (uint8_t)((((int32_t)a3u.st + n) % L + L) % L);
    ui.bar = (uint8_t)(a3u.st / 16u);
    ui.force = 1;
}
static void a3_write_key(uint32_t k)                 /* WRITE: key k (semitones above F) */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s = a3u.st;
    ui.shift_used = 1;                               /* (OCT- held: not an octave as well) */
    a3_editing();
    a3_note_put(p, t, s, 53 + (int32_t)k + 12 * a3u.oct);
    a3_put(p, t, s, 0x80u | (a3u.mod == 1u ? A3L_ACC : a3u.mod == 2u ? A3L_SLD : 0u));
    a3_hear(t, snote(p, t, s), a3u.mod == 1u);
    a3_cursor(1);
}

/* ------------------------------------------------------------- tools --- */
static const uint8_t A3_MIN[7] = {0, 2, 3, 5, 7, 8, 10};   /* the natural minor */
static int32_t a3_tone(int32_t root)                 /* one of its notes, leaning as acid lines do: the root most, then
                                                      * the fifth, the minor third and seventh; an octave now and then */
{
    static const uint8_t W[7] = {60, 8, 15, 10, 20, 8, 15};
    uint32_t r = a3_rnd(136), i = 0, o = a3_rnd(100);
    int32_t d, n;
    while (r >= W[i])
        r -= W[i++];
    d = A3_MIN[i];
    n = root + d + (d == 0 ? (o < 25u ? 12 : 0) : d <= 3 ? (o < 15u ? 12 : 0) : d >= 7 && o < 20u ? -12 : 0);
    while (n > 96)
        n -= 12;
    while (n < 48)
        n += 12;
    return n;
}
static int32_t a3_root(const pattern_t *p, uint32_t t)   /* the line's first note; none: A1 */
{
    uint32_t s, L = track_len(p, t);
    for (s = 0; s < L; s++)
        if (main_on(p, t, s))
            return (int32_t)snote(p, t, s);
    return 57;
}
static void a3_new_line(void)                        /* step 1 the root; then 3 in 4 a note, 24 % accents, 20 % slides */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s, L = track_len(p, t);
    int32_t root = a3_root(p, t);
    a3_keep_line(0);
    for (s = 0; s < L; s++) {
        uint32_t f = 0;
        if (!s || a3_rnd(100) < 75u)
            f = 0x80u | (a3_rnd(100) < 24u ? A3L_ACC : 0u) | (a3_rnd(100) < 20u ? A3L_SLD : 0u);
        a3_note_put(p, t, s, s ? a3_tone(root) : root);
        a3_put(p, t, s, f);
    }
    ui_message("NEW LINE");
}
static uint32_t a3_vary(void)                        /* 3 steps in 10 changed, each in one way: how many */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s, L = track_len(p, t), n = 0;
    int32_t root = a3_root(p, t);
    a3_keep_line(0);
    for (s = 0; s < L; s++) {
        uint32_t f = a3_flags(p, t, s), w, k;
        if (a3_rnd(100) >= 30u)
            continue;
        n++;
        w = a3_rnd(100);
        if (!f || w < 50u || (w >= 90u && !s)) {     /* another note (a rest: one there); step 1 never goes */
            int32_t o = (int32_t)snote(p, t, s), q = o;
            for (k = 0; k < 16u && q == o; k++)
                q = a3_tone(root);
            a3_note_put(p, t, s, q);
            a3_put(p, t, s, f ? f : 0x80u);
        } else {
            a3_put(p, t, s, w < 70u ? f ^ A3L_SLD : w < 90u ? f ^ A3L_ACC : 0u);
        }
    }
    ui_message(n ? "VARIED" : "VARIED: THE SAME, AGAIN");
    return n;
}
static void a3_clear_line(void)                      /* the notes; with none left, the steps' locks */
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s, any = 0;
    for (s = 0; s < NUM_STEPS; s++)
        any |= a3_flags(p, t, s);
    if (!any) {
        seq_clear_automation(t, p);
        ui_message("THE LINE'S LOCKS CLEARED");
        return;
    }
    a3_keep_line(0);
    for (s = 0; s < NUM_STEPS; s++)
        a3_put(p, t, s, 0);
    ui_message("LINE CLEARED");
}
static void a3_rotate(int32_t n)
{
    pattern_t *p = shown_pat();
    uint32_t t = ui.track, s;
    a3_keep_line(n < 0 ? 1u : 2u);
    trk_rotate(p, t, n, track_len(p, t));
    for (s = 0; s < NUM_STEPS; s++)
        a3_put(p, t, s, a3_flags(p, t, s));          /* (a generator's live copy) */
    ui_message(n < 0 ? "ROTATED <" : "ROTATED >");
}
static void a3_tool(uint32_t k)
{
    a3u.seq_used = 1;
    switch (k) {
    case 0: a3_new_line(); break;
    case 1: a3_undo_do(); break;
    case 2: (void)a3_vary(); break;
    case 3: a3_rotate(-1); break;
    case 4: a3_rotate(1); break;
    case 5: a3_clear_line(); break;
    default: break;
    }
    ui.force = 1;
}

/* ------------------------------------------------------ keys, buttons --- */
static int a3_white_down(uint32_t w)                 /* 1: taken */
{
    uint32_t s = ui.bar * 16u + w;
    if (a3_wr()) {
        a3_write_key(WHITE_KEY[w]);
        return 1;
    }
    if (!a3_steps() || ui.perf)
        return 0;
    if (a3_line() && ui.shift)                       /* (no menu here: a step meant to be held with OCT- isn't LOAD) */
        return 1;
    if (ui.kb_open) {                                /* (a step held: PRESETS is its note) */
        ui.kb_open = 0;
        ui.force = 1;
    }
    if (a3u.mod && !ui.shift) {
        a3_mark(s);
        return 1;
    }
    return 0;
}
static int a3_black_down(uint32_t k)
{
    if (a3u.seq && a3_line()) {
        a3_tool(k);
        return 1;
    }
    if (a3_wr()) {
        a3_write_key(BLACK_KEY[k]);
        return 1;
    }
    return 0;
}
static void button_down(uint32_t b);
static int a3_button_down(uint32_t b)
{
    int held = a3_steps() && ui.held_step >= 0;
    if (a3u.pick && b == B_OCTUP)                    /* (the picker is shown: no CLEAR under it) */
        return 1;
    if (!A3_ON(ui.track) || a3u.pass || ui_asking())
        return 0;
    if ((b == B_ENV || b == B_SCL || b == B_LFO) && ui.mode != M_HOME && ui.mode != M_SOUND) {   /* (a 303 has no such
                                                      * pages: its line) */
        mode_set(M_HOME);
        if (b == B_LFO)
            return 1;
    }
    switch (b) {
    case B_OCTDN:
        if (!held)
            return 0;
        a3_pitch(-12);
        return 1;
    case B_OCTUP:
        if (ui.shift || (!held && !a3_wr()))
            return 0;
        if (held) {
            a3_pitch(12);
        } else {
            a3u.oct = (int8_t)(a3u.oct < 3 ? a3u.oct + 1 : 3);
            ui.force = 1;
        }
        return 1;
    case B_ENV:
    case B_SCL:
        a3u.mod = b == B_ENV ? 1u : 2u;
        ui.force = 1;
        return 1;
    case B_LFO:
        if (a3_wr()) {                               /* a rest, and on */
            a3_editing();
            a3_put(shown_pat(), ui.track, a3u.st, 0);
            a3_cursor(1);
            return 1;
        }
        a3_kn[ui.track][A3K_WAVE] ^= 1u;
        ui_message(a3_kn[ui.track][A3K_WAVE] ? "SQUARE" : "SAW");
        return 1;
    case B_SEQ:
        if (ui.shift || !a3_line())
            return 0;
        a3u.seq = 1;
        a3u.seq_used = 0;
        a3u.seq_ms = fm1_ms;
        ui.force = 1;
        return 1;
    case B_HOME:
        if (ui.shift || !a3_wr())
            return 0;
        a3u.wr = 0;
        ui.force = 1;
        return 1;
    case B_REC:
        if (ui.shift)
            return 0;
        a3u.wr = !a3_wr();
        sq.rec = 0;
        ui.kplay = 0;
        ui.kb_open = 0;
        if (a3u.wr) {
            if (ui.mode != M_HOME)
                mode_set(M_HOME);
            a3u.trk = ui.track;
            a3u.st = (uint8_t)(ui.bar * 16u < track_len(shown_pat(), ui.track) ? ui.bar * 16u : 0u);
            ui.held_step = -1;
            ui.hold_keys = ui.tap_pend = 0;
            sq.armed_step = sq.armed_track = -1;
        }
        ui.force = 1;
        return 1;
    default:
        return 0;
    }
}
static void a3_button_up(uint32_t b)                 /* (before the button's own release) */
{
    if ((b == B_ENV && a3u.mod == 1u) || (b == B_SCL && a3u.mod == 2u)) {
        a3u.mod = 0;
        ui.force = 1;
    } else if (b == B_SEQ && a3u.seq) {
        a3u.seq = 0;
        ui.force = 1;
        if (!a3u.seq_used && fm1_ms - a3u.seq_ms < 400u && a3_line() && !ui_asking()) {   /* a tap: the track's pages */
            a3u.pass = 1;
            button_down(B_SEQ);
            a3u.pass = 0;
        }
    } else if (b == B_OCTDN && a3u.pick) {
        uint32_t on = a3u.pick == 2u, t = ui.track;
        a3u.pick = 0;
        ui.force = 1;
        if (t < 3u && (uint32_t)a3_on[t] != on) {
            wd_voice_drop(t);
        a3_machine(t, (int)on);
            a3u.wr = a3u.mod = 0;
            mode_set(M_HOME);
            ui_message(on ? "THIS TRACK IS A 303" : "THIS TRACK IS THE LXR");
        }
    } else if (b == B_OCTDN && ui.shift && !ui.shift_used && a3_wr()) {
        a3u.oct = (int8_t)(a3u.oct > -2 ? a3u.oct - 1 : -2);
        ui.force = 1;
    }
}
static int a3_algo(int32_t n)                        /* ALGORITHM turned: with OCT- held, the machine */
{
    if (!ui.shift || ui.clear_open || ui.mode == M_PERF || ui.mode == M_SAVE || ui.mode == M_LOAD || ui.mode == M_PATTERN)
        return 0;
    ui.shift_used = 1;
    if (ui.track > 2u) {
        ui_message("THE 303: ON D1, D2, D3");
        return 1;
    }
    a3u.pick = n > 0 ? 2u : 1u;
    ui.force = 1;
    return 1;
}
static int a3_preset(int32_t n)                      /* PRESETS turned */
{
    if (a3_wr()) {
        a3_cursor(n);
        return 1;
    }
    if (a3_steps() && ui.held_step >= 0) {
        a3_pitch(n);
        return 1;
    }
    if (A3_ON(ui.track) && ui.mode == M_SOUND) {
        ui_message("NO SOUND LIST FOR THE 303");
        return 1;
    }
    return 0;
}
static void a3_service(void)                         /* each pass of the UI */
{
    if (a3_fresh)
        a3_fresh = a3u.un = a3u.edit = 0;
    if (!A3_ON(ui.track))
        a3u.mod = a3u.seq = 0;
    if (a3u.wr && !a3_line())
        a3u.wr = 0;
    if (a3u.wr && (a3u.trk != ui.track || a3u.st >= track_len(shown_pat(), ui.track))) {
        a3u.trk = ui.track;
        a3u.st = 0;
    }
    if (a3u.wr && a3u.st / 16u != ui.bar) {          /* (SELECT, the track: its step in the bar shown) */
        a3u.st = (uint8_t)(ui.bar * 16u);
        if (a3u.st >= track_len(shown_pat(), ui.track))
            a3_cursor(-(int32_t)a3u.st);
    }
}
static uint32_t a3_page(void)
{
    uint32_t i;
    for (i = 0; i < 7u && !(A3_PAGES[i][0] == ui.sect && A3_PAGES[i][1] == ui.half); i++)
        ;
    return i < 7u ? i : 0u;
}
static int a3_knobs(uint16_t out[4])                 /* page_params on a 303 track: 1, done */
{
    static const uint8_t K[4][4] = {{A3K_ACC, A3K_TUNE, A3K_WAVE, 255},
                                    {A3K_DVON, A3K_DV, A3K_DV + 1, A3K_DV + 2},
                                    {A3K_DV + 3, A3K_DV + 4, A3K_DV + 5, A3K_DV + 6},
                                    {A3K_DV + 7, A3K_DV + 8, A3K_DV + 9, 254}};
    uint32_t k, g;
    if (a3u.pick) {
        out[0] = out[1] = out[2] = out[3] = VP_NONE;
        return 1;
    }
    if (a3_line()) {
        for (k = 0; k < 4u; k++)
            out[k] = (uint16_t)(ui.shift && !ui.clear_open ? P_HOME[k] : VP_A3K + k);
        return 1;
    }
    if (ui.mode != M_SOUND || !A3_ON(ui.track) || (g = a3_page()) > 3u)
        return 0;
    for (k = 0; k < 4u; k++)
        out[k] = (uint16_t)(K[g][k] == 255u ? VP_TRACK_VOL : K[g][k] == 254u ? VP_A3X : VP_A3K + K[g][k]);
    return 1;
}
#else
static int a3_steps(void) { return 0; }
#endif
/* the lock code of a knob's parameter, 0 none (FMOnAcid: the 303's knobs have their own) */
static uint32_t ui_lkc(uint32_t p)
{
#if FMONACID
    if (p >= VP_A3K && p <= VP_A3K_LAST)
        return A3_LK + p - VP_A3K;
    if (p > VP_RK && p <= VP_RK_LAST)
        return RK_LK + p - VP_RK;
#endif
    return par_lockable(p) ? par_to_autodest(p) : 0u;
}
