/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: the projects in the flash: four of the user's and the session, saved by itself. The place is Elixir's
 * (0x97000, six slots of 48 KiB, a project written where no current one is, its header last: torn anywhere, the one
 * before stays); the contents are SkiZzo's own ("SKZ1"). Elixir's library (0xEA000) and settings (0xFC000) are never
 * touched. Another firmware's projects found there lock the flash until the user has answered on the screen.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#define PROJ_BASE 0x97000u
#define PROJ_SLOT 0xC000u
#define PROJ_NPHYS 6u
#define PROJ_USER 4u
#define PROJ_AUTO 4u
#define PROJ_NLOG 5u
#define PROJ_MAGIC 0x315A4B53u                       /* "SKZ1" */
#define PROJ_VERSION 1u
#define PROJ_OFF 256u                                /* the contents, after the header's page */
typedef struct {
    uint32_t magic;
    uint16_t version, logical;
    uint32_t seq, len, crc, bpm, npat;               /* (the tempo, the patterns written: for the list) */
    uint32_t n303, rsv[3];
    uint32_t hcrc;
} proj_hdr_t;
_Static_assert(sizeof(proj_hdr_t) == 48u, "SkiZzo: a project's header");
static struct {
    int8_t phys[PROJ_NLOG];                          /* its newest copy, -1 none */
    uint32_t seq[PROJ_NLOG];
    uint16_t bpm[PROJ_NLOG];
    uint8_t npat[PROJ_NLOG];
    uint8_t cur;                                     /* the project open: SAVE's; 255 none yet */
    uint32_t stamp;                                  /* the writes counted, over all the projects: the last one is the newest */
    uint8_t newest;                                  /* .. whose it is */
    uint32_t cur_sig;                                /* .. as it is in the flash (session_sig) */
    uint32_t saved_sig, last_sig, failed_sig, sig_ms, idle_since;
    int8_t auto_err;
} pj;
static uint8_t fx_found;                             /* another firmware's projects: bit i, physical slot i */

/* ------------------------------------------------- what is saved --- */
static uint8_t sk_sel;                               /* the track chosen (sk_ui.c shows it) */
typedef struct { void *p; uint32_t n; } sk_chunk_t;
static uint8_t sk_ms[8];                             /* machine of each voice, as saved */
static const sk_chunk_t SK_SAVE[] = {
    {sk_pat, sizeof sk_pat}, {par_bk, sizeof par_bk}, {a3_kn, sizeof a3_kn}, {a3_oth, sizeof a3_oth}, {sk_ms, sizeof sk_ms},
    {rk, RK_N}, {sk_pre, sizeof sk_pre}, {sk_ed, sizeof sk_ed}, {&sg, sizeof sg}, {&sk_sel, 1}};
#define SK_NSAVE (sizeof SK_SAVE / sizeof SK_SAVE[0])
#define SK_SAVE_LEN ((uint32_t)(sizeof sk_pat + sizeof par_bk + sizeof a3_kn + sizeof a3_oth + sizeof sk_ms + RK_N + \
                                sizeof sk_pre + sizeof sk_ed + sizeof sg + 1u))
_Static_assert(sizeof(sk_pat_t) * SK_NPAT + 2u * NPAR + 8u * 64u < PROJ_SLOT - PROJ_OFF, "SkiZzo: a project fits its slot");
static void sk_ms_take(void)
{
    uint32_t v;
    for (v = 0; v < 8u; v++)
        sk_ms[v] = a3_on[v];
    sg.pat = sk.pat;
}
static uint32_t session_sig(void)                    /* changed since? (the track and the pattern shown, the mutes don't count) */
{
    uint32_t h = 2166136261u, i, j;                  /* (sk_pre, sk_ed: what the sounds are called, not what they are: in) */
    for (i = 0; i < SK_NSAVE; i++) {
        const uint8_t *p = SK_SAVE[i].p;
        if (SK_SAVE[i].p == (void *)&sk_sel || SK_SAVE[i].p == (void *)&sg)
            continue;
        if (SK_SAVE[i].p == (void *)sk_ms)
            p = a3_on;
        for (j = 0; j < SK_SAVE[i].n; j++)
            h = (h ^ p[j]) * 16777619u;
    }
    h = (h ^ sg.bpm) * 16777619u;
    h = (h ^ (sg.swing | (uint32_t)sg.pump << 8 | (uint32_t)sg.comp << 16 | (uint32_t)sg.mvol << 24)) * 16777619u;
    return h;
}

