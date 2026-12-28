# Open Grand LV2

[Play a score or test the Conn with The Entertainer](docs/score-player.md) · [Conn sources, by manual page](docs/conn-sources.md)

![A black concert grand piano with its lid open](docs/open-grand.jpg)

A physically modelled concert grand for [Zynthian](https://zynthian.org) and other Linux LV2 hosts.

This is a port of the *Lune Physical* piano engine from [Open Grand](https://github.com/o-zhu/open_grand) by Oliver Zhu. The sound is computed as you play, from hammers, strings, dampers, sympathetic resonance and a simulated hall. There are no audio samples to load: the whole plugin is about 3 MB.

It is an independent port, not an official Open Grand release.

**[▶ Listen to a 20-second demo](https://raw.githubusercontent.com/thales77/open-grand-lv2/main/docs/open-grand-demo.mp3)** (MP3). The piece is *Afterlight*, the example clip from Open Grand, played at Full quality with the room at 60 %.

**[▶ Play it in your browser](https://tom-neverwinter.github.io/open-grand-lv2/)**, on a computer or a phone. Nothing to install.

## Features

- Runs in real time on a Raspberry Pi 5, with NEON code for the string and room models
- Three quality levels, to trade CPU for detail
- Gradual half-pedalling, late pedal that catches a fading note, sostenuto and una corda
- Tone that follows velocity smoothly
- An even keyboard, with a control to bring back the original unevenness
- Repeated notes that build on the string's earlier vibration
- Sympathetic resonance with overtones, and an amount control
- Six presets, from a dry close piano to a wide hall
- 43 more instruments, from an old upright and a harp to 1980s home keyboards
- A touchscreen view for Zynthian, with the strings, keys and pedals moving as you play
- No desktop window and no JUCE, so it suits headless hosts. The controls appear as normal LV2 parameters

## Family edition: plugin, app and web page for a PC

`plugin/` wraps the same engine in JUCE, as a VST3 plugin and a standalone app. On Windows, with Visual Studio 2022, LLVM and Python 3:

```bat
plugin\build.cmd
python web\build.py build-plugin\_deps\juce-src\modules\juce_audio_processors_headless\format_types\LV2_SDK\lv2
python plugin\package.py
```

The first line builds the plugin and app, the second the web page (it needs `pip install ziglang`). The third puts them, a [guide](plugin/READ%20ME%20FIRST.txt) and the source in `demo/Open Grand Family.zip`. `test/plugin.py` checks the built plugin. Quality starts at Balanced here. Its window is the web page itself, so both show the same instruments. `web/faces.js` and `web/faces.css` draw them, with proportions from real ones. On Windows the window needs Microsoft's WebView2, which Windows 11 has. Without it there is a plain list of controls. JUCE is used under the AGPL, so the built plugin and app are too. The rest stays MIT.

## Install on a Zynthian

**The extra instruments are new in 0.5.0, which has no ready-made download yet.** The two installs below give you the previous version, with the concert grand only. For the new one, [build it yourself](#build-it-yourself).

### From webconf

Open Grand is in Zynthian's package list, so no commands are needed:

1. Open `http://zynthian.local` in a browser and choose **Library → Packages**, then the **Plugins** tab.
2. Find **Open Grand** and install it.
3. Add an instrument chain and choose **Synth → Open Grand**. Packages go into the Synth section for now.

**If it is not in the instrument list:** the stable version (2612.2) installs the plugin but does not add it to the list. In webconf, open **Software → Engines**, press **Scan for Engines**, then tick Open Grand to enable it. The command below does this for you.

If the package is missing from the page, your package list is older than 25 December 2026. Updating Zynthian refreshes it.

### With one command

This installer puts the piano in the Piano section and always gets the latest release.

1. Save your snapshot, because Zynthian has to restart at the end.
2. Open `http://zynthian.local` in a browser and go to the **Terminal** page.
3. Paste this line and press Enter:

```bash
curl -fsSL https://raw.githubusercontent.com/thales77/open-grand-lv2/main/install.sh | bash
```

4. Answer `y` when it offers to restart Zynthian.
5. Add an instrument chain and choose **Piano → Open Grand**.

The [installer](install.sh) downloads a ready-made plugin, checks that it plays on your machine, and registers it with Zynthian. Nothing is changed if that check fails.

**Update:** run the same line again. The previous version is kept in `/root/open-grand-backup`.

**Remove:**

```bash
curl -fsSL https://raw.githubusercontent.com/thales77/open-grand-lv2/main/install.sh | bash -s uninstall
```

Tested on a Raspberry Pi 5 (4 GB) with ZynthianOS on Debian 13, at 48 kHz with 128-frame periods. The download is built to run on a Pi 4 as well, but nobody has tested that yet.

### Build it yourself

With SSH access, `./deploy.sh` copies this source to the Zynthian, builds and tests it there, and installs the result. It also runs in Git Bash on Windows. See the [notes](docs/zynthian-notes.md). `package.sh` makes the download that the installer uses.

## Install on other Linux systems

You need CMake 3.22 or later, a C++20 compiler, Python 3 and the LV2 headers (`lv2-dev` on Debian, `lv2` on Arch).

```bash
cmake -S . -B build
cmake --build build -j4
mkdir -p ~/.lv2
cp -r build/open-grand.lv2 ~/.lv2/
```

The build is optimised for the machine it runs on. To make a bundle for other computers, set a baseline CPU, for example `-DOPEN_GRAND_CPU=x86-64-v3`.

## The Zynthian screen

![The Open Grand screen on Zynthian: strings above a keyboard, with three pedals and tabs for the control pages](docs/zynthian-screen.png)

Open the piano's controls to see it. Strings you strike turn gold and fade with the note, strings that ring along turn blue, and the keys and pedals follow your playing. Tap **Sound**, **Playing** or **Setup** to choose what the knobs change.

Zynthian's development version, currently the `tomita` branch, shows it by itself. On version 2601.1, switch it on with `./install.sh screen on` from this source and restart. Until then you get the normal control pages, and the piano sounds the same.

## Controls

On Zynthian the controls are on three pages: **Sound** (Output, Voicing, Concert Room, Stereo Width), **Playing** (Sustain Depth, Touch, String Resonance, Key Evenness) and **Setup** (Quality, A4 Tuning, Instrument).

| Control | Range | What it does |
|---|---|---|
| Output | -36 to +12 dB | Volume, followed by a soft limiter |
| Voicing | -1 to 1 | Soft, felt-like hammers to hard, bright ones |
| Concert Room | 0 to 100 % | Simulated hall. At 0 it is switched off and uses no CPU |
| Stereo Width | 0 to 150 % | Mono to extra wide |
| Sustain Depth | 0 to 100 % | How far the dampers are lifted when the pedal is up |
| Touch | Balanced, Gentle, Linear, Original | Velocity response |
| Quality | Eco, Balanced, Full (default) | Number of string modes, voices and room detail. Full sounds the most natural. Use Balanced if you hear crackles |
| A4 Tuning | 415 to 466 Hz | Concert pitch. Applies to notes played after the change |
| String Resonance | 0 to 200 % | How strongly undamped strings answer other notes. Not available in Eco |
| Key Evenness | 0 to 100 % | Evens out loudness between neighbouring keys. 0 is the piano as fitted |
| Instrument | Concert Grand (default) and [44 others](#the-other-instruments) | Changing it stops the notes that are sounding |

**Presets:** Concert Grand, Close Studio, Felt & Wood, Recital Hall, Bright Pop, Wide Nocturne, and one for each of the other instruments, sorted into folders. If you already use a reverb, start with Close Studio, which has no hall.

**MIDI:** notes 21–108 on any channel, CC64 sustain (continuous), CC66 sostenuto, CC67 una corda, CC120 all sound off, CC121 reset controllers, CC123 all notes off. Pitch bend reaches two semitones either way. The modulation wheel (CC1) adds tremolo, a pulse of the loudness. On the Conns it turns the Leslie from slow to fast.

**M-Audio Oxygen Pro Mini on Zynthian:** the installer adds a driver, so its other controls work too. Leave the keyboard in DAW mode. For other synths the driver stands aside.

| Control | On the pianos | On a Conn |
|---|---|---|
| Sliders 1–4 | Output, Voicing, Concert Room, String Resonance | Output, Tibias, Concert Room, solo voices. Tabs come on one after another |
| Sliders 5–8, after Bank | The same | Rhythm tempo, accompaniment, pedals, tremolo |
| Knobs 1–4 | Sustain Depth, Stereo Width, Key Evenness, Touch | Voicing, Stereo Width, modifier, rhythm |
| Bank < and > | Switch the sliders and knobs between the two sets | The same |
| Pads, top row | | Theatre, Tibias, Strings, Reeds |
| Pads, bottom row | | Percussion, Full Organ, Cancel, Chorus |
| Pads after Pad Bank, top row | | Tango, Rhumba, Bossa Nova, March |
| Pads after Pad Bank, bottom row | | Teen Beat, Fox Trot, Waltz, Bolero |
| Sustain pedal | Sustain | Fast, heavy tremolo while held |
| Back | Stops all sound | The same |
| Latch, Chord, Scale with the light of Mode on | | Mandolin, Piano, Guitar |
| Record | Starts recording your playing, and ends it when pressed again | The same |
| Play | Plays the last recording | The same |
| Stop | Ends recording or playing | The same, and the rhythm |

With the light of Mode off, ARP, Latch, Chord and Scale work inside the keyboard, as do Tempo, Note Repeat, Octave and the arpeggiator's settings (Shift and knobs 1–4).

## The other instruments

These are approximations, tuned by calculation. Only single notes of the Rhodes and Wurlitzer have been compared with recordings of real instruments.

**Pianos**

- **Old Upright** and **Honky-Tonk:** the concert grand with less bass, faster decay, stiffer strings and wires that have drifted out of tune, far more so in the honky-tonk. These two and the fortepiano have their own table for an even keyboard, made by `tools/even_pianos.py`.
- **Fortepiano:** the grand with thinner strings, a lighter body and a much shorter ring, after pianos of Mozart's time.
- **Rhodes Stage 73** (Mark I, 1977) and **Wurlitzer 200A:** a tine or a reed swinging beside a pickup. Hard notes bark and mellow as they fade. The pickups are fitted to published recordings of an A4 and a D#2 on a Rhodes ([Falaize and Hélie](https://hal.archives-ouvertes.fr/hal-01390534), [Pfeifle and Münster](https://pub.dega-akustik.de/DAGA_2017/data/articles/000210.pdf)) and a G2 on a Wurlitzer (the latter paper). Sizes, vibrato speed and amplifier follow the [Rhodes](https://www.fenderrhodes.com/service/manual.html) and Wurlitzer 200 service manuals and [measured reeds](https://www.vintagevibe.com/blogs/news/wurlitzer-electric-piano-reeds-case-study). Notes in between, the attack and the depth of the vibrato are estimates. The modulation wheel (CC1) is the Wurlitzer's vibrato knob, at the 5.75 Hz of its [service manual](https://static1.squarespace.com/static/581b462f5016e14ae76bd275/t/5ebb550ed544905f3db1d03a/1589335321798/wurlitzer-200-200a-service-manual.pdf). CC40 is the Rhodes' Bass Boost, from the [Stage Piano's circuit](https://www.fenderrhodes.com/service/manual.html): it only takes bass away, and starts fully right.
- **Clavinet-Style:** the Hohner Clavinet D6, close relative of the model C on Stevie Wonder's "Superstition". Pickup positions and the string length follow [measurements of a real D6](https://www.dafx12.york.ac.uk/papers/dafx12_submission_62.pdf), and the four tone switches follow [Hohner's circuit diagram](https://chicagoelectricpiano.com/clavinet/clavinet-schematic-wiring/). Decay, hammer softness and string stiffness are estimates, and it has not been compared with recordings. CC16 selects the pickups in four steps (both, centre, bridge, out of phase). CC17 sets the tone switches: 8 × the sum of Soft 1, Medium 2, Treble 4 and Brilliant 8. All off is silent, as on the real one. Both act on the next notes.
- **Yamaha CP-80** (1978): the electric grand, a real piano action with short strings and a pickup under each. Its relatives are on Billy Joel's "My Life" and Keane's "Somewhere Only We Know". Tuning, string stiffness and the change from one to two strings per note come from Yamaha's [service manual](https://www.synthxl.com/yamaha-cp-80/). Hammers and decay are estimates, and it has not been compared with recordings. The whole panel works. Bass, Middle, Treble and Brilliance Level are computed from the circuit in that manual, which gives Yamaha's own test levels within 2.5 dB. With the knobs at 5 they change nothing. The tremolo swings between left and right, 0.8 to 10 Hz and 15 to 40 %. Controllers: CC40 Bass, 41 Middle, 42 Treble, 43 Brilliance (low, medium, high), 44 Tremolo on, 45 Depth, 46 Speed.

**Plucked and struck instruments**

- **Plucked:** Concert Harp, Nylon Guitar, Steel-String Guitar, Ukulele, Banjo, Purple Toy Guitar, Koto, Upright Bass, Pizzicato Strings, Harpsichord, Kalimba
- **Struck:** Hammered Dulcimer, Clavichord, Toy Piano, Marimba, Vibraphone, Xylophone, Kids' Xylophone, Glockenspiel, Celesta, Tubular Bells

Each note is a set of vibration modes worked out from the pitch, stiffness and losses of the string or bar, where it is played, how soft the finger or mallet is, and the body. The values are estimates, but how long marimba, xylophone and glockenspiel ring follows single notes of the [University of Iowa's samples](https://theremin.music.uiowa.edu/MIS.html). Harp, dulcimer, koto, kalimba, marimba, xylophone, glockenspiel and toy piano ring on after you release the key. The harpsichord ignores velocity.

**Home keyboards**

- **PSR-36** Piano, Elec. Piano, Harpsichord, Music Box, Vibes, Brass, Horn, Flute, Oboe, Clarinet, Strings, Jazz Organ and Elec. Guitar: two-operator FM with the four wave shapes of the YM3420, the PSR-36's chip. All 32 voices were fitted to a [direct recording of a real one](https://www.youtube.com/watch?v=DMauPXLoKyw): on single notes the overtones are now about 4 dB off on average, before it was 14. Wah Brass, Cosmic, Vibes and Pop Synth are the least close. As in the [owner's guide](https://www.deepsonic.ch/deep/docs_manuals/yamaha_psr-36_anleitung_manual.pdf), velocity is ignored and CC64 sustains.
- **The panels of the PSR-36 and PSR-16** (web page, app and plugin window, `web/psr.js`): all 32 voices, the Digital Synthesizer, 16 rhythms, Auto Bass Chord, chord sequencer and demonstration. The PSR-36 also has duet, variations, custom drummer and keyboard percussion. Layout from photographs, behaviour from the owner's guides. The drums were measured from the same recording, but not the crash cymbals. How fast each voice stops when a key is let go, Bass 1, and the demonstration song (William Tell: notes, bass, drums, key, speed and sounds) follow the same recording. The other bass voices, the rhythm patterns and what each slider step does are guesses, and so is part of the order of the drum keys. Shapes, places and colours were measured in the photographs. The panel is somewhat larger than the real one, to be readable. The small plate of songs, which the real ones do not have, opens larger with a click: each keyboard's own demonstration (*William Tell* on the PSR-36, Mozart's K. 545 on the PSR-16), *Greensleeves* from the PSR-36 guide, and more. The accompaniments are this page's own. The K. 545 file was set by Alejandro Sierra for the [Mutopia Project](https://www.mutopiaproject.org/ftp/MozartWA/KV545/K545-1/), CC BY-SA 3.0. The engine takes the settings as CC 52–61, bass, chords and drums on MIDI channels 14–16. In a music program the rhythm needs the window open and follows only the keys played there. `test/psr.py` checks it all.
- **Purple Toy Guitar:** a 2001 toy, drawn from a photograph. Its voice was measured from a recording of a red guitar with the same notes: 60 cycles of a 32-step wave, however long the key is held. Its Do sounds near F♯, 6.1 semitones below the C you press. Notes 36, 38 and 42 are its drums, which are guesses, like the demo tune.
- **Kids' Xylophone:** eight rainbow bars, C6 to C7. Like most such toys it has steel bars, so it is really a small glockenspiel. How long they ring is an estimate.
- **PSR-16 Piano:** the PSR-36 piano with less bass. That difference is a guess.
- **The Conn theatre organs:** two manuals, pedals, stop tabs, percussion, a Leslie and a rhythm unit. They ignore velocity.

  | Pick | If you want |
  |---|---|
  | **Conn Trinidad 553** | The most tabs, 36. Seven of them are estimates until its manual arrives |
  | **Conn Theatrette 552** | The best documented one, with its own 30 tabs, Chime Harmonic among them |
  | **Conn Minuet 544** | The 552's sister: the same sound and tabs, with an upper keyboard that lies higher |

  A Conn 545 will follow when its manual arrives. The voices and how they work follow the [service manual of the 544 and 552](docs/conn-sources.md): their levels across the keyboard, the keying, the tremolos, the percussion and the modifier buttons. The 553's tabs are laid out as in a [film of one](https://www.youtube.com/watch?v=QrgQt-ro_70). The tone filters, rhythm patterns, tremolo depths and some other details are estimates.
  [Where the Conn's numbers come from](docs/conn-sources.md) gives the printed manual page, the arithmetic and the status of each value, so you can check them. The [audit](docs/conn-audit.md) lists open questions. The 545/553 Type 1 service manual and schematic supplement are on order. Hardware differences remain open.

  Open `demo/Conn-553.html` for the organ or `demo/open-grand.html` for the piano. Both run offline. Under the pedals, **Play solo** isolates an estimated stop. **Restore setup** recalls the registration, modifiers, tempo, rhythm, room and voicing from before the first audition. A running rhythm restarts from beat one. **Expression** (MIDI CC 11) adjusts the whole web organ output with a smoothed square-law gain.

  MIDI channel 1 plays the upper manual, 2 the lower and 3 the pedals, lowest note only. Any other channel plays the upper. These controllers work it, on from 64:

  | CC | Does |
  | --- | --- |
  | 14, 15, 20–23 | Pedal: Tuba 16, Diapason 16, Bourdon 16, Flute 8, String Bass, Sustain |
  | 24–28 | Accompaniment: Tuba, Diapason, Cello, French Horn, coupler 4 |
  | 29–31 | Accompaniment Tibia 8 and 4, Nazard 2⅔ |
  | 85, 86 | General Tremolo Light, Full. Both together are fast and heavy |
  | 87, 89 | Tibia Leslie fast, slow |
  | 90, 102–106 | Solo: Brass Trumpet, Clarinet, Horn Diapason, Viole d'Orchestre, Soft String, Vox Humana |
  | 107–110 | Solo coupler 16, Unison Off, coupler 4, Kinura |
  | 111–118 | Solo Tibia 16, 8, 5⅓, 4, Nazard 2⅔, 2, 1⅗, 1 |
  | 70–75 | Banjo, Mandolin, Piano, Guitar, Harpsichord, String Harp |
  | 76, 77 | Single Touch, Tibia Repeat |
  | 78, 79 | Chorus, fast Tibia attack |
  | 80, 81 | Tibia sustain Reverb, Long |
  | 82 | Modifier: 0 Normal, 1 No Trem, 2 Bright, 3 Tibia, 4 Mellow, 5 Full |
  | 83 | Chime Harmonic, on the 552 and 544 only |
  | 3, 9 | Rhythm 0 (off) to 11, tempo |

**Which controls work:** Output, Voicing (brightness) and A4 Tuning work on everything. Touch works on whatever follows velocity. Concert Room and Stereo Width work on all but the PSR keyboards, the Rhodes and the Wurlitzer, which are mono. The rest shape the grand, upright, honky-tonk and fortepiano only.

## CPU use

Share of the time available per 128-frame block on one Raspberry Pi 5 core at 48 kHz, with the hall on and Zynthian's default `powersave` governor. Averages are from one run. The last column is the slowest single block across several runs, because the clock speed varies.

| Quality | 8-note chords, average | Pedal down, 12 notes/s at mixed velocities, average | Slowest block seen |
|---|---|---|---|
| Eco | 7 % | 9 % | 39 % |
| Balanced | 13 % | 19 % | 54 % |
| Full (default) | 33 % | 42 % | 71 % |

If other instruments or effects run at the same time and you hear crackles, set Quality to Balanced.

To measure your own machine: `./build/host build/open-grand.lv2 time 128`

## Differences from upstream

- **Tuning:** the original piano sits near A4 = 442.4 Hz. This port plays at 440 Hz, so it is in tune with other instruments. The stretch tuning between keys is unchanged.
- **Velocity:** upstream switches between five separately fitted hammer layers. This port shapes each strike so that its spectrum moves gradually from one layer to the next. At Full quality it also mixes both layers near a changeover. Eco and Balanced do not, so small steps remain there.
- **Evenness:** at the same velocity, about 15 pairs of neighbouring keys in the fitted piano differ by more than 3 dB. This port corrects 80 % of each key's deviation by default.
- **Repaired keys:** some keys do not match their neighbours in the fitted piano. F#5, C#4, A3, F#3, C#3, D#3, E3 and D#6 swell in instead of being struck, D4 and D#4 die away too fast, and F5 is dull next to a bright G5. From F6 up, and on A#5 and C#6, the overtones step between dull and bright every few keys. `tools/repair.py` corrects these and leaves the other keys as fitted.
- **Pedal:** upstream treats anything above half as fully down, and a damped note cannot be caught again. Here the dampers lift gradually between about CC64 = 32 and 83, and lifting them frees notes that are still sounding.
- **Repeated notes:** upstream fades out the old note. Here the last strike keeps ringing, somewhat reduced, under the new one.
- **Sympathetic strings:** four partials per string instead of one, and a stronger exchange by default.
- **ARM:** upstream's native plugin uses scalar code on ARM. This one uses NEON.
- **Compiler:** upstream's native engine builds with Clang and MSVC. This one also builds with GCC.
- **Wrapper:** the JUCE plugin and its editor are replaced by a small LV2 wrapper with the same MIDI, pedal and limiter behaviour.

With these extensions switched off, the engine's output matches upstream's reference solver to within 0.00001 of full scale. The `parity` test checks this.

## Play it in a browser

[This page](https://tom-neverwinter.github.io/open-grand-lv2/) runs the plugin itself, compiled to WebAssembly. Play it with a mouse, touch, computer keys or a MIDI keyboard.

`web/build.py` builds it as one file, `demo/open-grand.html`, which also opens straight from disk:

```bash
pip install ziglang
python web/build.py /usr/include      # the folder that holds the lv2 headers
```

## Development

| Path | Contents |
|---|---|
| `src/` | LV2 wrapper, NEON vector type, plugin description, presets and the Zynthian screen |
| `src/keyboards.h` | The PSR and electric pianos |
| `src/organ.h` | The Conn organ |
| `src/resonators.h` | The plucked and struck instruments |
| `web/` | The browser version, and the window of the plugin |
| `plugin/` | The JUCE wrapper: VST3 and standalone app |
| `test/host.cpp` | Small LV2 host with tests, timing and a WAV demo |
| `tools/gen.py` | Runs upstream's adapter, fixes its output for GCC and adds this port's extensions |
| `tools/repair.py` | Repairs uneven keys: makes `src/lune.bin` from upstream's file (needs numpy) |
| `tools/spectrum.py` | Measures the hammer layers into `src/envelope.h` (needs numpy, only if `lune.bin` changes) |
| `vendor/open_grand/` | Unmodified upstream files, with the commit in `UPSTREAM.txt` |

```bash
ctest --test-dir build -j2                       # engine parity and plugin tests
mkdir -p demo
./build/host build/open-grand.lv2 demo demo      # renders a WAV at each quality level
```

## Credits and licence

The code is under the [MIT licence](LICENSE), like Open Grand itself.

The fitted parameters, in `lune.bin` and the room geometry, are adapted by Open Grand, and for the repaired keys changed here, from two sources under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/):

- [The bitKlavier Grand](https://bitklavier.com/the-bitklavier-grand/), Princeton University: piano calibration
- [Open Database of Spatial Room Impulse Responses](https://doi.org/10.5281/zenodo.4116247), Detmold University of Music: concert hall

This port changes the tuning, key loudness, strike spectrum and resonance, as described above. The piano picture comes from Open Grand (MIT). Full credits are in [`NOTICE.txt`](vendor/open_grand/NOTICE.txt). Keep that file with any copy of the plugin.
