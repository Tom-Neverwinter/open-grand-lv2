# Where the Conn's numbers come from

This page lets anyone check the Conn organs in [`src/organ.h`](../src/organ.h) against the paper it came from. In the code, `[p. 13]` means printed page 13 of the manual below. Run `python test/conn_sources.py` to repeat the arithmetic on this page and compare it with the code.

## The four organs

| Organ | In the plugin | Its manual | How sure we are |
| --- | --- | --- | --- |
| **Conn Theatrette 552** | Yes, instrument 42 | We have it | Best documented |
| **Conn Minuet 544** | Yes, instrument 43 | The same manual as the 552 | Best documented |
| **Conn Trinidad 553** | Yes, instrument 3 | On order | The 552's circuits, with seven tabs of its own that are estimates |
| **Conn 545** | Not yet, instrument 44 is kept for it | On order, the same manual as the 553 | Nothing to build it from |

What differs between them in the code:

| | 552 | 544 | 553 |
| --- | --- | --- | --- |
| Upper keyboard | C3–F6 (Fig. 2, p. 5) | F3–C7 (Fig. 2, p. 5) | C3–F6, as in the film |
| Pedal Flute 8′, accompaniment Nazard 2⅔′, Clarinet, Kinura, solo Tibias 5⅓′, 1⅗′ and 1′ | No (Figs. 28–33, pp. 33–35) | No (Figs. 20–23, pp. 30–31) | Yes. Sound and level are estimates |
| Chime Harmonic | Yes (Fig. 28, p. 33) | Yes (Fig. 20, p. 30) | Left out, not known |
| Lowest note of the manuals' sounds | F2, silent below (Fig. 2, p. 5) | F2, silent below | Plays lower, not known |

The two organs of the manual share their circuits, so **the 544 and the 552 sound the same here**. Their speakers and cabinets are not modelled. A MIDI keyboard can play beyond the ends of the real ones.

No 553 circuit value has been verified.

## Sources

