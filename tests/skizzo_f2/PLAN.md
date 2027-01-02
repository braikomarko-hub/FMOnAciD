# SkiZzo F2: the tests, written before the code (2 Jan 2027)

The whole instrument (sequencer, screens, gestures, projects, MIDI clock) runs on the computer against a simulated
panel, screen and flash, driven as a user would. Written by Claude (Anthropic) for Marko Brajkovic.

Sequencer
 1. The hits played are the steps written, in order and at the right tick, for track lengths 1, 16, 17 and 64, and for
    eight tracks of different lengths at once.
 2. Swing moves the off steps only, by the ticks asked; no step is lost or doubled when it is turned while playing.
 3. The 303 played by the new sequencer (accent, slide, slide into a rest, slide on the same note, STOP in a note):
    0 samples different from the OCTA303 vFable model v7.
 4. No note hangs: after STOP every voice is silent within its own decay; a 303's gate is closed.
 5. A pattern chosen while playing starts when the longest track of the playing one comes round, not before.
 6. A muted track plays nothing; the others do not change.
 7. MIDI clock in: 24 clocks are 4 steps; start, stop, continue.

Panel and screens
 8. Every gesture of the table in the design (F1) does what it says, and nothing else.
 9. Held step + knob does not toggle the step; a short tap does; OCT- held is never an octave as well.
10. Undo: 16 back, byte for byte; an undo of another track's edit is not taken by mistake.
11. A new line: in the scale, the root first, within the range; a variation changes 30 % +- 3 of the steps.
12. PRESETS on an LXR track changes that track's sound and nothing of the other seven.
13. Every screen drawn, saved as a picture and looked at.

Projects
14. Saved, loaded and saved again: the same bytes. Every pattern, knob, machine, mute, the tempo.
15. Power off in the middle of a save (every point): the copy before is whole.
16. Another firmware's projects in the flash: nothing written until the user says so.
17. A corrupt project is refused and the instrument as it was.

Together
18. 300,000 random actions with the memory checks (ASan, UBSan): no exit, no error, no pass over 1 second.
19. tests/skizzo_f0b/run.sh still green (the engine underneath).

On the FM-1 build (F3): every check of tools/build.py, .ram_buf and the stacks within their limits.

## Added after the independent review (2 Jan 2027), not part of the plan above

The review found faults the tests let through: a power-on that would hang once a session was saved, SAVE and NEW PROJECT
writing over another project, LENGTH changing the line. The tests now hold each of them, and mutate.py puts
twenty-three faults in the code to see the tests go red. Added: the open project over a power off, a SAVE that waits before NEW or
LOAD, LOAD asked over unsaved work, LENGTH a detent at a time, an edited sound under PRESETS, the 303's own gate at STOP,
at a start and when a MIDI clock is lost, the swing after an odd pattern, PUMP, the MIDI tempo, a loaded project heard.
Point 3: FMOnAcid's 303 gate is 13 ticks in fact (a tick is taken off in the hit's own tick), SkiZzo's the 14 that were
meant: about 5 ms longer at 130 BPM. The comparison with FMOnAcid is of the events and their order, not of the gate's length.
