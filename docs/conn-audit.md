# Conn Trinidad 553 emulation audit • 2026-12-26

Scope: Organ in src/organ.h, its MIDI dispatch in src/open_grand.cpp, test/host.cpp and the offline player's embedded engine. This review preserves the voicing. The 553 Type 1 manual and supplement are on order. No 553 electrical values have been verified.

## Trace a citation

Conn Service Manual, Minuet 544 and Theatrette 552, Type 1. Scans are beside the repository in ../manual/. Match filenames, since scan order differs from printed pagination. A08 means normal_Scan02042021133737_008.jpg. A01 ends in _001~0.jpg. The scans are reference material and are not included in the repository license.

| ID | Filename prefix before three digits | Evidence |
| --- | --- | --- |
| A01–A04 | normal_Scan02042021133737_ | Contents, specifications and signal paths |
| A06–A09 | same as A01 | Tremolo and chorus, direct keying, Fig. 7, drive and sustain thresholds |
| A10–A11 | same as A01 | Six modifiers, No Trem rerouting and Full pedal and pulse changes |
| A12–A13 | same as A01 | C711 pedal priority, Q718 and C721 bass envelope, expression |
| A15–A16 | same as A01 | Voiced Fun-Master, Fig. 9 and C431 decay selection |
| B01–B02 | normal_Scan02042021134702_ | Shared repeat oscillator, Normal/Special, Composite Rhythm and breaks |
| B06 | same as B01 | Functional checks 9–15 for percussion, tremolo, chorus and rotor |
| C04 | normal_Scan02202021115813_ | Printed 23B, Relative Voice Level Chart and measurement conditions |
| C05 | same as C04 | Printed 24A, DC measurements 11–14 |
| C15 | same as C04 | Fig. 8, 552 solo and general tabs |

[Gallery starting point](https://organforum.com/gallery/displayimage.php?album=493&pid=5014) from the local save utility. [553 panel reference](https://www.youtube.com/watch?v=QrgQt-ro_70) inherited from the project. Neither link establishes 553 circuit values. The scan IDs above are the primary references for this review.

## Replay the checks

From the repository root run `node test/conn-audit.cjs` after building demo/open-grand.html. Add `--strict` for a failing exit code on open checks. The script runs the embedded WASM directly, with one-based MIDI channels and 48 kHz stereo blocks of 128 frames. Rebuild after any DSP change. An old demo tests the old engine.

On the reviewed build all 82 populated cells for nine sustained pulse stops fell within the chart's ±3 dB band. Largest absolute difference was 0.20 dB relative to solo Trumpet C5. The test uses Full, dry output and default gain. Conn measured speaker voltages with expression at maximum, F tabs on, fast expression and fast attack off. The emulation lacks independent F tabs. Vox uses a separate modeled path. The table also drives the model, so this measures implementation consistency. It cannot establish spectral accuracy, cabinet response or a 553 match. The first F2 readings use the wider MIDI range outside the displayed solo keyboard.

C04 gives a separate ±4 dB tibia tolerance. Keep its stationary, Leslie and No Trem pulse rows separate. Blank cells are unknown. The model adds high-end extrapolation and currently sums stationary and rotor gains for No Trem. The percussion rows used a bypassed Q415 on the bench. Comparing their levels to decaying notes would be misleading.

## Findings, in repair order

1. **R1 • confirmed, two failing checks.** Channels 1 and 4–16 share solo. Release of a second owner or CC123 on an unused channel clears the shared key before the mask check. Reject unowned releases first. Clear only when the last owner on that manual releases. Keep channels 2 and 3 independent even at the same pitch. This is the native MIDI entry point. The web keyboard has an additional holder map.
2. **R2 • confirmed by inspection.** Piano::note passes Conn note-ons to the piano engine and releases to Keyboards. The organ supplies the audible buffer. Extra piano work and state are unnecessary. Give Conn its own dispatch branch while preserving owners, wake and display bookkeeping.
3. **P1 • audible, hardware decision pending.** A second higher pedal retriggers the fading lower String Bass. A12 proves lowest pitch priority. A13 describes a separate trigger. Check overlapping contacts on the 553 before changing retrigger behavior.
4. **M1 • tooltip discrepancy.** The Tibia button claims solo voices are muted. Vox still sounds through the rotor. A10 says nearly all solo pulse voicing is disconnected. Verify the Vox route before changing DSP or narrowing the label.
5. **M2 • incomplete Full modifier.** A10–11 specify pedal gain and pulse bass changes beyond the implemented tibia brightening. B02 describes 22 rhythm choices and a break. Only 11 estimates are implemented. Check the 553 control head before adding a second bank.

For the incoming 545/553 Type 1 books, record printed page, figure, board revision, test point and switch settings for each replacement. Prioritize the level chart, pedal trigger, Vox routing, Clarinet, Kinura, pedal Flute and three extra Tibias. Keep the 552 baseline as a separate fixture. Retain the MIT notice and the family dedication when reusing this code.
