#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""FMOnAcid: the streaming TB-303 voice (firmware/src/acid303.c) against the OCTA303 vFable model it was ported from.

python3 tools/fmonacid/check_acid303.py <model_v7 dir> <acid303_test binary> [wav out dir]

Renders the same events through the model (o3model.render_engine, the integer control step) and through the firmware's
voice (tests/acid303_test.c) and counts the samples that differ.  The threshold, written before the first run: 0.
The model's directory is tools/octa303/model_v7 of braikomarko-hub/octabam (branch octa303_optimus_23); it needs
libo3k.so built from its o3k.c (O3K_LIB).  Code written by Claude (Anthropic) for Marko Brajkovic."""
import os, sys, subprocess, tempfile, random
import numpy as np
MV, EXE = sys.argv[1], sys.argv[2]
WAVDIR = sys.argv[3] if len(sys.argv) > 3 else None
os.environ['O3_PARAMS'] = os.path.join(MV, 'leggi_A_v5.json')
sys.path.insert(0, MV)
import o3model as m
FS = 44100.0
KIDX = dict(cut=0, res=1, env=2, dec=3, accv=4, slid=5)
q24 = lambda st: int(np.floor(st * 16777216.0 + 0.5))

def both(ev):
    """ev: an o3model event dict (dfon 0).  Returns (model y, voice y)."""
    e = dict(m.EV_DEFAULT); e.update(ev)
    ref = m.render_engine(ev, cs='int')
    inc0 = int(np.floor(float(e['freq_hz']) / FS * 4294967296.0))
    L = []                                            # (sample, order, text)
    for k, i in KIDX.items(): L.append((0, 0, 'knob %d %d' % (i, e[k])))
    L.append((0, 1, 'note 0 %d %d %d' % (e['acc'], 1 if e['acc'] > 0 else 0, e['wave'])))
    for t, kd in e['knobs']:
        for k, v in kd.items(): L.append((int(t), 0, 'knob %d %d' % (KIDX[k], v)))
    for r in e['retrig']:
        t, a, st = (r + (0.0,))[:3] if len(r) < 3 else r
        L.append((int(t), 1, 'note %d %d %d %d' % (q24(st), a, 1 if a > 0 else 0, e['wave'])))
    for t, st in e['slides']: L.append((int(t), 2, 'slide %d' % q24(st)))
    go = e['gate_off']; go = [] if go is None else ([go] if np.isscalar(go) else list(go))
    for t in go: L.append((int(t), 3, 'off'))
    L.sort(key=lambda x: (x[0], x[1]))
    with tempfile.TemporaryDirectory() as d:
        sc, raw = os.path.join(d, 's.txt'), os.path.join(d, 'o.raw')
        open(sc, 'w').write('base %d\n' % inc0 + ''.join('%d %s\n' % (t, x) for t, _, x in L) + '%d end\n' % int(e['nsamp']))
        subprocess.run([EXE, sc, raw], check=True)
        out = np.fromfile(raw, np.int32)
    return ref, out

def pattern(rng, bpm=130.0, steps=32, wave=0):
    """a 303 line as the shell would play it: a START per step, the gate's end at half a step, or a slide into the
    next step (no gate's end, no START: the pitch glides)."""
    sp = 60.0 / bpm / 4.0 * FS
    notes = [0, 0, 12, 0, 3, 0, 7, 10, 0, -12, 0, 12, 5, 0, 3, 0]
    ev = dict(cut=rng.randrange(20, 110), res=rng.randrange(40, 128), env=rng.randrange(30, 128), dec=rng.randrange(0, 128),
              accv=64, slid=0, wave=wave, acc=0, nsamp=int(sp * steps) + 4000)
    retrig, slides, gate, knobs = [], [], [], []
    slid_prev = False
    for i in range(steps):
        t = int(round(i * sp)); st = float(notes[i % 16] if rng.random() < 0.7 else rng.choice([0, 3, 5, 7, 10, 12, -12]))
        if rng.random() < 0.15 and not slid_prev and i:   # a rest
            continue
        acc = rng.choice([0, 0, 0, 100, 127, 64])
        if slid_prev: slides.append((t, st))
        elif i == 0: ev['acc'] = acc
        else: retrig.append((t, acc, st))
        slid_prev = rng.random() < 0.25 and i < steps - 1
        if not slid_prev: gate.append(int(round((i + 0.5) * sp)))
        if rng.random() < 0.3: knobs.append((t + rng.randrange(1, 900), {rng.choice(['cut', 'res', 'env', 'dec']): rng.randrange(0, 128)}))
    ev.update(retrig=retrig, slides=slides, gate_off=gate, knobs=knobs)
    return ev

def main():
    cases = []
    for wave in (0, 1, 4, 5):
        for acc in (0, 127):
            for cut, res, env, dec in ((64, 64, 64, 64), (0, 127, 127, 0), (127, 0, 0, 127), (40, 110, 100, 30), (90, 127, 64, 100)):
                cases.append(('note w%d a%d c%d r%d e%d d%d' % (wave, acc, cut, res, env, dec),
                              dict(wave=wave, acc=acc, cut=cut, res=res, env=env, dec=dec, nsamp=33075, gate_off=11025)))
    for f in (32.70, 65.62, 261.63, 1046.5):
        cases.append(('note %.1f Hz' % f, dict(freq_hz=f, res=100, acc=100, nsamp=22050)))
    for seed in range(12):
        cases.append(('pattern seed %d' % seed, pattern(random.Random(seed), wave=seed % 2, bpm=110 + 10 * (seed % 5))))
    bad = tot = 0
    for name, ev in cases:
        ref, out = both(ev)
        n = int(np.count_nonzero(ref != out)) if len(ref) == len(out) else max(len(ref), len(out))
        tot += len(ref); bad += n
        if n: print('DIFFER %-34s %d of %d (first at %d)' % (name, n, len(ref), int(np.argmax(ref != out)) if len(ref) == len(out) else -1))
    print('acid303: %d cases, %d samples, %d different (peak |y| of the last case %d)' % (len(cases), tot, bad, int(np.abs(out).max())))
    if WAVDIR:                                        # a listening take: seed 3's pattern twice as long, the shell's output at DRIV 0
        import wave as W
        ev = pattern(random.Random(3), steps=64, bpm=130)
        ref, out = both(ev)
        pcm = m.o3_out_driv0(out).astype('<i2')
        w = W.open(os.path.join(WAVDIR, 'acid303_line.wav'), 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(44100)
        w.writeframes(pcm.tobytes()); w.close()
        print('wav: %d samples, different from the model: %d' % (len(out), int(np.count_nonzero(ref != out))))
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
