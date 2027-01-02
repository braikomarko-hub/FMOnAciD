/* SPDX-License-Identifier: GPL-3.0-only */
/* what the cut engine still takes from the files left out (seq.c, perform.c, midi.c, engine.c, ui*.c, project.c) */
static void lk_in(void) {}    /* seq.c: holds the audio interrupt around a change (one thread here) */
static void lk_out(void) {}   /* seq.c */
