# Offline score player

Open demo/Conn-553.html in a current desktop browser. Play starts Scott Joplin’s *The Entertainer* once. The Entertainer button under Rhythm restarts the piece and switches on looping. This is an added score preset. The eleven modeled drum patterns are separate. Starting a score silences any active drum pattern. The score uses Speed, while the drum unit uses Tempo.

The right hand plays the solo manual and the left plays accompaniment. Select Left hand to practice the melody over a repeating accompaniment. Hands + pedal bass routes left-hand notes below C3 to the pedals and raises notes below C2 by octaves. The pedal engine selects one pitch. Both hands preserves the original pitches, including notes outside the drawn keyboards. Keep Both hands, 100% and the Theatre registration for a repeatable first listen. Pause, seek and resume reconstruct held notes with fresh attacks. Changing instrument stops playback.

## File formats

Open & play file reads a sequence locally and starts it. You can also drop a file onto the page. If the browser requires another click, press Play. Imports skip more than one second of leading silence on initial play. Known project WAV filenames select their corresponding built-in scores. The player does not convert arbitrary recordings to MIDI. No network, sample bank or MIDI device is needed.

- Format 0/1 metrical MIDI uses the file tempo map and note velocities. Conn ignores velocity. Channel 10 is skipped. Track-local CC64 extends note durations. Ordinary scores ignore other controller data, program changes and pitch bends. The three-track Conn format below opts into stop automation.
- Uncompressed score-partwise MusicXML supports pitches, chords, rests, multiple voices, ties, chromatic transposition and sound tempo markings. Default tempo is 120 BPM. Playback follows written order. For repeats, ornaments, dynamics or complex parts, export a performance MIDI from a notation editor. Scanned pages and PDFs require recognition first.
- Imported scores default to one manual. For Conn choose Split at C4 or Channels / staves for two hands. MIDI channels 1, 2 and 3 correspond to solo, accompaniment and pedals. Other non-drum channels go to solo. For MusicXML the part index plus staff index selects the manual, capped at the pedals. Split + pedal bass also routes notes below C3 to the pedals.
- Limits are 8 MiB, 150,000 playable notes and MIDI pitches 21–108. Use trusted files.

## Source and tests

[Mutopia 263](https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=263) supplies the [public-domain MIDI](https://www.mutopiaproject.org/ftp/JoplinS/entertainer/entertainer.mid), music ID Mutopia-2016/11/25-263. The original two tracks have 1,394 and 1,227 notes at about 72 BPM. SHA-256 of web/entertainer.mid is 33e4e81ee64ffb2edf90d1c6a1ddee7276507296bfb915c2bb775231a467f066. The [MIDI reader](https://github.com/Tonejs/Midi) is bundled with its MIT notice in web/. The MusicXML reader is in web/score.js. The web build embeds all assets.

Run the normal web build, then run the following from the repository root.

- node test/entertainer.cjs --wav renders the default arrangement to demo/The-Entertainer-Conn-553-v2.wav at 48 kHz stereo, with a three-second release tail. It checks note count, peak, end state and loop crossing.
- node test/conn-audit.cjs checks the 552 pulse chart and reports known issues documented in conn-audit.md.
- Load test/timing.musicxml in the player. It should show six seconds. With Channels / staves selected, the upper C/E chord and lower C start together. G starts at one second and continues through the tempo change to four seconds, then C closes the test.

The reviewed player reused the existing embedded engine. Rebuild from C++ before evaluating changes to src/organ.h.

## Repeated notes in the original WAV

The first offline renderer sorted raw floating-point times without the player's overlapping-note guard. For 34 same-key transitions the old release sorted just after the next attack. At 211.250 and 237.917 seconds four notes were cut together (MIDI 72, 60, 54, 51). The web player already counted overlapping owners. Its sustained key sets were unchanged at 44.1, 48 and 96 kHz with the default routing and speed.

Both paths now use scheduleScore in web/score.js. Group near-equal times before sorting note-offs ahead of note-ons. Keep the independent per-key pairing check in test/entertainer.cjs because counting attacks alone failed to catch the error. The original MIDI and registration are unchanged.

## Conn test performances

Click a title under **Play a sequence** to play it immediately. Leave routing at **Channels / staves** and speed at **100%** for the reference performance. Watch the tabs light as the arrangement changes. Stop restores the previous stops and rhythm selection. A restarted rhythm starts on beat one, so starting from a seek point or resuming midway through a bar may shift the drum accents. The rhythm unit rounds the tempo to 1.5 BPM steps at alternate speeds.

| Time | Good King Wenceslas · 136 BPM | Voltage After Midnight · 124 BPM |
| --- | --- | --- |
| 0:00 | String Harp and slow Leslie | Mellow guitar and String Bass |
| 0:07–0:08 | March, harpsichord and fast keying | Short chord stabs and Teen Beat |
| 0:21–0:23 | Clarinet and soft tremolo | Clarinet and fast Leslie |
| 0:37–0:39 | Sustained tibias and soft string | Vox Humana, slow rotor, drums off |
| 0:44–0:47 | Trumpet and octave doubles | Mandolin and Tibia Repeat over Bounce |
| 0:54–1:05 | Chorus, then full brass cadence | Fast rotor, Viole and octave replies |
| 1:14–1:16 | Opening chimes return | Pedal resolution and rotor tail |

The holiday piece is a new arrangement of the traditional carol. Voltage After Midnight is original. See tools/conn-songs.cjs for the pitches, MIDI markers and stop lists. Run `node tools/conn-songs.cjs` to regenerate the three MIDI files, rebuild the web player, then run `node test/conn-songs.cjs --wav` to verify the embedded MIDI against disk and render stereo audio with a three-second tail.

The player recognizes exactly three note tracks named `Conn 553 | Solo`, `Conn 553 | Lower` and `Conn 553 | Pedals`, on MIDI channels 1, 2 and 3 respectively. Keep these names and order when editing. The solo track carries the 48 tab CCs, CC82 modifier, CC9 tempo and CC3 rhythm from src/organ.h. Each piece initializes all 51 controls and changes only the ones needed for each section. Ordinary General MIDI players may interpret these controls differently. The WAV uses the Conn engine throughout.


## Deck the Halls · Frost and Fire

This arrangement of the traditional Nos Galan tune starts in G at 142 BPM. Listen for the chime pattern over alternating pedals, the first harpsichord entry at 0:07, sustained strings at 0:34 and the modulation to A at 0:44. At 1:11 the opening bell pattern returns above the brass. The player uses the same MIDI and registrations as the stereo render.

For a file-picker check, choose each MIDI individually with Open & play file. Confirm its filename, Channels / staves routing, the Pause button and an advancing time display. Stop should restore the previous tabs. Choosing Good-King-Wenceslas.wav should announce a match by filename and run the embedded Good King Wenceslas sequence.