/* ------------------------------------------------------ the flash --- */
static uint32_t phys_base(uint32_t ph) { return PROJ_BASE + ph * PROJ_SLOT; }
static int hdr_read(uint32_t ph, proj_hdr_t *h)
{
    return st_read(phys_base(ph), h, sizeof *h) || h->magic != PROJ_MAGIC || h->version != PROJ_VERSION ||
                   h->logical >= PROJ_NLOG || h->len != SK_SAVE_LEN || h->hcrc != st_crc32(h, sizeof *h - 4u) ? -1 : 0;
}
static uint32_t fx_scan(void)                        /* Elixir's, FMOnAcid's, Wyrd's projects */
{
    static const uint32_t M[3] = {0x4A52504Bu, 0x33414D46u, 0x44525957u};   /* "KPRJ", "FMA3", "WYRD" */
    uint32_t ph, i, w, r = 0;
    for (ph = 0; ph < PROJ_NPHYS; ph++) {
        if (st_read(phys_base(ph), &w, 4))
            continue;
        for (i = 0; i < 3u; i++)
            if (w == M[i])
                r |= 1u << ph;
        if (w == PROJ_MAGIC) {                       /* (SkiZzo's, whole, of a version this one can't read: kept too) */
            proj_hdr_t h;
            if (!st_read(phys_base(ph), &h, sizeof h) && h.hcrc == st_crc32(&h, sizeof h - 4u) &&
                (h.version != PROJ_VERSION || h.len != SK_SAVE_LEN))
                r |= 1u << ph;
        }
    }
    return r;
}
static void proj_scan(void)
{
    uint32_t ph, l;
    for (l = 0; l < PROJ_NLOG; l++) {
        pj.phys[l] = -1;
        pj.seq[l] = pj.bpm[l] = pj.npat[l] = 0;
    }
    pj.stamp = 0;
    pj.newest = 255;
    if (!flash_ok)
        return;
    for (ph = 0; ph < PROJ_NPHYS; ph++) {
        proj_hdr_t h;
        if (hdr_read(ph, &h))
            continue;
        if (pj.newest == 255u || (int32_t)(h.rsv[2] - pj.stamp) > 0) {
            pj.stamp = h.rsv[2];
            pj.newest = (uint8_t)h.logical;
        }
        l = h.logical;
        if (pj.phys[l] < 0 || (int32_t)(h.seq - pj.seq[l]) > 0) {
            pj.phys[l] = (int8_t)ph;
            pj.seq[l] = h.seq;
            pj.bpm[l] = (uint16_t)h.bpm;
            pj.npat[l] = (uint8_t)h.npat;
        }
    }
}
static int proj_exists(uint32_t l) { return l < PROJ_NLOG && pj.phys[l] >= 0; }

