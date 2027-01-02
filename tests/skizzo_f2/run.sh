#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SkiZzo F2: the sequencer, the panel, the projects (PLAN.md), on a simulated FM-1. Needs build/gen (tools/gen.sh).
#   t_seq   PLAN 1, 2, 4 to 7     t_ui  PLAN 8 to 12, 14 to 17     t_fuzz  PLAN 18 (SEEDS x 30,000 actions, ASan + UBSan)
#   t_303   PLAN 3: LINES random lines against FMOnAcid's sequencer and, with MODEL (model_v7's directory in octabam) and
#           O3K_LIB (its libo3k.so), 30 of them against the OCTA303 model
#   shots   every screen as a picture in build/f2/shots (PLAN 13: looked at)
# PLAN 19: tests/skizzo_f0b/run.sh. Written by Claude (Anthropic) for Marko Brajkovic.
set -e
cd "$(dirname "$0")/../.."
O=build/f2
mkdir -p $O/shots
CC="${CC:-cc}"
F="-w -I build/gen -I firmware/src -I tests"
# (signed overflow left out: Elixir's own filters wrap at values only a broken project can hold)
S="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift,alignment,signed-integer-overflow -fno-sanitize-recover=bounds"
$CC -O2 $F tests/skizzo_f2/t_seq.c -o $O/t_seq -lm
$CC $S $F tests/skizzo_f2/t_ui.c -o $O/t_ui -lm
$CC $S $F tests/skizzo_f2/t_fuzz.c -o $O/t_fuzz -lm
$CC -O2 $F tests/skizzo_f2/t_303.c -o $O/t303 -lm
$CC -O2 $F -DOLD tests/skizzo_f2/t_303.c -o $O/t303o -lm
$CC -O1 $F tests/skizzo_f2/shots.c -o $O/shots_t -lm
$O/shots_t $O/shots
$O/t_seq
$O/t_ui
n=0
for s in $(seq 1 ${LINES_303:-200}); do
    a=$($O/t303 $s $O/a.ev $O/a.y); $O/t303o $s $O/b.ev $O/b.y > /dev/null
    if python3 tests/skizzo_f2/cmp303.py $O/a.ev $O/b.ev $a; then n=$((n + 1)); else echo "FAIL: 3: line $s"; fi
done
echo "3: $n of ${LINES_303:-200} lines: FMOnAcid's events, on time"
[ $n = ${LINES_303:-200} ]
[ -n "$MODEL" ] || echo "NOT RUN: 3 against the model (MODEL, O3K_LIB not set)"
if [ -n "$MODEL" ]; then
    for s in $(seq 1 30); do
        $O/t303 $s $O/a.ev $O/a.y > /dev/null
        python3 tools/fmonacid/check_acid303.py "$MODEL" - seq $O/a.ev $O/a.y | grep different
    done > $O/model.txt
    awk '{t += $3; d += $5} END {print "3: against the model:", NR, "lines,", t, "samples,", d, "different"; exit !(NR == 30 && d == 0)}' $O/model.txt
fi
for s in $(seq 1 ${SEEDS:-10}); do echo $s; done | xargs -P2 -I{} $O/t_fuzz {} 30000
python3 tests/skizzo_f2/mutate.py
