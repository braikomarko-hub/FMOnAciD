#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SkiZzo F0b: the engine with eight voices (firmware/src/skizzo.h, sound.c sk_bank) against FMOnAcid 0.3.1 as it was
# (commit 90de312, taken from git into build/ref_src). Needs build/gen (tools/gen.sh) and the repository's history.
#   test 1: the six old voices (one a 303) and the mix with the effects: the same files as the reference's,
#           with SKIZZO 0 (the old engine through the new macros) and SKIZZO 1 (voices 6 and 7 silent)
#   test 2: each new voice against the old voice of its kind with the same sound, all 85 factory kits:
#           the voice's samples and the stereo mix the same; and a control (one knob a step off) that must differ
#   test 3: the 303 on each of the eight voices: voice, mix and the 303 core's samples the same as on Drum 2; the LXR's
#           parameters as they were after it. With MODEL (model_v7's directory in octabam, and O3K_LIB, its libo3k.so):
#           the core's samples against the OCTA303 model too
#   test 4: an old voice and a new one linked (choke, cross modulation, LFO, velocity, retrigger, decimation of all)
#   test 5: random sessions, the old voice against the new one in its place, with every kind of link on
#   test 6: random sessions on the six old voices (locks, morph, kits, rumble, 303s): the same bytes as 90de312
#   test 7: the review's findings one by one (locks, a new project, a held 303 note, the kick ducking T8)
#   SEEDS (30): how many of each
# Written by Claude (Anthropic) for Marko Brajkovic; tests 5 and 6 come from its independent review.
set -e
cd "$(dirname "$0")/../.."
O=build/f0b
REF=90de312
mkdir -p $O && rm -rf build/ref_src && mkdir -p build/ref_src
git archive $REF firmware/src tests/engine_host.h | tar -x -C build/ref_src
CC="${CC:-cc}"
cat > $O/ref.c <<'EOF'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static int16_t capbuf_[6][64];
#define VOICE_CAPTURE(v, b) memcpy(capbuf_[v], b, sizeof capbuf_[v])
#include "engine_host.h"
#include "script.h"
int main(void)
{
    int32_t blk[BLOCK * 2]; uint32_t b;
    fcap = fopen("ref_cap.bin", "wb"); fmix = fopen("ref_mix.bin", "wb");
    engine_init(); master_q12 = 4096; script_setup();
    for (b = 0; b < NBLK; b++) { script_hits(b); host_stems_on = 1; host_stem_w = 0; engine_block(blk);
        fwrite(capbuf_, 1, sizeof capbuf_, fcap); fwrite(host_stems, sizeof host_stems[0], BLOCK, fmix); }
    return 0;
}
EOF
$CC -O2 -w -I build/gen -I build/ref_src/tests -I build/ref_src/firmware/src -I tests/skizzo_f0 $O/ref.c -o $O/ref -lm
F="-O2 -w -I build/gen -I firmware/src -I tests"
for k in 0 1; do $CC $F -DSKIZZO=$k tests/skizzo_f0b/t1.c -o $O/t1_$k -lm; done
for m in 5 0; do
    $CC $F -DSKIZZO=1 -DMODE=$m -DKIT=3 tests/skizzo_f0b/t2.c -o $O/t2_$m -lm
    $CC $F -DSKIZZO=1 -DMODE=$m -DKIT=3 -DNEG tests/skizzo_f0b/t2.c -o $O/t2n_$m -lm
done
cd $O
./ref
for k in 0 1; do ./t1_$k; cmp ref_cap.bin cut_cap.bin; cmp ref_mix.bin cut_mix.bin; echo "ok: test 1, SKIZZO=$k: six voices and mix identical to $REF"; done
for m in 5 0; do
    n=0
    for k in $(seq 0 84); do
        ./t2_$m x $k; ./t2_$m y $k
        if cmp -s x_cap.bin y_cap.bin && cmp -s x_mix.bin y_mix.bin; then n=$((n + 1)); else echo "FAIL: test 2, voice kind $m, kit $k"; fi
    done
    echo "test 2, old voice $m: $n of 85 kits identical"
    [ $n = 85 ]
    ./t2n_$m x 3; ./t2n_$m y 3
    if cmp -s x_mix.bin y_mix.bin; then echo "FAIL: the control did not differ"; exit 1; else echo "ok: control differs"; fi
