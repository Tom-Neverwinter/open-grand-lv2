#pragma once
// The other instruments: Yamaha home keyboards and electric pianos. Mono, no samples.
// Approximations from documents, not measured from the real instruments.
#include "preamp.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>

class Keyboards {
public:
    // The values of the Instrument control. GRAND, UPRIGHT, HONKY_TONK and FORTEPIANO are
    // played by Lune. HARP to TOY_PIANO, and STEEL_GUITAR onwards,
    // by Resonators. The Conns are played by Organ. 46 is kept for the Conn 545.
    enum Model { GRAND, PSR36, PSR16, CONN, ELECTRIC, HARPSICHORD, MUSIC_BOX, VIBES, UPRIGHT, HONKY_TONK, TINE, REED,
                 FORTEPIANO, HARP, GUITAR, DULCIMER, MARIMBA, TOY_PIANO,
                 BRASS, HORN, FLUTE, OBOE, CLARINET, STRINGS, JAZZ_ORGAN, ELECTRIC_GUITAR,
                 STEEL_GUITAR, CLAVINET = STEEL_GUITAR + 14, ELECTRIC_GRAND, CONN_552, CONN_544, TOY_GUITAR, KIDS_XYLOPHONE, LAST = KIDS_XYLOPHONE };
    static bool conn(int model) { return model == CONN || model == CONN_552 || model == CONN_544; }
    static bool home(int model) { return (model >= PSR36 && model <= VIBES && model != CONN) || (model >= BRASS && model <= ELECTRIC_GUITAR); }
    // The panel of the PSRs, by controller number. 0 is off, or as the instrument starts.
    // Voices count from 1: 32 of the orchestra, 8 for the bass, 8 for the chords.
    enum Panel { VOICE = 52, BASS_VOICE, CHORD_VOICE, SUSTAIN, SPECTRUM, BRILLIANCE, ENVELOPE, VIBRATO, DETUNE, SYNTHESIZER, PANEL_END };
    int panel[PANEL_END - VOICE] = {};
    int set(int control) const { return panel[control - VOICE]; }
    float tuning = 1, tone = 0;                // frequency ratio, and -1 mellow to 1 bright
    float vibrato = 0;                         // 0 to 1, the knob of the Wurlitzer
    bool pedal = false;
    Preamp preamp;               // the panels of the Rhodes Stage 73 and the CP-80
    float swing[88] = {};                      // loudness of each key, for the display

    void init(int sampleRate) { rate = float(sampleRate); drawWave(); reset(); }
    void reset() {
        for (auto& key : keys) key = {};
        for (auto& part : parts) for (auto& key : part) key = {};
        for (auto& key : kit) key = {};
        std::fill(std::begin(swing), std::end(swing), 0.f);
        lfo = lfo2 = low = bass = load = before = 0;
    }
    // Only the electric pianos respond to velocity. A soft repeat never cuts a louder note.
    void press(int m, int velocity) {
        Key& key = keys[m - 21];
        key.down = key.attack = true;
        key.strength = std::max(key.level, std::pow(velocity / 127.f, 1.4f));
    }
    void release(int m) { keys[m - 21].down = false; }
    // The accompaniment of the PSRs: bass, chords and drums. Here velocity is the volume.
    void back(int part, int m, int velocity) {
        if (part == 2 && (m < DRUMS || m >= DRUMS + DRUM_KEYS)) return;
        Key& key = part == 2 ? kit[m - DRUMS] : parts[part][m - 21];
        key.down = velocity > 0;
        if (!velocity) return;
        key.attack = true;
        key.strength = velocity / 127.f;
        if (part == 2 && m == 83) kit[84 - DRUMS].bright = 0;  // the closed cymbal stops the open one
    }

