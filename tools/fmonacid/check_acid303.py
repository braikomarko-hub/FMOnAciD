#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""FMOnAcid: the streaming TB-303 voice (firmware/src/acid303.c) against the OCTA303 vFable model it was ported from.

python3 tools/fmonacid/check_acid303.py <model_v7 dir> <acid303_test binary> [wav out dir]
python3 tools/fmonacid/check_acid303.py <model_v7 dir> - seq <events.txt> <y.raw>      (tests/acid303_seq_test.c)

Renders the same events through the model (o3model.render_engine, the integer control step) and through the firmware's
voice (tests/acid303_test.c) and counts the samples that differ.  The threshold, written before the first run: 0.
The model's directory is tools/octa303/model_v7 of braikomarko-hub/octabam (branch octa303_optimus_23); it needs
libo3k.so built from its o3k.c (O3K_LIB).  Code written by Claude (Anthropic) for Marko Brajkovic."""
import os, sys, subprocess, tempfile, random
import numpy as np
MV, EXE = sys.argv[1], sys.argv[2]
WAVDIR = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != 'seq' else None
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
    L.append((0, 0, 'poct %d' % int(np.floor(np.log2(float(e['freq_hz']) / m.C3_HZ) * 16777216.0 + 0.5))))
    for j, v in enumerate(e['df']): L.append((0, 0, 'knob %d %d' % (6 + j, v)))   # dEVILish's twelve, then its switch
    L.append((0, 0, 'knob 18 %d' % e['dfon']))
    L.append((0, 1, 'note 0 %d %d %d' % (e['acc'], 1 if e['acc'] > 0 else 0, e['wave'])))
    for t, kd in e['knobs']:
        for k, v in kd.items():
            if k == 'df':
                for j, x in enumerate(v): L.append((int(t), 0, 'knob %d %d' % (6 + j, x)))
            elif k == 'dfon': L.append((int(t), 0, 'knob 18 %d' % v))
            else: L.append((int(t), 0, 'knob %d %d' % (KIDX[k], v)))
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

def seq(evf, rawf):
    """the events and samples tests/acid303_seq_test.c tapped from Elixir's sequencer, against the model fed the same
    events at the same positions.  Threshold (written first): 0 samples different; the last second silent."""
    y = np.fromfile(rawf, np.int32)
    E = [tuple(int(x) for x in l.split()) for l in open(evf) if l.strip()]
    first = next(i for i, e in enumerate(E) if e[1] == 0)
    t0 = E[first][0]
    names = {v: k for k, v in KIDX.items()}
    ev = dict(freq_hz=65.40639132514966, retrig=[], slides=[], gate_off=[], knobs=[], dfon=0, df=list(m.DF_NEUTRAL))
    def knob(d, i, v):                                # 0..5 the six; 6..17 dEVILish's twelve; 18 its switch
        if i < 6: d[names[i]] = v
        elif i < 18: d['df'] = list(d['df']); d['df'][i - 6] = v
        else: d['dfon'] = v
    for e in E[:first]:                               # the knobs as they stand at the first note
        if e[1] == 3: knob(ev, e[2], e[3])
    cur = dict(df=list(ev['df']), dfon=ev['dfon'])
    assert E[first][2] == 0, 'the first note must be the base note (the model starts at pitch 0)'
    ev['acc'] = E[first][3]; ev['wave'] = E[first][5]
    assert (ev['acc'] > 0) == bool(E[first][4])
    dropped = 0
    rest = E[first + 1:]
    for i, e in enumerate(rest):
        t = e[0] - t0
        if e[1] == 0:
            assert e[5] == ev['wave'] and (e[3] > 0) == bool(e[4])
            ev['retrig'].append((t, e[3], e[2] / 16777216.0))
        elif e[1] == 1: ev['slides'].append((t, e[2] / 16777216.0))
        elif e[1] == 2:
            if any(x[0] == e[0] and x[1] == 0 for x in rest[i + 1:]):   # a note after it at the same position reopens
                dropped += 1
            else: ev['gate_off'].append(t)
        elif e[1] == 3 and t == 0:                    # with the first note, before its control step: the start's
            knob(ev, e[2], e[3]); knob(cur, e[2], e[3])
        elif e[1] == 3:
            kd = {}
            knob(cur, e[2], e[3])
            if e[2] < 6: kd[names[e[2]]] = e[3]
            kd['df'] = list(cur['df']); kd['dfon'] = cur['dfon']
            ev['knobs'].append((t, kd))
    assert all(t > 0 for t, _ in ev['knobs'])
    ev['nsamp'] = len(y) - t0
    ref = m.render_engine(ev, cs='int')
    out = y[t0:]
    bad = int(np.count_nonzero(ref != out))
    tail = int(np.abs(out[-44100:]).max())
    print('acid303 seq: first note at %d, %d notes, %d slides, %d gate ends (%d dropped: a note at the same position), '
          '%d knob moves; dEVILish at the start %s %s' % (t0, 1 + len(ev['retrig']), len(ev['slides']), len(ev['gate_off']),
                                                         dropped, len(ev['knobs']), 'on' if ev['dfon'] else 'off', ev['df']))
    print('acid303 seq: %d samples, %d different; before the first note max |y| %d; last second max |y| %d; peak %d'
          % (len(out), bad, int(np.abs(y[:t0]).max()) if t0 else 0, tail, int(np.abs(out).max())))
    return 1 if bad or tail else 0

def main():
    if len(sys.argv) > 4 and sys.argv[3] == 'seq':
        return seq(sys.argv[4], sys.argv[5])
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
    # dEVILish (the threshold, written before the first run: 0 different): each knob alone at several values on a
    # pattern, the selects' every value, everything at once, and the knobs moved while the pattern plays
    N = list(m.DF_NEUTRAL)
    def dfv(**kw):
        d = list(N)
        for k, v in kw.items(): d[DFI[k]] = v
        return d
    DFI = dict(ovdr=0, fm=1, trck=2, vdec=3, slid=4, adec=5, satk=6, swp=7, spd=8, muff=9, cutx=10, envx=11)
    ndf = len(cases)
    for k, vals in (('ovdr', (0, 10, 24, 26, 40, 64, 100, 127)), ('fm', (1, 30, 64, 127)), ('trck', (1, 40, 90, 127)),
                    ('vdec', (0, 30, 65, 100, 127)), ('slid', (1, 60, 127)), ('adec', (0, 49, 51, 127)), ('satk', (1, 64, 127)),
                    ('swp', (1, 2)), ('spd', (0, 2)), ('muff', (1, 2)), ('cutx', (1,)), ('envx', (1,))):
        for i, v in enumerate(vals):
            ev = pattern(random.Random(100 + i), wave=i % 2, bpm=125)
            ev.update(dfon=1, df=dfv(**{k: v}))
            cases.append(('dEVILish %s %d' % (k, v), ev))
    for seed in range(16):
        rng = random.Random(500 + seed)
        ev = pattern(rng, wave=seed % 2, bpm=100 + 8 * (seed % 6), steps=48)
        d = [rng.randrange(0, 128) for _ in range(7)] + [rng.randrange(0, 3) for _ in range(3)] + [rng.randrange(0, 2) for _ in range(2)]
        ev.update(dfon=1, df=d)
        kn = list(ev['knobs'])
        cur = list(d)
        for _ in range(10):                           # the knobs moved while it plays, the switch too
            j = rng.randrange(0, 12)
            cur = list(cur); cur[j] = rng.randrange(0, 128) if j < 7 else rng.randrange(0, 3 if j < 10 else 2)
            kn.append((rng.randrange(2000, ev['nsamp'] - 2000), {'df': list(cur)}))
        if seed % 4 == 0:
            kn.append((ev['nsamp'] // 2, {'dfon': 0})); kn.append((ev['nsamp'] * 3 // 4, {'dfon': 1}))
        kn.sort(key=lambda x: x[0])
        fix, cur, on = [], list(d), 1                 # (a knob event carries the whole state: make each row whole)
        for t, kd in kn:
            if 'df' in kd: cur = list(kd['df'])
            if 'dfon' in kd: on = kd['dfon']
            kd = dict(kd); kd['df'] = list(cur); kd['dfon'] = on
            fix.append((t, kd))
        ev['knobs'] = fix
        cases.append(('dEVILish all, moving, seed %d' % seed, ev))
    for f in (32.70, 130.8128, 523.25):
        cases.append(('dEVILish TRCK at %.1f Hz' % f, dict(freq_hz=f, res=110, acc=100, nsamp=22050, dfon=1, df=dfv(trck=100, swp=1))))
    bad = tot = 0
    for name, ev in cases:
        ref, out = both(ev)
        n = int(np.count_nonzero(ref != out)) if len(ref) == len(out) else max(len(ref), len(out))
        tot += len(ref); bad += n
        if n: print('DIFFER %-34s %d of %d (first at %d)' % (name, n, len(ref), int(np.argmax(ref != out)) if len(ref) == len(out) else -1))
    print('acid303: %d cases (%d with dEVILish), %d samples, %d different (peak |y| of the last case %d)'
          % (len(cases), len(cases) - ndf, tot, bad, int(np.abs(out).max())))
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
