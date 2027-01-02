"""SkiZzo F2, PLAN.md 3: the events of a 303 line from SkiZzo's sequencer (a) and FMOnAcid's (b): the same, in the same order
(the times apart: FMOnAcid's gate is 13 ticks, as it takes one off in the hit's own tick; SkiZzo's is the 14 that were meant).
And SkiZzo's own times: every note on a step, every gate end 14 ticks after a step, to the block. Claude, for Marko."""
import sys
rd = lambda f: [tuple(map(int, l.split())) for l in open(f)]
a, b = rd(sys.argv[1]), rd(sys.argv[2])
if b and b[0][:2] == (0, 2): b = b[1:]               # (FMOnAcid's start lets every gate go first)
if a and a[0][:2] == (0, 2): a = a[1:]               # (.. and SkiZzo's)
ka, kb = [x[1:] for x in a if x[1] != 3], [x[1:] for x in b if x[1] != 3]
tk = int(44100 * 600 * 65536 // (int(sys.argv[3]) * 10 * 96)) / 65536
up = lambda x: -(-round(x * 65536) // (64 << 16)) * 64
stop = int(sys.argv[4]) * 64
m = min(len(ka), len(kb)) - 2                        # (STOP falls a block apart: one event more or less before it)
ok = ka[:m] == kb[:m] and abs(len(ka) - len(kb)) <= 1 and m > 0
for x in a:
    if x[1] == 3 or x[0] >= stop: continue
    off = 14 if x[1] == 2 else 0
    k = round((x[0] / tk - off) / 24)
    if abs(up((k * 24 + off) * tk) - x[0]) > 0: ok = False
sys.exit(0 if ok else 1)
