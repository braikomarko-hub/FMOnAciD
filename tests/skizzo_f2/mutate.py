#!/usr/bin/env python3
"""SkiZzo F2: are the tests able to fail? Each fault is put in the code, in a copy, and the named test must go red.
python3 tests/skizzo_f2/mutate.py (from the repository; a copy goes to build/mut). Most faults come from the independent
review, which found tests that passed with them. Written by Claude (Anthropic) for Marko Brajkovic."""
import pathlib, shutil, subprocess, sys
R = pathlib.Path(__file__).resolve().parents[2]; M = R / "build" / "mut"
FAULTS = [
    ("t_seq", "sk_seq.c", "    for (t = 0; t < NTRACK; t++) {\n        voice_hold(t, 0);\n        sk.glen[t] = 0;", "    for (t = 0; t < NTRACK; t++) {\n        sk.glen[t] = 0;", "STOP leaves the gates open"),
    ("t_seq", "sk_seq.c", "sk.ext_x10 = (uint32_t)(((uint64_t)FS * 600u", "sk.ext_x10 = (uint32_t)(((uint64_t)FS * 300u", "the MIDI tempo read at half"),
    ("t_seq", "sk_seq.c", "* (int32_t)sg.pump / 127;", "* 0;", "PUMP does nothing"),
    ("t_seq", "sk_seq.c", "        sk.tk -= 24u; ", "        sk.odd = 1; ", "the swing inverted after an odd pattern"),
    ("t_ui", "sk_proj.c", "    rk_sync();\n    snd_post_all();\n    sk_all_b = 1;\n}\nstatic void proj_new", "}\nstatic void proj_new", "a loaded project's sounds never reach the engine"),
    ("t_ui", "sk_proj.c", "{0x4A52504Bu, ", "{0x4A52504Cu, ", "Elixir's projects not recognised"),
    ("t_ui", "sk_proj.c", "    if (sk_up && on)", "    if (on)", "power-on with a session hangs"),
    ("t_ui", "sk_proj.c", "        pj.cur = h.rsv[0] < PROJ_USER ? (uint8_t)h.rsv[0] : 255u;", "        pj.cur = 0;", "power-on forgets which project is open"),
    ("t_ui", "sk_ui.c", "                if (ui_pend())\n                    return;\n                proj_new();", "                proj_new();", "NEW over a waiting SAVE"),
    ("t_ui", "sk_snd.c", "p->v[t][s] = p->v[t][s - 16u];", "p->v[t][s] = p->v[t][0];", "LENGTH fills with step 1"),
    ("t_ui", "sk_snd.c", "    if (sk_ed[t]) {", "    if (0) {", "PRESETS loses an edited sound"),
    ("t_ui", "sk_proj.c", "h.rsv[1] = pj.cur_sig;", "h.rsv[1] = 0;", "the session forgets what was saved"),
    ("t_ui", "sk_proj.c", "i-- && n > SK_303_MAX;", "i-- && n > 99u;", "no cap on 303s at a load"),
    ("t_ui", "sk_proj.c", "(h.version != PROJ_VERSION || h.len != SK_SAVE_LEN)", "(h.version != PROJ_VERSION)", "a project of another size not recognised"),
    ("t_ui", "sk_edit.c", "s < L || s < 16u ? SK_VDEF : 0u", "s < L ? SK_VDEF : sk_bv[s]", "CLEAR leaves what is past the end"),
    ("t_ui", "sk_edit.c", "s < L || s < 16u ? SK_VDEF : 0u", "0u", "CLEAR writes velocity 0"),
    ("t_ui", "sk_proj.c", "    memset(sk_my, 0, sizeof sk_my);\n    out_vol", "    out_vol", "a kept sound survives LOAD"),
    ("t_ui", "sk_ui.c", "    if (ui_pend())\n        return;\n    if (!ui.load_ask", "    if (!ui.load_ask", "LOAD ignores a waiting SAVE"),
    ("t_seq", "sk_seq.c", "        sk.hear_left[t] = 0;\n        sk.mkey[t] = 0;\n    }\n    sk.tk", "        sk.hear_left[t] = 0;\n    }\n    sk.tk", "PLAY keeps held MIDI keys"),
    ("t_ui", "sk_proj.c", "h.rsv[2] = pj.stamp + 1u;", "h.rsv[2] = 0;", "power-on can't tell the newest"),
    ("t_ui", "sk_proj.c", "    return (h ^ pj.cur_sig) * 16777619u;", "    return session_sig() ^ pj.cur_sig;", "autosave blind after a SAVE"),
    ("t_ui", "sk_ui.c", "proj_exists(ui.slot) && !over", "0", "SAVE writes over another project unasked"),
    ("t_seq", "sk_seq.c", "|| sk.glen[t]) {", ") {", "a lost clock leaves a plain note open"),
]
bad = 0
for test, f, a, b, what in FAULTS:
    if len(sys.argv) > 1 and sys.argv[1] not in what: continue   # (one fault alone: a piece of its name)
    shutil.rmtree(M, ignore_errors=True); M.mkdir(parents=True)
    for d in ("firmware", "tests"): shutil.copytree(R / d, M / d)
    p = M / "firmware/src" / f; t = p.read_text()
    if t.count(a) != 1: print("FAIL: the fault doesn't fit the code any more:", what); bad += 1; continue
    p.write_text(t.replace(a, b))
    subprocess.run(["cc", "-O1", "-w", "-I", R / "build/gen", "-I", "firmware/src", f"tests/skizzo_f2/{test}.c", "-o", "t", "-lm"], cwd=M, check=True)
    r = subprocess.run(["./t"], cwd=M, capture_output=True, text=True, timeout=600)
    red = r.returncode != 0
    bad += not red
    print("ok  : caught:" if red else "FAIL: not caught:", what, "|", next((l for l in r.stdout.splitlines() if l.startswith("FAIL")), "")[:90])
shutil.rmtree(M, ignore_errors=True)
sys.exit(bad != 0)