    // Interleaved stereo, like the piano. At most 128 frames.
    const float* render(int model, int n) {
        std::fill(out, out + 2 * n, 0.f);
        if (model == TINE || model == REED) {
            electric(n, model == REED);
            speaker(n, model == REED ? 6500 : 12000, model == REED ? 90 : 20);
            if (model == TINE) preamp.bassBoost(out, n, rate);
        } else if (model == TOY_GUITAR) {
            toy(n);
            speaker(n, 9000, 60);
        } else {
            fm(keys, n, edited(orchestra(voiceOf(model)), stops(voiceOf(model))), true);
            const bool held = std::exchange(pedal, false);  // the pedal is for the melody
            fm(parts[0], n, bassVoice(set(BASS_VOICE)), false);
            fm(parts[1], n, chordVoice(set(CHORD_VOICE)), false);
            pedal = held;
            percussion(n);
            speaker(n, 4000, model == PSR16 ? 180 : 100);  // 4 kHz from the recording, the low end a guess
        }
        for (int i = 0; i < n; i++) out[2 * i + 1] = out[2 * i];
        return out;
    }

private:
    static constexpr float TAU = 6.283185307f;
    struct Key { bool down = false, attack = false; float phase = 0, phase2 = 0, level = 0, bright = 0, strength = 0, last = 0, before = 0, slip = 0; uint32_t noise = 1; };
    static constexpr int DRUM_KEYS = 27, DRUMS = 70;  // the lowest drum key of the PSR-36, A#3 in Yamaha's numbers
    Key keys[88], parts[2][88], kit[DRUM_KEYS];
    float rate = 48000, lfo = 0, lfo2 = 0, low = 0, bass = 0, load = 0, before = 0, out[256] = {};

    float step(float note) const { return TAU * 440 * tuning * std::exp2((note - 69) / 12) / rate; }
    float decibels(float perSecond) const { return std::pow(10.f, -perSecond / (20 * rate)); }

