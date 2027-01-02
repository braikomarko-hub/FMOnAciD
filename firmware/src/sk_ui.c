/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the panel. One button, one page; the four knobs are the four cards at the foot of the screen.
 *   HOME the steps (an LXR track: the GRID, a 303: its LINE)   EDIT the track's sound   GLO the mixer   FX the effects
 *   SEQ the patterns (a tap; held: a white key a pattern, black 1-6 the tools)   REC on a 303: WRITE, the keys a keyboard
 *   SAVE saves now, OCT- SAVE the projects   ARP the machine's state (load, cores, version)
 *   black 1-8 the tracks, 9-11 new, vary, undo (on the GRID and the LINE)
 *   OCT- held: SHIFT (black: mute; knobs: tempo, swing, length, volume; ALGORITHM: the machine; OCT+: CLEAR)
 *   OCT+ held: black: copy a track; ALGORITHM the track, SELECT the bar or the row, PRESETS the track's sounds
 * A step held: KNOB 4 its volume (LXR), PRESETS its note, OCT- OCT+ an octave (303).
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
static const uint8_t WHITE_KEY[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_KEY[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
enum { PG_HOME, PG_SOUND, PG_MIX, PG_FX, PG_PAT, PG_PROJ, PG_INFO };
static struct {
    uint8_t page, row, fxrow, bar, slot, force;
    uint8_t over_ask;                                /* SAVE on another project's place + 1: asked */
    int8_t late;                                     /* a step held when its pattern gave way to another, -1 none */
    uint8_t late_pat;
    uint8_t load_ask;                                /* LOAD over work not saved: asked */
    uint8_t shift, shift_used, clear_ask, new_ask;   /* OCT- held; something done with it; CLEAR, a new project: asked */
    uint8_t copy, copy_src;                          /* OCT+ held; the track to copy + 1 */
    uint8_t seq, seq_used;
    uint8_t mod;                                     /* ENV held 1 (accents), SEL held 2 (slides): a 303's */
    uint8_t pick;                                    /* OCT- ALGORITHM: the machine to come: 1 LXR, 2 303 */
    uint8_t wr, st;                                  /* WRITE, its step */
    int8_t oct;
    int8_t held;                                     /* the step held, -1 none */
    uint8_t held_key, held_used;
    uint8_t dx_ask;                                  /* another firmware's projects: 1 asked, 2 asked again */
    uint8_t save_pend, pre_show;
    uint8_t hot;                                     /* the knob just turned + 1 */
    uint32_t seq_ms, held_ms, msg_ms, hot_ms, pre_ms, turn_ms[4], keys;
    uint16_t msg_len;
    char msg[32];
} ui;

static void ui_msg(const char *s, uint32_t ms)
{
    put_str(ui.msg, s, sizeof ui.msg);
    ui.msg_ms = fm1_ms;
    ui.msg_len = (uint16_t)ms;
}
static void ui_message(const char *s) { ui_msg(s, 1400); }
static uint32_t ui_slot_get(void) { return ui.slot; }
static void ui_slot_set(uint32_t v) { ui.slot = (uint8_t)v; ui.new_ask = ui.load_ask = ui.over_ask = 0; }
static int ui_wr(void) { return ui.wr && ui.page == PG_HOME && sk_a3(sk_sel); }
static int ui_steps(void) { return ui.page != PG_PAT && ui.page != PG_PROJ && ui.page != PG_INFO && !ui_wr(); }   /* the white keys are steps */
static int ui_volstep(void) { return ui.held >= 0 && ui.page == PG_HOME && !sk_a3(sk_sel) && !ui.shift; }
static uint32_t ui_svel_get(void) { return ui.held >= 0 ? sk_pat[sk_shown()].v[sk_sel][ui.held] & SK_VEL : 0u; }
static void ui_svel_set(uint32_t v)
{
    if (ui.held < 0)
        return;
    sk_keep_hand(sk_sel);
    sk_pat[sk_shown()].v[sk_sel][ui.held] = (uint8_t)(SK_ON | v);   /* (a silent step: a hit, at that volume) */
}
static uint32_t ui_rows(void) { return ui.page == PG_SOUND ? sk_srows(sk_sel) : 4u; }
static void ui_knobs(uint16_t out[4])                /* the four knobs now */
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        out[i] = KN_NONE;
    if (ui.pick || ui.dx_ask)
        return;
    if (ui.shift && ui.page != PG_PROJ) {
        memcpy(out, SK_SHIFTK, 8);
        return;
    }
    switch (ui.page) {
    case PG_HOME:
        sk_home4(sk_sel, out);
        if (ui_volstep())
            out[3] = KX(X_SVEL);
        break;
    case PG_SOUND: sk_srow(sk_sel, ui.row, out); break;
    case PG_MIX:
        if (sk_a3(sk_sel))
            sk_srow(sk_sel, 0, out);
        else
            memcpy(out, SK_MIXL, 8);
        break;
    case PG_FX: memcpy(out, SK_FX[ui.fxrow & 3u], 8); break;
    case PG_PAT: memcpy(out, SK_PATK, 8); break;
    case PG_PROJ: out[0] = KX(X_SLOT); break;
    default: break;
    }
}

/* -------------------------------------------------------- moving about --- */
static void ui_page(uint32_t p)
{
    ui.page = (uint8_t)p;
    ui.clear_ask = ui.new_ask = ui.load_ask = ui.over_ask = 0;
    ui.held = -1;
    if (p != PG_HOME)
        ui.wr = 0;
}
static void ui_track(uint32_t t)
{
    if (t >= NTRACK || t == sk_sel)
        return;
    sk_sel = (uint8_t)t;
    ui.held = ui.late = -1;
    ui.clear_ask = 0;
    ui.pre_show = 0;
    if (ui.row >= sk_srows(t))
        ui.row = 0;
    if (ui.bar * 16u >= sk_len(&sk_pat[sk_shown()], t))
        ui.bar = 0;
    if (ui.wr) {                                     /* (WRITE: on another 303 from its first step; on an LXR track it ends) */
        ui.wr = sk_a3(t) != 0u;
        ui.st = ui.bar = 0;
    }
    if (!sk_a3(t))
        ui.mod = 0;
}
static void ui_cursor(int32_t n)                     /* WRITE's step, round the line */
{
    int32_t L = (int32_t)sk_len(&sk_pat[sk_shown()], sk_sel);
    ui.st = (uint8_t)((((int32_t)ui.st + n) % L + L) % L);
    ui.bar = (uint8_t)(ui.st / 16u);
}
static void held_let(void);
static void ui_pattern(uint32_t w)
{
    char b[24];
    if (!sk.running)
        held_let();                                  /* (a step still held belongs to the pattern it was on) */
    sk_pat_go(w);
    if (sk.running && sk.next == w) {
        put_str(b, "NEXT: PATTERN ", sizeof b);
        put_int(b + str_len(b), (int32_t)w + 1);
        ui_message(b);
    }
}

/* ------------------------------------------------------------ projects --- */
static void ui_rc(int rc, const char *ok)
{
    char b[24];
    if (!rc) {
        ui_message(ok);
        return;
    }
    if (rc == ST_LOCKED) {
        ui_msg("LOCKED: OTHER PROJECTS", 2500);
        return;
    }
    put_str(b, "FAILED: ", sizeof b);
    put_int(b + 8, rc);
    ui_msg(b, 3000);
}
static uint32_t ui_free(void)                        /* where SAVE goes: the open project, else an empty place, 255 none */
{
    uint32_t l;
    if (pj.cur < PROJ_USER)
        return pj.cur;
    for (l = 0; l < PROJ_USER; l++)
        if (!proj_exists(l))
            return l;
    return 255;
}
static int ui_save(uint32_t l)                       /* 0: saved */
{
    int rc;
    char b[24];
    if (l >= PROJ_NLOG) {
        ui.slot = 0;
        ui_page(PG_PROJ);
        ui_msg("FULL: PICK ONE, THEN SAVE", 2500);
        return -1;
    }
    if (sk.running) {                                /* (the flash holds the audio: not while it plays) */
        ui.save_pend = (uint8_t)(l + 1u);
        ui_msg("SAVES WHEN YOU STOP", 2000);
        return -1;
    }
    ui.save_pend = 0;
    rc = proj_save(l);
    put_str(b, "SAVED: PROJECT ", sizeof b);
    put_int(b + str_len(b), (int32_t)l + 1);
    ui_rc(rc, l < PROJ_USER ? b : "SAVED: SESSION");
    return rc;
}
static int ui_pend(void)                             /* a SAVE that waits for STOP, before the project goes: 1 it failed */
{
    uint32_t l = ui.save_pend;
    if (!l)
        return 0;
    sk_stop();
    return ui_save(l - 1u) != 0;
}
static void ui_load(uint32_t l)
{
    int rc;
    if (!proj_exists(l)) {
        ui_message("EMPTY");
        return;
    }
    if (ui_pend())
        return;
    if (!ui.load_ask && session_sig() != pj.cur_sig) {   /* (work that is in no project: asked) */
        ui.load_ask = 1;
        return;
    }
    ui.load_ask = 0;
    rc = proj_load(l);
    ui.bar = ui.row = ui.wr = 0;
    ui.held = ui.late = -1;
    ui.force = 1;
    ui_rc(rc, "LOADED");
}

static void ui_boot(void)                            /* (power-on, after the session) */
{
    ui.held = ui.late = -1;
    ui.force = 1;
    ui.slot = pj.cur < PROJ_USER ? pj.cur : 0u;
    sk_up = 1;
    sk_vis = sk.pat;
    ui.dx_ask = fx_found != 0;
}

/* ------------------------------------------------------------- buttons --- */
static void button_down(uint32_t b)
{
    uint32_t over = ui.over_ask;
    uint32_t t = sk_sel, a3 = sk_a3(t);
    if (ui.dx_ask) {                                 /* another firmware's projects: OCT- keeps them, OCT+ twice erases them */
        if (b == B_OCTDN) {
            ui.dx_ask = 0;
            ui.force = 1;
            ui_msg("KEPT: SKIZZO SAVES NOTHING", 3000);
        } else if (b == B_OCTUP && ui.dx_ask == 1u) {
            ui.dx_ask = 2;
        } else if (b == B_OCTUP) {
            int rc = fx_erase();
            ui.dx_ask = 0;
            ui.force = 1;
            ui_rc(rc, "ERASED: SKIZZO CAN SAVE");
        }
        return;
    }
    ui.over_ask = 0;
    if (b != B_OCTUP)
        ui.clear_ask = ui.new_ask = ui.load_ask = ui.over_ask = 0; /* (only OCT+ again says yes) */
    switch (b) {
    case B_OCTDN:
        if (ui.held >= 0 && a3 && ui_steps()) {
            sk_pitch(t, (uint32_t)ui.held, -12);
            ui.held_used = 1;
            return;
        }
        ui.shift = 1;
        ui.shift_used = ui.pick = 0;
        return;
    case B_OCTUP:
        if (ui.shift) {
            ui.shift_used = 1;
            if (ui.pick)                             /* (the machine is being picked: no CLEAR under it) */
                return;
            if (ui.page == PG_PROJ) {
                if (!ui.new_ask) {
                    ui.new_ask = 1;
                    return;
                }
                ui.new_ask = 0;
                if (ui_pend())
                    return;
                proj_new();
                ui.bar = ui.row = ui.wr = 0;
                ui.force = 1;
                ui_message("NEW PROJECT");
            } else if (ui.page != PG_INFO) {
                if (!ui.clear_ask) {
                    ui.clear_ask = 1;
                    return;
                }
                ui.clear_ask = 0;
                sk_tool(t, TL_CLEAR);
            }
            return;
        }
        if (ui.held >= 0 && a3 && ui_steps()) {
            sk_pitch(t, (uint32_t)ui.held, 12);
            ui.held_used = 1;
            return;
        }
        if (ui_wr()) {
            ui.oct = (int8_t)(ui.oct < 3 ? ui.oct + 1 : 3);
            return;
        }
        if (ui.page == PG_PROJ) {
            ui_load(ui.slot);
            return;
        }
        ui.copy = 1;
        ui.copy_src = 0;
        return;
    case B_HOME:
        ui.wr = 0;
        ui_page(PG_HOME);
        return;
    case B_EDIT:
        if (ui.page == PG_SOUND)
            ui.row = (uint8_t)((ui.row + 1u) % sk_srows(t));
        ui_page(PG_SOUND);
        return;
    case B_GLO: ui_page(PG_MIX); return;
    case B_FX:
        if (ui.page == PG_FX)
            ui.fxrow = (uint8_t)((ui.fxrow + 1u) & 3u);
        ui_page(PG_FX);
        return;
    case B_ARP: ui_page(PG_INFO); return;
    case B_SAVE:
        if (ui.shift) {
            ui.shift_used = 1;
            ui.slot = pj.cur < PROJ_USER ? pj.cur : 0u;
            ui_page(PG_PROJ);
        } else if (ui.page == PG_PROJ && ui.slot < PROJ_USER && ui.slot != pj.cur && proj_exists(ui.slot) && !over) {
            ui.over_ask = 1;                         /* (another project is there: SAVE again says yes) */
        } else {
            (void)ui_save(ui.page == PG_PROJ ? ui.slot : ui_free());
        }
        return;
    case B_SEQ:
        ui.seq = 1;
        ui.seq_used = ui.shift;
        ui.seq_ms = fm1_ms;
        return;
    case B_PLAY:
        if (sk.running)
            sk_stop();
        else
            sk_play();
        return;
    case B_REC:
        if (!a3) {
            ui_message("WRITE: ON A 303 TRACK");
            return;
        }
        if (ui_wr()) {
            ui.wr = 0;
            return;
        }
        ui_page(PG_HOME);
        ui.wr = 1;
        ui.st = (uint8_t)(ui.bar * 16u < sk_len(&sk_pat[sk_shown()], t) ? ui.bar * 16u : 0u);
        return;
    case B_ENV:
    case B_SCL:
        if (a3 && (ui_steps() || ui_wr()))
            ui.mod = b == B_ENV ? 1u : 2u;
        return;
    case B_LFO:
        if (ui_wr()) {
            sk_rest(t, ui.st);
            ui_cursor(1);
        } else if (a3 && ui_steps()) {
            a3_kn[sk_trk_v[t]][A3K_WAVE] ^= 1u;
            ui_message(a3_kn[sk_trk_v[t]][A3K_WAVE] ? "SQUARE" : "SAW");
        }
        return;
    default: return;
    }
}
static void button_up(uint32_t b)
{
    switch (b) {
    case B_OCTDN:
        if (!ui.shift)
            return;
        ui.shift = 0;
        if (ui.pick) {
            uint32_t on = ui.pick == 2u;
            ui.pick = 0;
            if (sk_a3(sk_sel) != on) {
                ui.wr = ui.mod = ui.row = 0;
                ui.held = -1;
                if (sk_machine(sk_sel, (int)on))
                    ui_msg(SK_303_MAX == 2u ? "TWO 303s AT MOST" : "NO ROOM FOR ANOTHER 303", 2000);
                else
                    ui_message(on ? "THIS TRACK IS A 303" : "THIS TRACK IS THE LXR");
            }
        } else if (ui_wr() && !ui.shift_used) {
            ui.oct = (int8_t)(ui.oct > -2 ? ui.oct - 1 : -2);
        }
        ui.clear_ask = ui.new_ask = 0;
        return;
    case B_OCTUP:
        ui.copy = ui.copy_src = 0;
        return;
    case B_SEQ:
        if (ui.seq && !ui.seq_used && fm1_ms - ui.seq_ms < 400u)
            ui_page(PG_PAT);
        ui.seq = 0;
        return;
    case B_ENV:
        if (ui.mod == 1u)
            ui.mod = 0;
        return;
    case B_SCL:
        if (ui.mod == 2u)
            ui.mod = 0;
        return;
    default: return;
    }
}

/* ---------------------------------------------------------------- keys --- */
static void held_let(void)                           /* the step held let go: a short tap that did nothing else */
{
    if (ui.held >= 0 && !ui.held_used && fm1_ms - ui.held_ms < 600u)
        sk_tap(sk_sel, (uint32_t)ui.held);
    ui.held = -1;
}
static void write_key(uint32_t k)
{
    ui.shift_used = 1;                               /* (OCT- held with a key: not the octave as well) */
    sk_write(sk_sel, ui.st, 53 + (int32_t)k + 12 * ui.oct, ui.mod);
    ui_cursor(1);
}
static void white_down(uint32_t w)
{
    uint32_t s = ui.bar * 16u + w;
    if (ui.seq) {
        ui.seq_used = 1;
        ui_pattern(w);
        return;
    }
    if (ui.page == PG_PAT) {
        ui_pattern(w);
        return;
    }
    if (ui_wr()) {
        write_key(WHITE_KEY[w]);
        return;
    }
    if (!ui_steps() || ui.shift || ui.copy)
        return;
    if (s >= sk_len(&sk_pat[sk_shown()], sk_sel)) {
        ui_message("PAST THE TRACK'S END");
        return;
    }
    if (ui.mod && sk_a3(sk_sel)) {
        sk_mark(sk_sel, s, ui.mod);
        return;
    }
    held_let();                                      /* (a second key while one is held: the first was a tap) */
    ui.late = -1;
    ui.held = (int8_t)s;
    ui.held_key = (uint8_t)w;
    ui.held_used = 0;
    ui.held_ms = fm1_ms;
}
static void black_down(uint32_t k)
{
    static const uint8_t T[3] = {TL_NEW, TL_VARY, TL_UNDO};
    if (ui.seq) {
        ui.seq_used = 1;
        if (k < 6u && ui.page != PG_PROJ && ui.page != PG_INFO)
            sk_tool(sk_sel, k);
        return;
    }
    if (ui_wr()) {
        write_key(BLACK_KEY[k]);
        return;
    }
    if (ui.shift) {
        ui.shift_used = 1;
        if (k < NTRACK)
            sg.mute ^= (uint8_t)(1u << k);
        return;
    }
    if (ui.copy) {
        if (k >= NTRACK || ui.page == PG_PROJ || ui.page == PG_INFO)
            return;
        if (!ui.copy_src) {
            ui.copy_src = (uint8_t)(k + 1u);
        } else {
            uint32_t from = ui.copy_src - 1u;
            ui.copy_src = 0;
            if (from != k) {
                sk_copy(from, k);
                ui_message("COPIED");
            }
        }
        return;
    }
    if (k < NTRACK)
        ui_track(k);
    else if (ui.page == PG_HOME)
        sk_tool(sk_sel, T[k - NTRACK]);
}
static uint32_t ui_fast(uint32_t k)                  /* a knob turned quickly: 2 or 4 a detent */
{
    uint32_t d = fm1_ms - ui.turn_ms[k];
    ui.turn_ms[k] = fm1_ms;
    return d < 22u ? 4u : d < 45u ? 2u : 1u;
}

static void ui_input(void)
{
    uint32_t rel, pressed = fm1_input_edges(&rel), b, k, keys = fm1_in.notes;
    uint32_t down = keys & ~ui.keys, up = ui.keys & ~keys;
    int32_t n;
    if (sk_vis != sk.pat) {                          /* another pattern plays: a step still held was the old one's */
        if (ui.held >= 0 && !ui.held_used) {         /* (a tap, if let go soon: there, not here) */
            ui.late = ui.held;
            ui.late_pat = sk_vis;
        }
        ui.held = -1;
        sk_vis = sk.pat;
    }
    for (b = 0; b < NB; b++) {
        if (pressed & (1u << panel.btn[b]))
            button_down(b);
        if (rel & (1u << panel.btn[b]))
            button_up(b);
    }
    (void)fm1_input_note_edges();
    ui.keys = keys;
    for (k = 0; k < 16u && !ui.dx_ask; k++) {
        if (down & (1u << WHITE_KEY[k]))
            white_down(k);
        if ((up & (1u << WHITE_KEY[k])) && ui.held >= 0 && ui.held_key == k)
            held_let();
        if ((up & (1u << WHITE_KEY[k])) && ui.late >= 0 && ui.held_key == k) {
            if (fm1_ms - ui.held_ms < 600u) {
                sk_vis = ui.late_pat;
                sk_tap(sk_sel, (uint32_t)ui.late);
                sk_vis = sk.pat;
            }
            ui.late = -1;
        }
    }
    for (k = 0; k < 11u && !ui.dx_ask; k++)
        if (down & (1u << BLACK_KEY[k]))
            black_down(k);
    n = panel_enc(EN_ALGO);
    if (n && !ui.dx_ask) {
        if (ui.shift) {
            ui.shift_used = 1;
            if (ui.page != PG_PROJ && ui.page != PG_INFO && !ui.clear_ask)
                ui.pick = n > 0 ? 2u : 1u;
        } else {
            ui_track((uint32_t)clamp32((int32_t)sk_sel + (n > 0 ? 1 : -1), 0, (int32_t)NTRACK - 1));
        }
    }
    n = panel_enc(EN_SELECT);
    if (n && !ui.dx_ask) {
        int32_t d = n > 0 ? 1 : -1;
        if (ui.page == PG_HOME) {
            int32_t nb = (int32_t)(sk_len(&sk_pat[sk_shown()], sk_sel) + 15u) / 16;
            ui.bar = (uint8_t)clamp32((int32_t)ui.bar + d, 0, nb - 1);
            if (ui_wr() && ui.st / 16u != ui.bar)
                ui.st = (uint8_t)(ui.bar * 16u);
            ui.held = -1;
        } else if (ui.page == PG_SOUND) {
            ui.row = (uint8_t)clamp32((int32_t)ui.row + d, 0, (int32_t)ui_rows() - 1);
        } else if (ui.page == PG_FX) {
            ui.fxrow = (uint8_t)clamp32((int32_t)ui.fxrow + d, 0, 3);
        } else if (ui.page == PG_PROJ) {
            ui.slot = (uint8_t)clamp32((int32_t)ui.slot + d, 0, (int32_t)PROJ_NLOG - 1);
            ui.new_ask = ui.load_ask = ui.over_ask = 0;
        }
    }
    n = panel_enc(EN_PRESET);
    if (n && !ui.dx_ask) {
        if (ui.page == PG_PROJ) {
            ui.slot = (uint8_t)clamp32((int32_t)ui.slot + (n > 0 ? 1 : -1), 0, (int32_t)PROJ_NLOG - 1);
            ui.new_ask = ui.load_ask = ui.over_ask = 0;
        } else if (ui_wr()) {
            ui_cursor(n);
        } else if (sk_a3(sk_sel)) {
            if (ui.held >= 0) {
                sk_pitch(sk_sel, (uint32_t)ui.held, n);
                ui.held_used = 1;
            } else if (ui_steps()) {
                ui_message("HOLD A STEP: ITS NOTE");
            }
        } else if (ui.page == PG_HOME || ui.page == PG_SOUND || ui.page == PG_MIX) {
            int32_t i;
            for (i = n < -8 ? -8 : n > 8 ? 8 : n; i; i += i > 0 ? -1 : 1)
                sk_pre_turn(sk_sel, i > 0 ? 1 : -1);
            sk_hear(sk_sel, SK_NOTE, SK_VDEF);
            ui.pre_show = 1;
            ui.pre_ms = fm1_ms;
            ui.held_used = 1;
        }
    }
    for (k = 0; k < 4u; k++) {
        uint16_t kn[4];
        n = panel_enc(EN_K1 + k);
        if (!n || ui.dx_ask)
            continue;
        ui_knobs(kn);
        if (ui.shift)
            ui.shift_used = 1;
        if (kn[k] == KN_NONE)
            continue;
        if (ui.held >= 0)
            ui.held_used = 1;                        /* (a hold, not a tap) */
        kn_turn(kn[k], sk_sel, n, ui_fast(k));
        ui.hot = (uint8_t)(k + 1u);
        ui.hot_ms = fm1_ms;
        if (kn[k] == KX(X_LEN)) {                    /* (shortened: the bar and WRITE's step inside it) */
            uint32_t L = sk_len(&sk_pat[sk_shown()], sk_sel);
            if (ui.bar * 16u >= L)
                ui.bar = (uint8_t)((L - 1u) / 16u);
            if (ui.st >= L)
                ui.st = 0;
            if (ui.held >= (int32_t)L)
                ui.held = -1;
        }
    }
    {   /* what the pattern's change (the audio interrupt's) may have left outside */
        uint32_t L = sk_len(&sk_pat[sk_shown()], sk_sel);
        if (ui.bar * 16u >= L)
            ui.bar = 0;
        if (ui.st >= L)
            ui.st = 0;
        if (ui.held >= (int32_t)L)
            ui.held = -1;
    }
    if (ui.save_pend && !sk.running)
        ui_save(ui.save_pend - 1u);
    if (pj.auto_err) {
        ui_msg(pj.auto_err == -7 ? "SESSION UNREADABLE: NEW" : "AUTOSAVE FAILED", 3000);
        pj.auto_err = 0;
    }
    if (ui.hot && fm1_ms - ui.hot_ms > 1200u)
        ui.hot = 0;
    if (ui.pre_show && fm1_ms - ui.pre_ms > 2500u)
        ui.pre_show = 0;
}

/* ---------------------------------------------------------------- LEDs --- */
#define LED_PLAY_GREEN ((8u << 3) | 1u)              /* (as Elixir has it: the PLAY button's green) */
#define UI_LEDS 1u
static void led_put(uint8_t *l, uint32_t id, int on)
{
    uint32_t c, r;
    if (!on)
        return;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id)
                l[c] |= (uint8_t)(1u << r);
}
static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0}, nm[FM1_NCOL] = {0};
    static const uint8_t PB[7] = {B_HOME, B_EDIT, B_GLO, B_FX, B_SEQ, B_SAVE, B_ARP};
    const sk_pat_t *p = &sk_pat[sk_shown()];
    uint32_t k, t = sk_sel, L = sk_len(p, t), c;
    if (fm1_led_anim_on())
        return;
    for (k = 0; k < 16u; k++) {
        uint32_t id = 14u + WHITE_KEY[k], s = ui.bar * 16u + k;
        if (ui.seq || ui.page == PG_PAT) {           /* the patterns: lit the one that plays, breathing the next */
            led_put(nl, id, k == sk.pat);
            led_put(nb, id, k == sk.next);
            led_put(nd, id, pat_used(&sk_pat[k]));
        } else if (ui_wr()) {                        /* a keyboard: all of it, the step's note lit */
            led_put(nl, id, (p->v[t][ui.st] & SK_ON) && (p->n[t][ui.st] & 0x7F) == 53 + WHITE_KEY[k] + 12 * ui.oct);
            led_put(nd, id, 1);
        } else if (ui_steps() && s < L) {
            uint32_t on = p->v[t][s] & SK_ON, play = sk.running && sk.play[t] == s;
            led_put(nl, id, on != 0u && !play);
            led_put(nb, id, 0);
            led_put(nl, id, !on && play);            /* (the step that plays: the other way round) */
            led_put(nm, id, on && play);
            led_put(nd, id, 1);
        }
    }
    for (k = 0; k < 11u; k++) {
        uint32_t id = 14u + BLACK_KEY[k];
        if (ui.seq) {
            led_put(nl, id, k < 6u && ui.page != PG_PROJ && ui.page != PG_INFO);
        } else if (ui_wr()) {
            led_put(nl, id, (p->v[t][ui.st] & SK_ON) && (p->n[t][ui.st] & 0x7F) == 53 + BLACK_KEY[k] + 12 * ui.oct);
            led_put(nd, id, 1);
        } else if (k < NTRACK) {
            int muted = (sg.mute >> k) & 1;
            if (ui.shift || ui.page == PG_MIX) {     /* (the mutes: lit, the tracks that play; the chosen one breathing) */
                led_put(nl, id, !muted && !(ui.page == PG_MIX && !ui.shift && k == t));
                led_put(nb, id, ui.page == PG_MIX && !ui.shift && k == t);
            } else {
                led_put(nl, id, k == t);
                led_put(nb, id, ui.copy_src == k + 1u);
                led_put(nd, id, !muted);
            }
        } else {
            led_put(nd, id, ui.page == PG_HOME);
        }
    }
    for (k = 0; k < NB; k++)
        if (k != B_PLAY || !sk.running)
            led_put(nd, panel.btn[k], 1);
    led_put(nl, panel.btn[PB[ui.page == PG_HOME ? 0 : ui.page == PG_SOUND ? 1 : ui.page == PG_MIX ? 2 : ui.page == PG_FX ? 3
                             : ui.page == PG_PAT ? 4 : ui.page == PG_PROJ ? 5 : 6]], 1);
    led_put(nl, panel.btn[B_REC], ui_wr());
    led_put(nl, panel.btn[B_ENV], ui.mod == 1u);
    led_put(nl, panel.btn[B_SCL], ui.mod == 2u);
    led_put(nl, panel.btn[B_LFO], sk_a3(t) && a3_kn[sk_trk_v[t]][A3K_WAVE]);
    led_put(nl, panel.btn[B_OCTDN], ui.shift);
    led_put(nl, panel.btn[B_OCTUP], ui.copy);
    led_put(nb, panel.btn[B_OCTUP], ui.clear_ask || ui.new_ask || ui.load_ask || ui.dx_ask || (ui.page == PG_PROJ && proj_exists(ui.slot)));
    led_put(nb, panel.btn[B_SAVE], ui.save_pend || ui.over_ask);
    for (c = 0; c < FM1_NCOL; c++) {
        nl[c] &= (uint8_t)~nb[c];
        nm[c] &= (uint8_t)~(nl[c] | nb[c]);
        nd[c] &= (uint8_t)~(nl[c] | nb[c] | nm[c]);
    }
    if (sk.running && ((sk.gstep - 1u) & 3u) == 0u) {   /* PLAY: green, off on each beat's first step */
        ;
    } else if (sk.running) {
        nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
    }
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = nb[c];
        fm1_led_mid[c] = nm[c];
        fm1_led[c] = nl[c];
    }
}