static uint8_t pw_buf[256];
static uint32_t pw_n, pw_at, pw_crc;
static int pw_err;
static void pw_flush(void)
{
    uint32_t n = pw_n;
    pw_n = 0;                                        /* (after an error too: the buffer is taken anyway) */
    if (!n || pw_err)
        return;
    while (n & 3u)
        pw_buf[n++] = 0xFF;
    if (st_prog(pw_at, pw_buf, n))
        pw_err = -4;
    pw_at += n;
}
static int pat_used(const sk_pat_t *p)
{
    uint32_t t, s;
    for (t = 0; t < NTRACK; t++)
        for (s = 0; s < SK_NSTEP; s++)
            if (p->v[t][s] & SK_ON)
                return 1;
    return 0;
}
static int proj_write(uint32_t l)
{
    uint32_t ph, i, j, off, used = 0, target = PROJ_NPHYS;
    proj_hdr_t h;
    if (data_locked)
        return ST_LOCKED;
    if (!flash_ok || l >= PROJ_NLOG)
        return -1;
    for (i = 0; i < PROJ_NLOG; i++)
        if (pj.phys[i] >= 0)
            used |= 1u << pj.phys[i];
    for (ph = 0; ph < PROJ_NPHYS && target == PROJ_NPHYS; ph++)
        if (!((used >> ph) & 1u))
            target = ph;
    if (target == PROJ_NPHYS)
        return -2;
    sk_ms_take();
    for (off = 0; off < PROJ_OFF + SK_SAVE_LEN; off += 4096u) {   /* (the header's sector first) */
        fm1_wdt_feed();
        if (st_erase(phys_base(target) + off))
            return -3;
    }
    pw_at = phys_base(target) + PROJ_OFF;
    pw_n = 0;
    pw_err = 0;
    pw_crc = 0xFFFFFFFFu;
    for (i = 0; i < SK_NSAVE; i++) {
        const uint8_t *p = SK_SAVE[i].p;
        for (j = 0; j < SK_SAVE[i].n; j++) {
            pw_buf[pw_n++] = p[j];
            if (pw_n == sizeof pw_buf) {
                pw_crc = st_crc32_add(pw_crc, pw_buf, pw_n);
                pw_flush();
            }
        }
    }
    pw_crc = st_crc32_add(pw_crc, pw_buf, pw_n);
    pw_flush();
    if (pw_err)
        return pw_err;
    memset(&h, 0xFF, sizeof h);
    h.magic = PROJ_MAGIC;
    h.version = PROJ_VERSION;
    h.logical = (uint16_t)l;
    h.seq = pj.seq[l] + 1u;
    h.len = SK_SAVE_LEN;
    h.crc = ~pw_crc;
    h.bpm = sg.bpm;
    h.n303 = sk_n303();
    for (i = h.npat = 0; i < SK_NPAT; i++)
        h.npat += (uint32_t)pat_used(&sk_pat[i]);
    h.rsv[2] = pj.stamp + 1u;
    if (l == PROJ_AUTO) {                            /* (the session knows whose it is) */
        h.rsv[0] = pj.cur;
        h.rsv[1] = pj.cur_sig;
    }
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if (st_prog(phys_base(target), &h, sizeof h))
        return -5;
    proj_scan();
    return pj.phys[l] == (int8_t)target ? 0 : -6;
}
static uint8_t sk_up;                                /* the audio runs (ui_boot): only then can flash_hush wait for it */
static void sk_hush(int on)
{
    if (sk_up && on)
        flash_hush();
    else
        flash_unhush();
}
static int proj_save(uint32_t l)                     /* (stopped: the erases hold the audio) */
{
    int rc;
    flash_hush();
    rc = proj_write(l);
    flash_unhush();
    if (!rc && l < PROJ_USER) {
        pj.cur = (uint8_t)l;
        pj.cur_sig = session_sig();
    }
    return rc;
}

