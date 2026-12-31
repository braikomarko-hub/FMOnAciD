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
#if FMONACID
#define MDL_T(vi) 0u                                 /* a Rings or Plaits model playing on D1-D3 */
#define MI_T(vi)  0u                                 /* MICRO's type */
#define EN_ON(vi) 0                                  /* ENSEMBLE */
#define NZ_ON(vi) 0                                  /* NOISE */
#define A3_ON(vi) ((vi) <= 2u && a3_on[vi])          /* the TB-303 voice (acid303_voice.c), in ENSEMBLE's model number */
#else
#define A3_ON(vi) 0
#define MDL_T(vi) (mdl[vi].type)
#define MI_T(vi)  (mi[vi].type)
#define EN_ON(vi) (eno[vi].on)
#define NZ_ON(vi) (nzo[vi].on)
#endif
#endif
