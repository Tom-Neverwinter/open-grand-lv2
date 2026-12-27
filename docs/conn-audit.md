# Conn Trinidad 553 emulation audit • 2026-12-26

Scope: Organ in src/organ.h, its MIDI dispatch in src/open_grand.cpp, test/host.cpp and the offline player's embedded engine. This review preserves the voicing. The 553 Type 1 manual and supplement are on order. No 553 electrical values have been verified.

## Sources

[Where the Conn's numbers come from](conn-sources.md) lists the manual, the printed page for each value, the arithmetic, and what is an estimate.

## Replay the checks

From the repository root run `node test/conn-audit.cjs` after building demo/open-grand.html. Add `--strict` for a failing exit code on open checks. The script runs the embedded WASM directly, with one-based MIDI channels and 48 kHz stereo blocks of 128 frames. Rebuild after any DSP change. An old demo tests the old engine.

On the reviewed build all 82 populated cells for nine sustained pulse stops fell within the chart's ±3 dB band. Largest absolute difference was 0.20 dB relative to solo Trumpet C5. The test uses Full, dry output and default gain. Conn measured speaker voltages with expression at maximum, F tabs on, fast expression and fast attack off. The emulation lacks independent F tabs. Vox uses a separate modeled path. The table also drives the model, so this measures implementation consistency. It cannot establish spectral accuracy, cabinet response or a 553 match. The first F2 readings use the wider MIDI range outside the displayed solo keyboard.

Page 23B gives a separate ±4 dB tibia tolerance. Keep its stationary, Leslie and No Trem pulse rows separate. Blank cells are unknown. The model adds high-end extrapolation and currently sums stationary and rotor gains for No Trem. The percussion rows used a bypassed Q415 on the bench. Comparing their levels to decaying notes would be misleading.

## Findings, in repair order

1. **R1 • confirmed, two failing checks.** Channels 1 and 4–16 share solo. Release of a second owner or CC123 on an unused channel clears the shared key before the mask check. Reject unowned releases first. Clear only when the last owner on that manual releases. Keep channels 2 and 3 independent even at the same pitch. This is the native MIDI entry point. The web keyboard has an additional holder map.
2. **R2 • confirmed by inspection.** Piano::note passes Conn note-ons to the piano engine and releases to Keyboards. The organ supplies the audible buffer. Extra piano work and state are unnecessary. Give Conn its own dispatch branch while preserving owners, wake and display bookkeeping.
3. **P1 • audible, hardware decision pending.** A second higher pedal retriggers the fading lower String Bass. Page 12 proves lowest pitch priority. Page 13 describes a separate trigger. Check overlapping contacts on the 553 before changing retrigger behavior.
4. **M1 • tooltip discrepancy.** The Tibia button claims solo voices are muted. Vox still sounds through the rotor. Page 10 says nearly all solo pulse voicing is disconnected. Verify the Vox route before changing DSP or narrowing the label.
5. **M2 • incomplete Full modifier.** Pages 10–11 specify pedal gain and pulse bass changes beyond the implemented tibia brightening. Pages 17–18 describe 22 rhythm choices and two breaks. Only 11 estimates are implemented. Check the 553 control head before adding a second bank.

For the incoming 545/553 Type 1 books, record printed page, figure, board revision, test point and switch settings for each replacement. Prioritize the level chart, pedal trigger, Vox routing, Clarinet, Kinura, pedal Flute and four extra Tibias. Keep the 552 baseline as a separate fixture. Retain the MIT notice and the family dedication when reusing this code.