/* ------------------------------------------------------- loading --- */
static void sk_sane(void)                            /* every value in its range, whatever the flash held */
{
    uint32_t i, j, b, n = 0;
    for (i = 0; i < SK_NPAT; i++) {
        sk_pat_t *p = &sk_pat[i];
        for (j = 0; j < NTRACK; j++) {
            if (p->len[j] < 1u || p->len[j] > SK_NSTEP)
                p->len[j] = 16;
            for (b = 0; b < SK_NSTEP; b++)
                p->n[j][b] = (uint8_t)((p->n[j][b] & SK_SLD) | sk_nclamp(p->n[j][b] & 0x7F));
        }
        p->root %= 12u;
        p->scale = p->scale < NSCALE ? p->scale : 0u;
    }
    for (b = 0; b < 2u; b++)
        for (i = 0; i < NPAR; i++) {
            uint32_t m = sk_pmax(i);
            if (par_bk[b][i] > m)
                par_bk[b][i] = (uint8_t)m;
        }
    for (i = 0; i < 8u; i++) {
        for (j = 0; j < A3K_N; j++)
            if (a3_kn[i][j] > A3K_MAX[j])
                a3_kn[i][j] = A3K_MAX[j];
        a3_kn[i][A3K_DVON] = 0;
        for (j = 0; j < A3_NPOST; j++) {
            uint32_t m = sk_pmax(a3_pp(j, SK_SLOT[i]));
            if (a3_oth[i][j] > m)
                a3_oth[i][j] = (uint8_t)m;
        }
        sk_ms[i] = sk_ms[i] == 1u;
        n += sk_ms[i];
    }
    for (i = NTRACK; i-- && n > SK_303_MAX;)         /* (more 303s than this one plays: the last ones back to the LXR) */
        if (sk_ms[sk_trk_v[i]]) {
            uint32_t v = sk_trk_v[i];
            for (j = 0; j < A3_NPOST; j++) {
                uint8_t *q = &par_bk[SK_BANK(v)][a3_pp(j, SK_SLOT[v])], x = *q;
                *q = a3_oth[v][j];
                a3_oth[v][j] = x;
            }
            sk_ms[v] = 0;
            n--;
        }
    for (i = 0; i < RK_N; i++)
        if (rk[i] > RK_MAX[i])
            rk[i] = RK_MAX[i];
    sg.bpm = (uint16_t)clamp32(sg.bpm, SK_BPM_EXT, SK_BPM_MAX);
    sg.swing = (uint8_t)clamp32(sg.swing, 50, 80);
    sg.pump &= 127u;
    sg.comp &= 127u;
    sg.mvol &= 127u;
    sg.pat &= 15u;
    sk_sel = sk_sel < NTRACK ? sk_sel : 0u;
}
static void sk_state_on(void)                        /* the values just put in, heard (the audio interrupt held) */
{
    uint32_t v;
    for (v = 0; v < 8u; v++)
        a3v_set(v, sk_ms[v]);
    sk_unn = 0;
    memset(sk_my, 0, sizeof sk_my);
    out_vol = sg.mvol;
    sk_tempo_new = 1;
    sk_pat_start(sg.pat);
    sk_vis = sg.pat;
    rk_sync();
    snd_post_all();
    sk_all_b = 1;
}
static void proj_new(void)                           /* everything as new */
{
    if (sk.running)
        sk_stop();
    sk_hush(1);                                      /* (silent, not held: it takes a while) */
    sk_pats_init();
    sg.bpm = 130;
    sg.swing = 50;
    sg.pump = sg.comp = 0;
    sg.mvol = 127;
    sg.mute = sg.pat = 0;
    sk_sel = 0;
    sk_snd_new();
    sk_ms_take();
    sg.pat = 0;
    out_vol = sg.mvol;
    sk_unn = 0;
    sk_tempo_new = 1;
    lk_in();
    sk_pat_start(0);
    sk_vis = 0;
    lk_out();
    sk_hush(0);
    pj.cur = 255;                                    /* (SAVE finds it a place: never over the one that was open) */
    pj.cur_sig = session_sig();                      /* (nothing in it to lose yet) */
}
static int proj_load(uint32_t l)                     /* read through first (its CRC), then put in */
{
    uint32_t base, off, n, i, crc = 0xFFFFFFFFu;
    proj_hdr_t h;
    if (!flash_ok || !proj_exists(l) || hdr_read((uint32_t)pj.phys[l], &h))
        return -1;
    base = phys_base((uint32_t)pj.phys[l]) + PROJ_OFF;
    for (off = 0; off < h.len; off += n) {
        n = h.len - off > sizeof pw_buf ? sizeof pw_buf : h.len - off;
        if (st_read(base + off, pw_buf, n))
            return -2;
        crc = st_crc32_add(crc, pw_buf, n);
        fm1_wdt_feed();
    }
    if (~crc != h.crc)
        return -3;
    if (sk.running)
        sk_stop();
    sk_hush(1);                                      /* (silent while half of it is in) */
    for (i = 0, off = 0; i < SK_NSAVE; off += SK_SAVE[i].n, i++)
        if (st_read(base + off, SK_SAVE[i].p, SK_SAVE[i].n)) {
            sk_hush(0);
            proj_new();
            return -4;
        }
    lk_in();
    sk_sane();
    sk_state_on();
    lk_out();
    sk_hush(0);
    if (l < PROJ_USER) {
        pj.cur = (uint8_t)l;
        pj.cur_sig = session_sig();
    } else {
        pj.cur = h.rsv[0] < PROJ_USER ? (uint8_t)h.rsv[0] : 255u;
        pj.cur_sig = h.rsv[1];
    }
    return 0;
}

