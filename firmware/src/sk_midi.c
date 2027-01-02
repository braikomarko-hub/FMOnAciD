/* SPDX-License-Identifier: GPL-3.0-only */
/* SkiZzo: MIDI, USB and the TRS jack. In: clock, start, continue, stop (the tempo knob at MIDI), notes on channels 1 to 8
 * (tracks T1 to T8). Out: clock, start and stop when the tempo is its own.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
static void midi_rt(uint32_t st) { midi_out_event(0xFu | st << 8); }
static void midi_note_in(uint32_t t, uint32_t note, uint32_t vel)
{
    if (t >= NTRACK)
        return;
    if (!vel) {
        if (sk.mkey[t] == note + 1u) {
            sk.mkey[t] = 0;
            voice_hold(t, 0);
        }
        return;
    }
    if ((sg.mute >> t) & 1u)
        return;
    sk.hear_left[t] = 0;
    if (sk_a3(t)) {
        uint32_t key = note;
        note = (uint32_t)clamp32((int32_t)note, (int32_t)A3_NOTE_LO, (int32_t)(A3_NOTE_LO + A3_NOTE_N - 1u));
        if (sk.mkey[t]) {                            /* (a key still held: a slide) */
            voice_legato(t, note);
        } else {
            a3_accent[sk_trk_v[t]] = vel >= SK_ACCV;
            a3_owned[sk_trk_v[t]] = 1;
            voice_trigger(t, SK_VDEF, note);
        }
        note = key;
    } else {
        voice_trigger(t, vel, note);
    }
    sk.glen[t] = 0;                                  /* (the key holds it, not the sequencer) */
    sk.tie &= (uint8_t)~(1u << t);
    sk.mkey[t] = (uint8_t)(note + 1u);
}
static void midi_message(uint32_t pkt)
{
    uint32_t st = pkt >> 8 & 255u, d1 = pkt >> 16 & 127u, d2 = pkt >> 24 & 127u;
    switch (st) {
    case 0xF8u: sk_clock_in(); return;
    case 0xFAu:
    case 0xFBu:                                      /* (continue: from the top, as start: no song position kept) */
        if (sk.ext) {
            sk_start_isr();
            sk.acc_q16 = 0;                          /* (the first step with the first clock) */
        }
        return;
    case 0xFCu:
        if (sk.ext && sk.running)
            sk_stop_isr();
        return;
    default: break;
    }
    if ((st & 0xF0u) == 0x90u)
        midi_note_in(st & 15u, d1, d2);
    else if ((st & 0xF0u) == 0x80u)
        midi_note_in(st & 15u, d1, 0);
}
static void midi_service(void)
{
    if (midi_in_overflow) {                          /* (a broken stream: dropped, what it held let go) */
        uint32_t t;
        mi_r = mi_w;
        midi_in_overflow = 0;
        for (t = 0; t < NTRACK; t++)
            if (sk.mkey[t]) {
                sk.mkey[t] = 0;
                voice_hold(t, 0);
            }
        return;
    }
    while (mi_r != mi_w) {
        uint32_t pkt;
        RING_PUBLISH();
        pkt = midi_in_q[mi_r % MQ];
        RING_PUBLISH();
        mi_r++;
        midi_message(pkt);
    }
}
