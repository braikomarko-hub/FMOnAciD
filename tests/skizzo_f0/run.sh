#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SkiZzo F0, the "cut test": the sound engine without Elixir's sequencer, PERFORM, MIDI, UI and project must render
# the same samples as FMOnAcid 0.3.1 whole (same kit, knobs and hits: script.h). Needs build/gen (tools/gen.sh).
# Written by Claude (Anthropic) for Marko Brajkovic.
set -e
cd "$(dirname "$0")"
O=../../build/skizzo_f0
mkdir -p "$O"
CC="${CC:-cc}"
F="-O2 -w -I ../../build/gen -I ../../firmware/src -I .."
$CC $F ref.c -o "$O/ref" -lm
$CC $F cut.c -o "$O/cut" -lm
$CC $F -DNEG cut.c -o "$O/cutneg" -lm
(cd "$O" && ./ref && ./cut && cmp ref_cap.bin cut_cap.bin && cmp ref_mix.bin cut_mix.bin && echo "ok: voices and mix identical" \
  && ./cutneg && if cmp -s ref_mix.bin cut_mix.bin; then echo "FAIL: the control did not differ"; exit 1; else echo "ok: one knob step off differs (control)"; fi)