    // Two-operator FM, as in the YM3420 of the PSRs, which has four wave shapes. The 32 voices were measured
    // from a direct recording of a PSR-36: the spectra of single notes gave ratio, shapes, depth and feedback,
    // and their change over time the envelopes. Slopes over the keyboard come from a few notes each.
    struct Patch {
        int ratio, carrier;            // modulator and carrier, relative to the note
        float index, perOctave;        // radians at C2, and dB lost per octave above it
        float dullTo, dullFast, dull;  // modulator: falls fast to a level, then slowly. dB/s
        float fallTo, fallFast, fall;  // the same for the carrier. 0 holds the note
        int shape;                     // of the carrier: 0 sine, 1 sine times its size, 2 half sine, 3 half sine squared
        float tremolo, gain;
        float attack = .002f, dullAttack = 0, feedback = 0, vibrato = 0;  // s, s, share of index, depth
        int inner = 0;                 // shape of the modulator
        float astray = 0, both = 0, sway = 6.2f, off = 300;  // added to its ratio; its loudness if heard beside the carrier, not through it; Hz of the vibrato; dB/s when the key is let go
    };
    static float shaped(int shape, float phase) {
        const float x = std::sin(phase);
        return shape == 0 ? x : shape == 1 ? x * std::abs(x) : x <= 0 ? 0 : shape == 2 ? x : x * x;
    }
    // The 32 voices in the order of the panel, each button's upper then lower.
    static const Patch& orchestra(int voice) {
        static constexpr Patch brass1{1, 1, 2.14f, 0, .766f, 8.25f, 0, 1, 24.8f, 0, 0, 0, .0683f, .0026f, 0, .277f, .0043f, 3};
        static constexpr Patch brass2{1, 1, 3.86f, 3.16f, .662f, 10.9f, 0, .78f, 9.6f, 0, 3, 0, .139f, .0113f, 0, .175f, .0043f};
        static constexpr Patch sax{4, 1, 1.45f, 1.16f, .46f, 100, 0, .75f, 12, 0, 2, 0, .127f, .00331f, 0, .18f, .002f, 2, 0, 0, 5.3f};
        static constexpr Patch horn{1, 1, 1.63f, 0, .265f, 10.3f, 0, .452f, 4.95f, 0, 1, 0, .0828f, .0271f, .0728f, 0, 0, 2};
        static constexpr Patch wahBrass{1, 1, 4.39f, 2.09f, .11f, 5.39f, 0, 1, 0, 0, 3, 0, .176f, .0747f, .138f, .6f, .0043f};
        static constexpr Patch flute{1, 1, .643f, 2.19f, .631f, 104, 0, 1, 0, 0, 0, 0, .0646f, .0276f, 0, .38f, 0, 2};
        static constexpr Patch oboe{1, 4, 3.12f, 2.22f, .928f, 37.5f, 0, .493f, 19.8f, 0, 0, 0, .0644f, .00265f, 0, .264f, 0, 1};
        static constexpr Patch clarinet{4, 1, .723f, 1.38f, .916f, 9.02f, 0, 1, 0, 0, 0, 0, .0544f, .015f};
        static constexpr Patch cello{1, 1, 1.7f, .176f, .897f, 5.52f, 0, 1, 0, 0, 3, 0, .146f, .04f, 0, .498f, .0046f, 3, .0002f, 0, 7};
        static constexpr Patch strings{3, 1, 1.08f, 2.32f, .53f, 6.58f, 0, .428f, 12.4f, 0, 3, 0, .136f, .0747f, 0, .621f, .0046f, 3, .00302f};
        static constexpr Patch synthOrgan{1, 1, 1.02f, .545f, 1, 0, 0, 1, 0, 0, 3, 0, .115f, .0052f, 0, .651f, 0, 1};
        static constexpr Patch jazzOrgan{4, 1, .0452f, 0, 1, 0, 0, 1, 0, 0, 0, 0, .0628f, .006f};
        static constexpr Patch pipeOrgan1{8, 1, 0, 0, 1, 0, 0, 1, 0, 0, 3, 0, .0944f, .01f, 0, 0, 0, 3, 0, .35f};
        static constexpr Patch pipeOrgan2{4, 1, .278f, 0, 1, 0, 0, 1, 0, 0, 3, 0, .0637f, .01f, 0, 1, 0, 3, 0, 1};
        static constexpr Patch fantasy{2, 1, .4f, 1, 1, 0, 0, 1, 0, 3, 0, 0, .0705f, .05f, 0, 1, 0, 2, .0116f};
        static constexpr Patch cosmic{1, 1, 2.58f, 1.37f, 1, 0, 0, 1, 0, 0, 3, 0, .176f, .00617f, 0, .563f, .005f, 3};
        static constexpr Patch blueSynth{4, 1, 4.98f, 2.16f, 1, 0, 0, 1, 0, 0, 2, 0, .0797f, .00515f, 0, .264f, .0018f, 2, 0, 0, 5.3f};
        static constexpr Patch popSynth{1, 1, 4.02f, 0, 1, 0, 0, 1, 0, 0, 2, 0, .0908f, .00601f, 0, .642f, 0, 2, .00912f, .8f};
        static constexpr Patch slapSynth{1, 1, 6.13f, 0, .0451f, 39.3f, 3.95f, .574f, 20.5f, 8.15f, 1, 0, .103f, .00428f, 0, .142f};
        static constexpr Patch funkSynth{1, 1, 2.06f, .691f, 1, 0, 10.1f, 1, 0, 9, 1, 0, .0974f, .00237f, 0, .178f, 0, 2};
        static constexpr Patch percus1{1, 1, 1.2f, 0, .01f, 91.4f, 29.5f, 1, 0, 46.7f, 0, 0, .173f, .002f, 0, 0, 0, 3};
        static constexpr Patch percus2{2, 1, 1.19f, 0, .0102f, 250, 43.5f, 1, 0, 58.7f, 0, 0, .166f, .002f, 0, 0, 0, 1};
        static constexpr Patch electricPiano{1, 1, .3f, 0, .05f, 250, 0, 1, 0, 9.5f, 3, 0, .151f};
        static constexpr Patch piano{3, 1, 1.82f, 2.45f, 1, 0, 2.53f, 1, 0, 7, 0, 0, .0619f, .002f, 0, .145f};
        static constexpr Patch banjo{2, 1, 2.65f, 0, 1, 0, 16.2f, .3f, 120, 35, 3, 0, .3f, .00221f, 0, 0, 0, 3};
        static constexpr Patch harpsichord{2, 1, 3.07f, 0, 1, 0, 0, 1, 0, 24, 3, 0, .182f, .00287f, 0, .188f, 0, 3, .00142f};
        static constexpr Patch electricGuitar{1, 1, 8.89f, .724f, .404f, 0, 3.72f, 1, 0, 6.04f, 3, 0, .104f, .002f, 0, .0318f, 0, 1, .00221f};
        static constexpr Patch jazzGuitar{1, 1, 1.24f, 1.28f, 1, 0, 7, 1, 0, 10, 0, 0, .0885f, .00674f, 0, .499f, 0, 1};
        static constexpr Patch musicBox{2, 1, 5.48f, 5, 1, 0, 8.49f, 1, 0, 29.6f, 0, 0, .109f, .002f, 0, .25f, 0, 2};
        static constexpr Patch vibes{8, 1, .3f, 0, .15f, 150, 0, 1, 0, 8, 0, .5f, .11f, .0104f};
        static constexpr Patch koto{3, 1, 3.17f, 2.84f, 1, 0, 47.5f, .3f, 120, 43.5f, 3, 0, .3f, .00298f, 0, .113f, 0, 1};
        static constexpr Patch bells{4, 1, .101f, 0, .215f, 8.45f, 0, 1, 0, 13, 0, .5f, .132f, .00581f, 0, 0, 0, 0, .65f};
        static const Patch* const all[32] = {&brass1, &brass2, &sax, &horn, &wahBrass, &flute, &oboe, &clarinet,
            &cello, &strings, &synthOrgan, &jazzOrgan, &pipeOrgan1, &pipeOrgan2, &fantasy, &cosmic,
            &blueSynth, &popSynth, &slapSynth, &funkSynth, &percus1, &percus2, &electricPiano, &piano,
            &banjo, &harpsichord, &electricGuitar, &jazzGuitar, &musicBox, &vibes, &koto, &bells};
        return *all[std::clamp(voice, 0, 31)];
    }
    // dB/s after the key is let go, from the same recording. Where every note there faded by itself, a guess: 300, or for
    // the ones that ring, less.
    static float stops(int voice) {
        static constexpr float all[32] = {260, 340, 480, 220, 250, 650, 760, 960, 290, 330, 500, 1270, 430, 230, 630, 210,
            540, 300, 600, 650, 700, 660, 90, 740, 470, 440, 600, 550, 80, 150, 450, 650};
        return all[std::clamp(voice, 0, 31)];
    }
    static const Patch& chordVoice(int choice) {  // Piano, E. Piano, Organ, Guitar, Brass, Strings, Synth 1 and 2
        static constexpr int voices[8] = {23, 22, 11, 27, 0, 9, 16, 17};
        return orchestra(voices[std::clamp(choice - 1, 0, 7)]);
    }
    static const Patch& bassVoice(int choice) {   // Bass 1 and 2, E. Bass 1 and 2, Tuba, Music Box, Synth 1 and 2. Guesses
        static constexpr Patch bass1{1, 2, 2.29f, 0, .398f, 82.6f, 0, 1, 0, 22.1f, 0, 0, .28f, .003f, 0, .519f, 0, 1};  // measured in the demonstration song
        static constexpr Patch bass2{2, 1, 1.1f, 0, .3f, 30, 5, .6f, 15, 8, 0, 0, .13f};
        static constexpr Patch electricBass1{1, 1, 3.2f, 0, .4f, 25, 4, .7f, 10, 5, 0, 0, .11f};
        static constexpr Patch electricBass2{3, 1, 2.4f, 0, .15f, 70, 5, .7f, 12, 6, 0, 0, .11f};
        static constexpr Patch tuba{1, 1, 1.5f, 0, .8f, 3, 0, .9f, 3, 0, 0, 0, .11f, .02f, .03f, .3f};
        static constexpr Patch synthBass1{1, 1, 5.5f, 0, .2f, 35, 2, .7f, 12, 3, 2, 0, .18f, .002f, 0, .3f};
        static constexpr Patch synthBass2{2, 1, 3.5f, 0, .3f, 20, 2, .8f, 10, 3, 0, 0, .1f, .002f, 0, .3f};
        static const Patch* const all[8] = {&bass1, &bass2, &electricBass1, &electricBass2, &tuba, &orchestra(28), &synthBass1, &synthBass2};
        return *all[std::clamp(choice - 1, 0, 7)];
    }
    // The Digital Synthesizer, five sliders from 1 to 5. The manual says what each does, not by how much.
    Patch edited(Patch voice, float off) const {
        voice.off = off;
        if (!set(SYNTHESIZER)) return voice;
        if (const int x = set(SPECTRUM)) voice.ratio += x - 1;
        if (const int x = set(BRILLIANCE)) voice.index *= std::exp2(.7f * (x - 3));
        static constexpr float attacks[5] = {.002f, .02f, .07f, .18f, .4f}, depths[5] = {0, .002f, .004f, .008f, .014f};
        if (const int x = set(ENVELOPE)) voice.attack = attacks[std::min(x, 5) - 1];
        if (const int x = set(VIBRATO)) voice.vibrato = depths[std::min(x, 5) - 1];
        return voice;
    }
    // The 25 drums of the PSR-36, as synthesized stand-ins for its samples. Pitch, length and loudness are from the
    // same recording, but for the two crash cymbals. Which key plays which of them is partly a guess.
    // Hz, added Hz at the stroke, second tone as a ratio, tone and its seconds, noise and its seconds, bright noise.
    struct Drum { float hz, sweep, twin, tone, ring, hiss, fade; bool bright; };
    void percussion(int n) {
        static constexpr Drum drums[DRUM_KEYS] = {
            {180, 20, 0, .17f, .078f, .02f, .01f, true}, {63, 60, 0, .55f, .03f, .28f, .008f, false}, {114, 30, 0, .2f, .135f, .17f, .01f, false},   // low bongo, bass drum, tom 3
            {360, 30, 0, .11f, .04f, .02f, .01f, true}, {165, 40, 0, .2f, .056f, .17f, .01f, false}, {309, 20, 1.42f, .055f, .046f, .02f, .01f, false},  // high bongo, tom 2, low conga
            {212, 40, 0, .16f, .075f, .17f, .01f, false}, {167, 40, 0, .2f, .04f, .28f, .045f, false}, {551, 0, 0, .05f, .043f, .01f, .01f, false},    // tom 1, snare, high conga
            {174, 40, 0, .19f, .04f, .16f, .04f, false}, {485, 0, 2.37f, .035f, .022f, .02f, .01f, true}, {549, 0, 2.26f, .06f, .009f, .04f, .008f, true},  // snare 2, low timbale, rim shot
            {614, 0, 1.43f, .035f, .024f, .02f, .01f, true}, {0, 0, 0, 0, 0, .05f, .02f, true}, {0, 0, 0, 0, 0, .05f, .12f, true},                  // high timbale, closed and open hi-hat
            {893, 0, 2.41f, .035f, .078f, .01f, .01f, true}, {2618, 0, 1.36f, .01f, .13f, .05f, .13f, true}, {1256, 0, 0, .08f, .03f, .01f, .01f, true},  // low cowbell, ride, high cowbell
            {0, 0, 0, 0, 0, .06f, .5f, true}, {0, 0, 0, 0, 0, .08f, .4f, true}, {2200, 0, 0, .11f, .009f, 0, .01f, true},                            // crash 2, crash 1, claves
            {4855, 0, 1.38f, .012f, .22f, 0, .01f, true}, {0, 0, 0, 0, 0, .04f, .028f, true}, {3527, 0, 1.38f, .008f, .028f, .04f, .06f, true}, {0, 0, 0, 0, 0, .2f, .03f, false},
            {255, 105, 0, .16f, .31f, .1f, .01f, false}, {95, 69, 0, .42f, .43f, .1f, .01f, false}};  // the two falling toms of the demonstration, not on the keys. Here a hand clap ends the row above
        const float strike = 1 - std::exp(-1 / (.0005f * rate));
        for (int d = 0; d < DRUM_KEYS; d++) {
            Key& key = kit[d];
            const Drum& drum = drums[d];
            if (!key.attack && key.level < 1e-5f && key.bright < 1e-5f) { key.level = key.bright = 0; continue; }
            if (key.attack) key.attack = false, key.phase = key.phase2 = key.slip = key.last = key.before = 0, key.level = key.bright = 1, key.noise = 1;
            const float ring = drum.ring > 0 ? std::exp(-1 / (drum.ring * rate)) : 0, fade = std::exp(-1 / (drum.fade * rate));
            for (int i = 0; i < n; i++) {
                key.before += (key.strength - key.before) * strike;
                key.noise = key.noise * 1664525u + 1013904223u;
                const float white = float(int32_t(key.noise)) * 4.6566e-10f;
                key.last += (white - key.last) * .3f;
                float hiss = drum.hiss * key.bright * (drum.bright ? white - key.last : key.last);
                if (d == 24) { key.phase2 += 1 / rate; if (key.phase2 < .03f) hiss *= 1 - std::fmod(key.phase2, .01f) * 90; }  // several hands
                const float turn = TAU * (drum.hz + drum.sweep * key.level * key.level) / rate;
                advance(key.phase, turn);
                advance(key.slip, turn * drum.twin);
                const float tone = std::sin(key.phase) + std::sin(key.slip);
                out[2 * i] += key.before * (drum.tone * key.level * tone + hiss);
                key.level *= d >= 25 && key.level < .35f ? fade : ring;  // the falling toms stop short
                key.bright *= fade;
            }
        }
    }
    int voiceOf(int model) const {  // 0 to 31
        if (set(VOICE)) return set(VOICE) - 1;
        switch (model) {
            case ELECTRIC: return 22;
            case HARPSICHORD: return 25;
            case MUSIC_BOX: return 28;
            case VIBES: return 29;
            case BRASS: return 0;
            case HORN: return 3;
            case FLUTE: return 5;
            case OBOE: return 6;
            case CLARINET: return 7;
            case STRINGS: return 9;
            case JAZZ_ORGAN: return 11;
            case ELECTRIC_GUITAR: return 26;
            default: return 23;
        }
    }
    // The toy guitar. Measured from a recording of a red one of 2001 with the same 13 notes: every key plays
    // 60 cycles of one short sample, however long it is held, in 32 steps per cycle with no smoothing.
    // Overtones in dB, at the start and at the end. The key marked Do sounds 6.1 semitones below C4.
    static constexpr int STEPS = 32, CYCLES = 60;
    float wave[2][STEPS] = {};
    void drawWave() {
        static constexpr float overtones[2][10] = {{-33, -21, -22, -32, -31, -27, -29, -35, -42, -45},
                                                   {-31, -30, -29, -36, -42, -37, -40, -49, -64, -61}};
        for (int end = 0; end < 2; end++) for (int i = 0; i < STEPS; i++) {
            wave[end][i] = 0;
            for (int h = 0; h < 10; h++) wave[end][i] += .35f * std::pow(10.f, overtones[end][h] / 20) * std::cos(TAU * (h + 1) * i / STEPS);
        }
    }
    void toy(int n) {
        drums(n);
        for (int k = 0; k < 88; k++) {
            Key& key = keys[k];
            if (isDrum(k) || quiet(k)) continue;
            if (key.attack) key.attack = false, key.level = 1, key.phase = 0;  // phase in cycles
            const float w = step(k + 21 - 6.1f) / TAU;
            for (int i = 0; i < n && key.phase < CYCLES; i++, key.phase += w) {
                const int at = int(key.phase * STEPS) % STEPS;
                out[2 * i] += wave[0][at] + (wave[1][at] - wave[0][at]) * key.phase / CYCLES;
            }
            key.level = key.phase < CYCLES ? 1 - .6f * key.phase / CYCLES : 0;
            swing[k] = .1f * key.level;
        }
    }
    // Its beat, on three keys below its neck: bass drum, snare, cymbal. A guess: the recording has none.
    static bool isDrum(int k) { return k == 36 - 21 || k == 38 - 21 || k == 42 - 21; }
    void drums(int n) {
        const float strike = 1 - std::exp(-1 / (.0005f * rate));
        for (int k : {36 - 21, 38 - 21, 42 - 21}) {
            Key& key = keys[k];
            if (quiet(k)) continue;
            const bool bass = k == 36 - 21, snare = k == 38 - 21;
            const float fade = decibels(bass ? 300 : snare ? 350 : 900);
            for (int i = 0; i < n; i++) {
                if (key.attack && key.level < 1e-5f) key.phase = 0, key.noise = 1;
                envelope(key, strike, 1, fade, fade);
                advance(key.phase, TAU * (bass ? 90 + 160 * key.level * key.level : 220) / rate);
                key.noise = key.noise * 1664525u + 1013904223u;
                const float hiss = float(int32_t(key.noise)) * 4.6566e-10f, tone = std::sin(key.phase);
                out[2 * i] += key.level * (bass ? .3f * tone : snare ? .06f * tone + .09f * hiss : .05f * hiss);
            }
            swing[k] = .1f * key.level;
        }
    }
    // `melody` is what the player's own hands play. The rest is the accompaniment.
    void fm(Key* keys, int n, const Patch& voice, bool melody) {
        static constexpr float release[3] = {0, 22, 9};  // dB/s with the two sustains, which are guesses
        const float apart = melody && set(SYNTHESIZER) && set(DETUNE) > 1 ? std::exp2((std::min(set(DETUNE), 5) - 1) * 4 / 1200.f) : 0;
        const float strike = 1 - std::exp(-1 / (voice.attack * rate)), off = decibels(melody && set(SUSTAIN) ? release[std::clamp(set(SUSTAIN), 0, 2)] : voice.off), wave = TAU * 3.7f / rate;
        const float open = voice.dullAttack > 0 ? 1 - std::exp(-1 / (voice.dullAttack * rate)) : 1;
        const float shake = TAU * voice.sway / rate;
        for (int k = 0; k < 88; k++) {
            Key& key = keys[k];
            if (melody ? quiet(k) : !key.attack && key.level < 1e-5f) continue;
            const float octave = (k - 15) / 12.f;  // above C2
            const float w = step(k + 21.f), scale = std::exp2(octave / 4);
            // Keep the strongest sidebands below the top of the audio band.
            const float room = std::max(0.f, (.45f * TAU / w - voice.carrier) / (voice.ratio + voice.astray) - 1);
            const float index = std::min(room, voice.index * std::exp2(tone) * std::min(1.f, std::pow(10.f, -.05f * voice.perOctave * octave)));
            const float first = decibels(voice.fallFast * scale), later = decibels(voice.fall * scale);
            const float dullFirst = decibels(voice.dullFast * scale * scale), dull = decibels(voice.dull * scale * scale);
            float sway = lfo, wobble = lfo2;
            for (int i = 0; i < n; i++) {
                if (key.attack) key.bright += (1 - key.bright) * open;
                envelope(key, strike, 1, key.level > voice.fallTo ? first : later, off);
                key.bright *= key.bright > voice.dullTo ? dullFirst : dull;
                wobble += shake;
                const float turn = voice.vibrato > 0 ? w * (1 + voice.vibrato * std::sin(wobble)) : w;
                advance(key.phase, turn);
                advance(key.slip, turn * voice.astray);
                sway += wave;
                const float depth = index * key.bright;
                // The chip feeds back the mean of the last two samples, which stops it from squealing.
                const float mod = shaped(voice.inner, voice.ratio * key.phase + key.slip + voice.feedback * depth * .5f * (key.last + key.before));
                key.before = key.last;
                key.last = mod;
                const float bend = voice.both > 0 ? 0 : depth * mod;
                float x = shaped(voice.shape, voice.carrier * key.phase + bend);
                if (apart > 0) {  // a second player, slightly sharp
                    advance(key.phase2, w * apart);
                    x = .6f * (x + shaped(voice.shape, voice.carrier * key.phase2 + bend));
                }
                x += voice.both * mod;
                if (voice.tremolo > 0) x *= 1 - voice.tremolo * (.5f + .5f * std::sin(sway));
                out[2 * i] += (melody ? voice.gain : voice.gain * key.strength) * key.level * x;
            }
            if (melody) swing[k] = .1f * key.level;
        }
        if (!melody) return;
        lfo = std::fmod(lfo + n * wave, TAU);
        lfo2 = std::fmod(lfo2 + n * shake, TAU);
    }
    // Electric pianos: a tine or reed swings, almost as a pure sine, past a pickup whose response is
    // far from straight. Lengths and distances are in units of the reach of the pickup.
    // The Rhodes gives the change of flux 1 / (1 + y^2). Fitted to published recordings of an A4 and
    // a D#2: Falaize and Helie 2016, Pfeifle and Muenster 2017. In between, and beyond, the swing
    // follows the tine lengths in the cutting chart of the Rhodes service manual.
    // The Wurlitzer gives the change of capacitance of a lopsided reed in a slot, through the load of
    // its amplifier. Fitted to a G2 of the same 2017 paper. How it scales to other notes is an estimate.
    void electric(int n, bool reed) {
        const float strike = 1 - std::exp(-1 / (.001f * rate)), off = decibels(120), ping = decibels(reed ? 200 : 60);
        const float closer = std::exp2(.5f * tone);  // voicing moves the pickup
        const float corner = std::exp(-TAU * 1100 / rate), beat = TAU * 5.75f / rate;  // Hz, from the Wurlitzer manual
        auto capacitance = [](float y) {
            constexpr float slot = .44f;
            if (y > 0) y *= .6f;
            return std::atan(2 * slot / (1 + y * y - slot * slot));
        };
        for (int k = 0; k < 88; k++) {
            Key& key = keys[k];
            if (quiet(k)) continue;
            const float w = step(k + 21.f), octave = (std::max(k, 7) - 48) / 12.f;  // from A4
            const float length = std::exp2(octave * (.0037f * octave - .4535f));     // of the tine
            // Reeds get 1/20 inch shorter per note up to the 20th, then 1/44 inch.
            const int number = std::clamp(k - 11, 1, 64);
            const float inches = number < 21 ? 3 - number / 20.f : 2 - (number - 20) / 44.f;
            const float width = number < 15 ? .155f : number < 21 ? .129f : number < 43 ? .12f : number < 51 ? .11f : .097f;
            const float swingBy = closer * (reed ? 3.6f * std::pow(inches / 2.45f, 2.5f) : .9f * std::pow(length, 1.1f));
            const float rest = closer * (reed ? -.73f : std::max(.15f, .19f * std::pow(length, 1.64f)));
            const float fade = decibels((reed ? 9 : 7.2f) * std::exp2((k - 48) / 36.f));
            // Second mode: 7.1 times the first where a tuning spring loads the tine, 6.3 for a bare bar.
            const float ratio = 7.1f - .8f * k / 87, w2 = ratio * w;
            const float chime = w2 < .45f * TAU ? (reed ? .01f : .03f) : 0;  // estimate
            const float level = reed ? .36f * width / .12f : .1f / closer * std::exp2(.55f * octave), still = capacitance(rest);
            for (int i = 0; i < n; i++) {
                if (key.attack) key.bright = key.strength * key.strength;
                envelope(key, strike, key.strength, fade, off);
                key.bright *= ping;
                advance(key.phase, w);
                advance(key.phase2, w2);
                const float ring = chime * key.bright;
                const float y = rest + swingBy * (key.level * std::sin(key.phase) + ring * std::sin(key.phase2));
                if (reed) out[2 * i] += level * (capacitance(y) - still);
                else {
                    const float speed = swingBy * (key.level * std::cos(key.phase) + ring * ratio * std::cos(key.phase2));
                    const float near = 1 / (1 + y * y);
                    out[2 * i] -= level * 2 * y * near * near * speed;
                }
            }
            swing[k] = .1f * key.level;
        }
        if (!reed) return;
        for (int i = 0; i < n; i++) {
            load = corner * (load + out[2 * i] - before);
            before = out[2 * i];
            lfo = std::fmod(lfo + beat, TAU);
            out[2 * i] = load * (1 - .6f * vibrato * (.5f + .5f * std::sin(lfo)));  // depth is an estimate
        }
    }
    bool quiet(int k) {
        if (keys[k].attack || keys[k].level >= 1e-5f) return false;
        keys[k].level = swing[k] = 0;
        return true;
    }
    void envelope(Key& key, float strike, float peak, float decay, float off) const {
        if (key.attack) {
            key.level += (1.05f * peak - key.level) * strike;
            if (key.level >= peak) key.level = peak, key.attack = false;
        } else key.level *= key.down || pedal ? decay : off;
    }
    static void advance(float& phase, float by) {
        phase += by;
        if (phase > TAU) phase -= TAU;
    }
    // Small speakers have little bass and soft treble. Also removes any offset.
    void speaker(int n, float top, float bottom) {
        const float treble = 1 - std::exp(-TAU * top / rate);
        const float cut = 1 - std::exp(-TAU * bottom / rate);
        for (int i = 0; i < n; i++) {
            low += (out[2 * i] - low) * treble;
            bass += (low - bass) * cut;
            out[2 * i] = low - bass;
        }
    }
};