/* ------------------------------------------------- power-on, autosave --- */
static uint32_t auto_sig(void)                       /* what the session holds: all that, the mutes, whose it is */
{
    uint32_t h = (session_sig() ^ (sg.mute | ((uint32_t)pj.cur + 1u) << 8)) * 16777619u;
    return (h ^ pj.cur_sig) * 16777619u;
}
static void persist_boot(void)
{
    uint32_t f = irq_save();
    flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());
    irq_restore(f);
    pj.cur = 255;
    if (!flash_ok)
        return;
    fx_found = (uint8_t)fx_scan();
    data_locked = fx_found != 0;
    proj_scan();
}
static void session_boot(void)                       /* (before the audio) */
{
    proj_new();
    /* the last thing written is the last state: a project saved just before the power went is newer than the session */
    if (pj.newest < PROJ_NLOG && proj_load(pj.newest) && (pj.newest == PROJ_AUTO || !proj_exists(PROJ_AUTO) || proj_load(PROJ_AUTO)))
        pj.auto_err = -7;
    pj.saved_sig = pj.last_sig = auto_sig();
}
static int fx_erase(void)                            /* the user said so: the others' headers, so their projects */
{
    uint32_t ph;
    int rc = 0;
    data_locked = 0;
    flash_hush();
    for (ph = 0; ph < PROJ_NPHYS && !rc; ph++)
        if ((fx_found >> ph) & 1u)
            rc = st_erase(phys_base(ph));
    flash_unhush();
    fx_found = (uint8_t)fx_scan();
    data_locked = fx_found != 0;
    proj_scan();
    return rc ? rc : fx_found ? -1 : 0;
}
static void autosave_poll(void)                      /* stopped, quiet and left alone for 8 s after a change */
{
    uint32_t sig;
    int rc;
    if (!flash_ok || data_locked)
        return;
    if (sk.running) {
        pj.idle_since = fm1_ms;
        return;
    }
    if (fm1_ms - pj.sig_ms < 2000u)
        return;
    pj.sig_ms = fm1_ms;
    sig = auto_sig();
    if (sig == pj.saved_sig || sig == pj.failed_sig || sig != pj.last_sig) {
        pj.idle_since = fm1_ms;
        pj.last_sig = sig;
        return;
    }
    if (fm1_ms - pj.idle_since < 8000u || (quiet_blocks < FS / BLOCK / 2u && fm1_ms - pj.idle_since < 30000u))
        return;
    rc = proj_save(PROJ_AUTO);
    if (rc) {
        pj.failed_sig = sig;
        pj.auto_err = (int8_t)(rc < -127 ? -127 : rc);
    } else {
        pj.saved_sig = sig;
    }
    pj.idle_since = fm1_ms;
}
static void settings_poll(void) {}