done
cd ../..
for t in t3 t4; do $CC $F -DSKIZZO=1 tests/skizzo_f0b/$t.c -o $O/$t -lm; done
cd $O
./t3 1 r
for v in 0 2 3 4 5 6 7; do
    ./t3 $v q
    for f in cap.bin mix.bin y.raw ev.txt; do cmp r_$f q_$f; done
done
./t3 4 q n
if cmp -s r_mix.bin q_mix.bin; then echo "FAIL: test 3's control did not differ"; exit 1; fi
echo "ok: test 3: the 303 the same on the eight voices; control differs"
if [ -n "$MODEL" ]; then
    for v in 0 1 2 3 4 5 6 7; do ./t3 $v m m; python3 ../../tools/fmonacid/check_acid303.py "$MODEL" - seq m_ev.txt m_y.raw > m_log.txt; tail -1 m_log.txt; done
fi
n=0
for k in 5 0; do for s in 0 1 2 3 4 5 6 7 8 9; do
    ./t4 $k $s x; ./t4 $k $s y; ./t4 $k $s n
    if cmp -s x_mix.bin y_mix.bin && ! cmp -s x_mix.bin n_mix.bin; then n=$((n + 1)); else echo "FAIL: test 4, kind $k, scenario $s"; fi
done; done
echo "test 4: $n of 20 links the same, their controls different"
[ $n = 20 ]
cd ../..
SEEDS=${SEEDS:-30}
$CC $F -DSKIZZO=1 tests/skizzo_f0b/t5.c -o $O/t5 -lm
rm -rf build/ref_src/t && mkdir -p build/ref_src/tests/skizzo_f0b
cp tests/skizzo_f0b/t6.c tests/skizzo_f0b/t6_ops.h tests/skizzo_f0b/host.h tests/skizzo_f0b/eng_host.h build/ref_src/tests/skizzo_f0b/
: > build/ref_src/firmware/src/skizzo_eng.c
$CC -O2 -w -DSKIZZO=0 -I build/gen -I build/ref_src/firmware/src build/ref_src/tests/skizzo_f0b/t6.c -o $O/t6_ref -lm
for k in 0 1; do $CC $F -DSKIZZO=$k -DSK_GATE_031 tests/skizzo_f0b/t6.c -o $O/t6_$k -lm; done
cd $O
bad=0
for k in 5 0; do for fl in 0 3 4 7 15; do
    n=0
    for s in $(seq 1 $SEEDS); do
        ./t5 $k x $s $fl x5.bin; ./t5 $k y $s $fl y5.bin
        if cmp -s x5.bin y5.bin; then n=$((n + 1)); fi
    done
    echo "test 5, old voice $k, flags $fl: $n of $SEEDS sessions identical"
    [ $n = $SEEDS ] || bad=1
done; done
for k in 0 1; do
    n=0
    for s in $(seq 1 $SEEDS); do
        [ $k = 1 ] || ./t6_ref $s r6_$s.bin
        ./t6_$k $s t6.bin
        if cmp -s r6_$s.bin t6.bin; then n=$((n + 1)); fi
    done
    echo "test 6, SKIZZO=$k: $n of $SEEDS sessions identical to $REF"
    [ $n = $SEEDS ] || bad=1
done
cd ../.. && $CC $F -DSKIZZO=1 tests/skizzo_f0b/t7.c -o $O/t7 -lm && cd $O
./t7 || bad=1
rm -f r6_*.bin t6.bin x5.bin y5.bin
exit $bad
