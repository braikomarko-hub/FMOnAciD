/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: Elixir with the LXR engine alone on every voice, to make room for a TB-303 voice (OCTA303 vFable).
 * FMONACID 1 turns the other models' switches into constants, so the compiler drops Rings, Plaits, MICRO, ENSEMBLE
 * and NOISE (their code, tables and memory). FMONACID 0 builds Elixir as it was.
 * Code written by Claude (Anthropic) for Marko Brajkovic. */
#ifndef FMONACID_H
#define FMONACID_H
#ifndef FMONACID
#define FMONACID 1
#endif
#define FMONACID_VERSION "0.3.1"                       /* its own version; its package identity is FM-1_303XXYYZZ
                                                      * (tools/build.py), not Elixir's FM-1_359.. */
#include "skizzo.h"
#if SKIZZO
#define A3_NV 8u                                     /* (SkiZzo: any voice can be a 303) */
#else
#define A3_NV 3u                                     /* the voices that can be a 303: Drum 1-3 */
#endif
#if FMONACID
#define MDL_T(vi) 0u                                 /* a Rings or Plaits model playing on D1-D3 */
#define MI_T(vi)  0u                                 /* MICRO's type */
#define EN_ON(vi) 0                                  /* ENSEMBLE */
#define NZ_ON(vi) 0                                  /* NOISE */
#define A3_ON(vi) ((vi) < A3_NV && a3_on[vi])          /* the track is a 303 (acid303_voice.c) */
#define RK_LIVE (rum_on)                             /* the rumble sounds (rumble.c) */
#if SKIZZO
#define A3_MASK() (*(const uint32_t *)(const void *)&a3_on[0] | *(const uint32_t *)(const void *)&a3_on[4])   /* any 303 (not a mask) */
#else
#define A3_MASK() ((uint32_t)a3_on[0] | (uint32_t)a3_on[1] << 1 | (uint32_t)a3_on[2] << 2)   /* the 303 tracks */
#endif
#else
#define A3_ON(vi) 0
#define A3_MASK() 0u
#define RK_LIVE 0
#define MDL_T(vi) (mdl[vi].type)
#define MI_T(vi)  (mi[vi].type)
#define EN_ON(vi) (eno[vi].on)
#define NZ_ON(vi) (nzo[vi].on)
#endif
/* SPELLS and WANDER leave the 303 tracks alone, sound and line */
#define SP_TRK (sp.tracks & ~A3_MASK())
#define WD_TRK (wd.tracks & ~A3_MASK())
/* a 303 step's switches in lhi's spare bits (seq.c a3_step_hit), and its note knob's range */
#define A3L_ACC 0x01u
#define A3L_SLD 0x02u
#define A3_NOTE_LO 36u                               /* the step's note knob: C0 (note 60 plays C2) .. */
#define A3_NOTE_N 85u                                /* .. C7, as the T-8's n.C0 .. n.C7 */
/* FMOnAcid: the order the tracks are shown and keyed in: the drums, then Drum 2 and Drum 3 (the two 303 tracks) last.
 * TRK_AT: place (a grid row, a black key 1-7) -> track; TRK_POS: track -> place.  FMONACID_ORDER 0: Elixir's order.
 * (PERF's white keys 1-7, the rolls, keep Elixir's order: they are labelled.) */
#ifndef FMONACID_ORDER
#define FMONACID_ORDER FMONACID
#endif
#if FMONACID_ORDER
static const uint8_t TRK_AT[7] = {0, 3, 4, 5, 6, 1, 2};
static const uint8_t TRK_POS[7] = {0, 5, 6, 1, 2, 3, 4};
#else
static const uint8_t TRK_AT[7] = {0, 1, 2, 3, 4, 5, 6};
static const uint8_t TRK_POS[7] = {0, 1, 2, 3, 4, 5, 6};
#endif
#endif
