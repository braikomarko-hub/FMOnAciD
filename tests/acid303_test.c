/* SPDX-License-Identifier: GPL-3.0-only */
/* FMOnAcid: the TB-303 voice (firmware/src/acid303.c) rendered from an event script, for the comparison with the
 * OCTA303 vFable model (tools/fmonacid/check_acid303.py).  Code written by Claude (Anthropic) for Marko Brajkovic.
 *
 * acid303_test <script> <out.raw>      the script: one event a line, sorted by sample
 *   base <inc0>                        the base note's increment (first line)
 *   <sample> note <pitch Q24> <acc> <on> <wave>
 *   <sample> slide <pitch Q24>
 *   <sample> off
 *   <sample> knob <which 0..5> <raw>
 *   <sample> end
 * out.raw: int32 samples, the model's y.  The render is cut at every event's sample, in pieces of at most 64
 * (the firmware's block), so the voice's state crosses many call boundaries. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/src/acid303.c"

int main(int argc, char **argv)
{
    FILE *f, *o;
    char line[256], ev[16];
    a3_t s;
    long t = 0, at;
    unsigned long inc0;
    int32_t buf[64];
    if (argc < 3 || !(f = fopen(argv[1], "r")) || !(o = fopen(argv[2], "wb")))
        return 2;
    if (!fgets(line, sizeof line, f) || sscanf(line, "base %lu", &inc0) != 1)
        return 2;
    a3_reset(&s, (uint32_t)inc0);
    while (fgets(line, sizeof line, f)) {
        long a = 0, b = 0, c = 0, d = 0;
        if (sscanf(line, "%ld %15s %ld %ld %ld %ld", &at, ev, &a, &b, &c, &d) < 2)
            continue;
        while (t < at) {
            uint32_t n = (uint32_t)(at - t > 64 ? 64 - (t % 64 ? t % 64 : 0) : at - t);
            if (n > (uint32_t)(at - t))
                n = (uint32_t)(at - t);
            a3_render(&s, buf, n);
            fwrite(buf, 4, n, o);
            t += n;
        }
        if (!strcmp(ev, "note"))
            a3_note(&s, (int32_t)a, (uint32_t)b, (uint32_t)c, (uint32_t)d);
        else if (!strcmp(ev, "slide"))
            a3_slide(&s, (int32_t)a);
        else if (!strcmp(ev, "off"))
            a3_gate_off(&s);
        else if (!strcmp(ev, "knob"))
            a3_knob(&s, (uint32_t)a, (uint32_t)b);
        else if (!strcmp(ev, "poct"))
            a3_tune(&s, (int32_t)a);
        else if (!strcmp(ev, "end"))
            break;
    }
    fclose(o);
    return 0;
}