1. **The manual.** Conn Organ Corporation, a CCM Company, Elkhart, Indiana. *Conn Service Manual: Minuet Model 544, Type 1 – Theatrette Model 522, Type 1.* No date on the pages we have. The title page prints "522". Page 2 and all the figures say 552.
   - Scans: [Organ Forum gallery, album 493](https://organforum.com/gallery/displayimage.php?album=493&pid=5014). They belong to their owners and are not in this repository.
   - Pages missing from our set: 55, 69 and 70 (as numbered in its table of contents).
2. **The 553's panel.** [Film of a Conn 553](https://www.youtube.com/watch?v=QrgQt-ro_70). Used for the tabs and their order only.
3. **Not seen by us:** the 545/553 Type 1 service manual, and Conn's *The Composite Rhythm Unit*, which p. 18 names for the rhythm section.

### Finding a page in the scans

| Printed page | Scan file | What is on it |
| --- | --- | --- |
| 1–2 | `normal_Scan02042021133737_001`, `_002` | Title, contents, specifications |
| 4–13 | `normal_Scan02042021133737_004` to `_013` | Theory of operation. Scan number = page number |
| 15–16 | `normal_Scan02042021133737_015`, `_016` | Percussion ("Voiced Fun-Master"), Fig. 9 |
| 17–18 | `normal_Scan02042021134702_001`, `_002` | Repeat, Single Touch, rhythm unit |
| 21–22 | `normal_Scan02042021134702_005`, `_006` | Routine checks 1–18 |
| 23B | `normal_Scan02202021115813_004` | Relative Voice Level Chart |
| 24A, 24B | `normal_Scan02202021115813_005`, `_006` | DC voltage measurements 1–16 |
| 30–31 | `normal_Scan02202021115813_012`, `_013` | Figs. 20–24, 544 tabs |
| 33 | `normal_Scan02202021115813_015` | Figs. 28–29, 552 solo and general tabs |
| 34–35 | `normal_Scan03072021093226_001`, `_002` | Figs. 30–33, modifiers, pedal and accompaniment tabs |
| 61 | `normal_Scan03072021100531_015` | Pedal and string bass parts lists |
| 66 | `normal_Scan03072021100531_023`, `_024` | Fig. 81, pedalboard schematic |
| 67 | `normal_Scan03072021100531_026` | Pedal approximate signal levels |

## How sure each number is

- **Documented:** the manual states it.
- **Calculated:** worked out from part values in the manual. The sum is shown.
- **Estimate:** our choice. No source.

Conn numbers its notes from 1 = C1, which is MIDI note 24. So MIDI note = Conn note + 23.

### Keyboards and tone generators

| In the code | Status | Source |
| --- | --- | --- |
| Solo manual of the 552, C3–F6, MIDI 48–89 | Documented | Fig. 2, p. 5: keys 25–66 |
| Solo manual of the 544, F3–C7, MIDI 53–96 | Documented | Fig. 2, p. 5: keys 30–73 |
| 552 and 544: no sound below F2 (MIDI 41) on the manuals | Documented | p. 4: the lowest generator is 18F2. Fig. 2, p. 5: blank for Tibia 16′ and Solo to Solo 16′ on the 552's lowest five keys |
| Accompaniment F2–C6, MIDI 41–84 | Documented | Fig. 2, p. 5: keys 18–61 |
| 13 pedals. 16′ voices sound C1–C2, string bass C2–C3 | Documented | p. 12 |
| Lowest pedal wins | Documented | p. 12: "the lowest note depressed" |
| Tibias stop at C8 (MIDI 108). Higher notes fold down an octave | Documented | p. 4: 18F2 to 85C8. Fig. 2, p. 5: the Nazard runs …84, 85, 74, 75… |
| Pulse voices stop at C7 (MIDI 96). Higher notes fold down an octave | Documented | Fig. 2, p. 5: Solo to Solo 4′ of the 552 runs …72, 73, 62, 63… |
| Two wave shapes: a near sine for the tibias, a pulse for the rest | Documented | p. 4 |
| Pulse width of one fifth of a cycle | Estimate | |

### Tibia keying

Fig. 7, p. 8 gives C90 = 0.68 µF, R88 = 18 kΩ, R92 = 100 kΩ, R90 = 2.2 MΩ, R91 = 30 kΩ. A time constant is R × C.

| In the code | Status | Source |
| --- | --- | --- |
| Attack 12.2 ms | Calculated | R88 × C90 = 18 k × 0.68 µ = 12.24 ms |
| Release 68 ms | Calculated | R92 × C90 = 100 k × 0.68 µ = 68 ms |
| Slow part of a sustain, 1.5 s | Calculated | (R90 + R91) × C90 = 2.23 M × 0.68 µ = 1.52 s. Path: p. 9 |
| Sustain Reverb and Long begin at +14 V and +20 V | Documented | p. 9. Tests 13 and 12, p. 24A |
| Fast Attack drives with +80 V, not +30 V, and releases toward −30 V | Documented | pp. 8–9. Test 14, p. 24A. Tests 15–16, p. 24B |
| 28 V taken as full level | Documented label, our use | "TIBIA ROD +28 VOLTS", Fig. 7. The text says +30 V, and clamps Fast Attack at 24 V |
| F2 to E3 (MIDI 41–52) switched directly, without that envelope | Documented | p. 7: 18F2 to 29E3 |
| Chime Harmonic sounds four semitones above the key, from generator 30F3 up | Documented | Fig. 2, p. 5: key 30 sounds 34. On the 552 the first key is blank |
| It stops the tremolo and has the longest decay, all of it the slow part | Documented | pp. 6 and 9: it opens the discharge through D86 |
| Its level, the same as another tibia | Estimate | |
| 1.5 ms for direct contacts | Estimate | Avoids a click |

### Pedals

| In the code | Status | Source |
| --- | --- | --- |
| Attack 26 ms | Calculated | R734 × C704 = 47 k × 0.56 µ = 26.3 ms. p. 12, parts p. 61, Fig. 81 p. 66 |
| Release 50 ms, or 0.5 s with Pedal Sustain | Estimate | Check 8, pp. 21–22, asks for "approximately a one second decay" on C1 |
| Every new pedal triggers the string bass again | Our reading | p. 13 describes the trigger pulse, not overlapping pedals |
| String bass decay 0.25 s, or 0.6 s with Pedal Sustain | Estimate | |

### Levels

`levels` in the code is the **Relative Voice Level Chart, p. 23B**: dB for each voice at F2, C3, F3 … C8, with the Full modifier, all F tabs on and the expression pedal at maximum. Conn's own tolerance is ±4 dB for tibias and ±3 dB for the rest.

- The 8 sustained solo and accompaniment voices, Vox Humana and the 6 percussion voices copy the chart exactly. **Documented.**
- Tibia, still speaker: exact for F2–F6. The chart is blank above that, so C7, F7 and C8 (−40, −50, −60) are **estimates**.
- Tibia, Leslie speaker: exact but for F6, where the chart prints "-.1" and the code has 0.
- Percussion is blank at F2 and C3. The code repeats the F3 value. **Estimate.**
- Pedal Tuba copies the chart. Pedal Diapason comes from two speakers, so the code adds their powers. **Calculated:** 10·log₁₀(10^1.1 + 10^0.8) = 12.8, and likewise 14.8 and 15.5, rounded to 13, 15, 15.
- Pedal Tuba, Diapason and String Bass then play 5 dB lower. **Estimate**, for the bass a small speaker would lose. The String Bass has no row in the chart.
- Pedal Bourdon is one level, +10.1 dB (a gain of 3.2). The chart has +11, +12, +12. **Estimate**, 1 to 2 dB lower.
- A match in level does not prove a match in tone. The filter shapes (`voicings`) are **estimates** made without Conn's component values.

### Modifiers, tremolo, chorus and Leslie

| In the code | Status | Source |
| --- | --- | --- |
| Six buttons: Normal, No Trem, Bright, Tibia, Mellow, Full | Documented | p. 10. Fig. 30, p. 34 |
| Bright lowers the tibias by 10 dB at F2 and 13 dB at A6 | Documented | p. 10. The straight line between them is an estimate |
| No Trem stops the tremolo and takes the tibias and Vox Humana off the rotor | Documented | p. 10 |
| Tibia mutes the solo voices, dulls the accompaniment, brightens the tibias | Documented | p. 10: "nearly all solo" |
| Mellow dulls tibias and strings | Documented | p. 10: C338 0.022 µF, C340 0.018 µF |
| How dull: corners at 350, 700, 900 and 1800 Hz | Estimate | For comparison, R340 with C340 gives 1 / (2π × 8.2 k × 0.018 µ) = 1078 Hz |
| Tremolo of L and F together, 6.4 Hz | Documented | p. 23B: "6.4 CPS" |
| L is slow and light, F slow and heavy, both fast and heavy | Documented | Check 13, p. 22 |
| Slow speed 5.2 Hz, and all depths | Estimate | |
| Tremolo bends the pitch and the loudness | Documented | p. 6 |
| Chorus makes some octaves sharp and the others flat | Documented | pp. 6–7. The 5 cents, and which octaves, are estimates |
| Leslie: fast, stopped, slow | Documented | Check 15, p. 22 |
| Leslie 6.6 and 0.8 turns a second, 0.7 s to change | Estimate | |

### Percussion

C431 is 1 µF, so its time constant in seconds equals the resistance in megohms. All parts are from p. 16: R472 750 k, R473 1.5 M, R474 510 k, R476 1.5 M, R477 9.1 M, R478 36 k.

| In the code | Status | Source |
| --- | --- | --- |
| Banjo 16′ and Mandolin 4′ repeat. Piano 16′, Guitar 16′, Harpsichord 8′ and 4′, String Harp 4′ | Documented | p. 15 |
| Piano 1.32 MΩ | Documented | R477 ∥ (R476 + R478) = 1.31 M |
| Guitar and Harpsichord 0.795 MΩ | Documented | that ∥ (R473 + R474) = 0.795 M |
| String Harp 0.57 MΩ | Documented | that first value ∥ ((R472 ∥ R473) + R474) = 0.571 M |
| Piano's decay beats Guitar's and Harpsichord's, which beat the Harp's | Documented | p. 16 |
| The sound fades in half that time | Estimate | |
| Repeats 10 times a second, together with Tibia Repeat | Documented | p. 17: "10 Hz. maximum", R511 |
| Each new key strikes all held keys again, unless Single Touch is on | Documented | pp. 16–17. Check 9, p. 22 |

### Not from the manual at all

- The 553's own seven tabs. See [the four organs](#the-four-organs).
- **All 11 rhythm patterns** and the drum sounds. The manual only says there are 22 rhythms, ten instruments and two breaks (pp. 17–18).
- MIDI controller numbers and the ready-made registrations.

## Where the model differs from the manual

1. **Highest coupled notes of the 544.** Fig. 2 numbers its Solo to Solo 4′ up to 85. Pages 4 and 6 give the pulse voices no generator above 73. The model folds them down an octave, as on the 552.
2. **Vox Humana's speaker.** Page 10 sends it to the tibia channel and the rotor. The chart on p. 23B lists it under the pulse speaker. The model follows p. 10.
3. **No Trem.** The chart has its own tibia row for it. The model adds the still and rotor levels instead.
4. **Left out:** the F tabs (pp. 30–35), the repeat speed control with its Special position (p. 17), the Full modifier's changes to pedal and pulse (pp. 10–11), the second row of rhythms, the breaks and the Strummer (pp. 17–18).

## When the 545/553 manual arrives

1. Check each estimate in the 553's column above, and the level chart, against it.
2. Add the 545 as instrument 44, the way `CONN_552` and `CONN_544` are done: `src/keyboards.h`, `src/organ.h` (`has`), the three `.ttl` files, `web/index.html` and `src/zynthian_widget_open_grand.py`.
3. Record the printed page of every number here, and extend `test/conn_sources.py`.

Found a mistake, or have the 553 manual? Please open an issue with the printed page number.
