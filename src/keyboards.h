#pragma once
// The other instruments: Yamaha home keyboards, a Conn organ and electric pianos. Mono, no samples.
// Approximations from documents, not measured from the real instruments.
#include <algorithm>
#include <cmath>

class Keyboards {
public:
    // The values of the Instrument control. GRAND, UPRIGHT, HONKY_TONK and FORTEPIANO are
    // played by Lune. HARP to TOY_PIANO, and STEEL_GUITAR onwards, by Resonators.
    enum Model { GRAND, PSR36, PSR16, CONN, ELECTRIC, HARPSICHORD, MUSIC_BOX, VIBES, UPRIGHT, HONKY_TONK, TINE, REED,
                 FORTEPIANO, HARP, GUITAR, DULCIMER, MARIMBA, TOY_PIANO,
                 BRASS, HORN, FLUTE, OBOE, CLARINET, STRINGS, JAZZ_ORGAN, ELECTRIC_GUITAR,
                 STEEL_GUITAR, LAST = STEEL_GUITAR + 13 };
    float tuning = 1, tone = 0;                // frequency ratio, and -1 mellow to 1 bright
    bool pedal = false;
    float swing[88] = {};                      // loudness of each key, for the display

    void init(int sampleRate) { rate = float(sampleRate); reset(); }
    void reset() {
        for (auto& key : keys) key = {};
        for (auto& pipe : pipes) pipe = {};
        std::fill(std::begin(swing), std::end(swing), 0.f);
        lfo = lfo2 = low = bass = 0;
    }
    // Only the electric pianos respond to velocity. A soft repeat never cuts a louder note.
    void press(int m, int velocity) {
        Key& key = keys[m - 21];
        key.down = key.attack = true;
        key.strength = std::max(key.level, std::pow(velocity / 127.f, 1.4f));
    }
    void release(int m) { keys[m - 21].down = false; }

    // Interleaved stereo, like the piano. At most 128 frames.
    const float* render(int model, int n) {
        std::fill(out, out + 2 * n, 0.f);
        if (model == CONN) organ(n);
        else if (model == TINE || model == REED) {
            electric(n, model == REED);
            speaker(n, model == REED ? 5000 : 7000, model == REED ? 90 : 30);
        } else {
            fm(n, patch(model));
            speaker(n, model == PSR16 ? 5000 : 8000, model == PSR16 ? 180 : 100);
        }
        for (int i = 0; i < n; i++) out[2 * i + 1] = out[2 * i];
        return out;
    }

private:
    static constexpr float TAU = 6.283185307f;
    static constexpr int LOWEST = 9, PITCHES = 112;  // a 16' rank on A0 to a 4' rank on C8
    struct Key { bool down = false, attack = false; float phase = 0, phase2 = 0, level = 0, bright = 0, strength = 0, last = 0, before = 0; };
    struct Pipe { float phase = 0, tibia = 0, string = 0; };
    Key keys[88];
    Pipe pipes[PITCHES];
    float rate = 48000, lfo = 0, lfo2 = 0, low = 0, bass = 0, out[256] = {};

    float step(float note) const { return TAU * 440 * tuning * std::exp2((note - 69) / 12) / rate; }
    float decibels(float perSecond) const { return std::pow(10.f, -perSecond / (20 * rate)); }

    // Two-operator FM. All but two follow the ROM of Yamaha's YM2413, a chip of the same family
    // and years. The PSR's own patches are not published. The electric piano and music box
    // have no counterpart in that ROM and are guesses.
    struct Patch {
        int ratio, carrier;            // modulator and carrier, relative to the note
        float index, perOctave;        // radians at C2, and dB lost per octave above it
        float dullTo, dullFast, dull;  // modulator: falls fast to a level, then slowly. dB/s
        float fallTo, fallFast, fall;  // the same for the carrier. 0 holds the note
        bool half;                     // half-sine carrier
        float tremolo, gain;
        float attack = .002f, dullAttack = 0, feedback = 0, vibrato = 0;  // s, s, share of index, depth
    };
    static const Patch& patch(int model) {
        static constexpr float VIB = .004f;
        static constexpr Patch piano{3, 1, 2.9f, 3, .7f, 2.4f, 2.4f, .5f, 9.8f, 4.9f, false, 0, .06f};
        static constexpr Patch electric{1, 1, 2.2f, 2, .5f, 20, 5, .5f, 9.8f, 4.9f, false, 0, .06f};
        static constexpr Patch harpsichord{3, 1, 19.4f, 3, .7f, 626, 0, 1, 9.8f, 9.8f, true, 0, .11f};
        static constexpr Patch musicBox{5, 1, 1.5f, 1, .1f, 80, 20, .5f, 30, 15, false, 0, .08f};
        static constexpr Patch vibes{7, 1, 1.1f, 0, .5f, 156, 2.4f, .7f, 156, 2.4f, false, .4f, .08f};
        static constexpr Patch strings{1, 1, 1.9f, 0, 1, 0, 0, .7f, 156, 0, true, 0, .17f, .015f, 0, .5f, VIB};
        static constexpr Patch flute{1, 1, 7.5f, 0, .09f, 156, 0, .5f, 9.8f, 0, false, 0, .065f, .03f, .002f, .15f, VIB};  // more feedback turns to noise
        static constexpr Patch clarinet{2, 1, 1.9f, 0, 1, 0, 0, .5f, 39, 0, false, 0, .07f, .015f, 0, .25f, 0};
        static constexpr Patch oboe{1, 2, 3.8f, 0, 1, 0, 0, .7f, 1.2f, 0, false, 0, .06f, .015f, 0, .12f, 0};
        static constexpr Patch brass{1, 1, 2.1f, 0, .7f, 2.4f, 0, 1, 0, 0, false, 0, .065f, .008f, .008f, .5f, VIB};
        static constexpr Patch horn{1, 1, 2.4f, 0, .7f, 9.8f, 0, .7f, 19.6f, 0, false, 0, .08f, .03f, .03f, .25f, VIB};
        static constexpr Patch organ{3, 1, .52f, 0, 1, 0, 0, 1, 0, 0, true, 0, .09f, .015f, .005f, .06f, 0};
        static constexpr Patch guitar{1, 1, 11.5f, 3, .25f, 1.2f, 0, .7f, 9.8f, 4.9f, false, 0, .05f, .002f, 0, .03f, VIB};
        switch (model) {
            case ELECTRIC: return electric;
            case HARPSICHORD: return harpsichord;
            case MUSIC_BOX: return musicBox;
            case VIBES: return vibes;
            case BRASS: return brass;
            case HORN: return horn;
            case FLUTE: return flute;
            case OBOE: return oboe;
            case CLARINET: return clarinet;
            case STRINGS: return strings;
            case JAZZ_ORGAN: return organ;
            case ELECTRIC_GUITAR: return guitar;
            default: return piano;
        }
    }
    void fm(int n, const Patch& voice) {
        const float strike = 1 - std::exp(-1 / (voice.attack * rate)), off = decibels(78), wave = TAU * 3.7f / rate;
        const float open = voice.dullAttack > 0 ? 1 - std::exp(-1 / (voice.dullAttack * rate)) : 1;
        const float shake = TAU * 6.4f / rate;
        for (int k = 0; k < 88; k++) {
            Key& key = keys[k];
            if (quiet(k)) continue;
            const float octave = (k - 15) / 12.f;  // above C2
            const float w = step(k + 21.f), scale = std::exp2(octave / 4);
            // Keep the strongest sidebands below the top of the audio band.
            const float room = std::max(0.f, (.45f * TAU / w - voice.carrier) / voice.ratio - 1);
            const float index = std::min(room, voice.index * std::exp2(tone) * std::min(1.f, std::pow(10.f, -.05f * voice.perOctave * octave)));
            const float first = decibels(voice.fallFast * scale), later = decibels(voice.fall * scale);
            const float dullFirst = decibels(voice.dullFast * scale * scale), dull = decibels(voice.dull * scale * scale);
            float sway = lfo, wobble = lfo2;
            for (int i = 0; i < n; i++) {
                if (key.attack) key.bright += (1 - key.bright) * open;
                envelope(key, strike, 1, key.level > voice.fallTo ? first : later, off);
                key.bright *= key.bright > voice.dullTo ? dullFirst : dull;
                wobble += shake;
                advance(key.phase, voice.vibrato > 0 ? w * (1 + voice.vibrato * std::sin(wobble)) : w);
                sway += wave;
                const float depth = index * key.bright;
                // The chip feeds back the mean of the last two samples, which stops it from squealing.
                const float mod = std::sin(voice.ratio * key.phase + voice.feedback * depth * .5f * (key.last + key.before));
                key.before = key.last;
                key.last = mod;
                float x = std::sin(voice.carrier * key.phase + depth * mod);
                if (voice.half) x = std::max(0.f, x);
                if (voice.tremolo > 0) x *= 1 - voice.tremolo * (.5f + .5f * std::sin(sway));
                out[2 * i] += voice.gain * key.level * x;
            }
            swing[k] = .1f * key.level;
        }
        lfo = std::fmod(lfo + n * wave, TAU);
        lfo2 = std::fmod(lfo2 + n * shake, TAU);
    }
    // Electric pianos: a vibrating tine or reed beside an off-centre pickup. The closer it
    // swings, the more the pickup bends the wave, so hard notes bark and mellow as they fade.
    void electric(int n, bool reed) {
        const float strike = 1 - std::exp(-1 / (.001f * rate)), off = decibels(120), ping = decibels(reed ? 200 : 60);
        for (int k = 0; k < 88; k++) {
            Key& key = keys[k];
            if (quiet(k)) continue;
            const float w = step(k + 21.f), scale = std::exp2((k - 39) / 36.f);
            const float bend = std::min(.92f, (reed ? .85f : .7f) * std::exp2(.4f * tone)) * std::min(1.f, .2f / w);
            const float first = decibels((reed ? 14 : 7) * scale), later = decibels((reed ? 9 : 4) * scale);
            const float w2 = 6.27f * w;  // second mode of a bar fixed at one end
            const float chime = w2 < .45f * TAU ? (reed ? .05f : .15f) * std::exp2(tone) : 0;
            for (int i = 0; i < n; i++) {
                if (key.attack) key.bright = key.strength * key.strength;
                envelope(key, strike, key.strength, key.level > .5f * key.strength ? first : later, off);
                key.bright *= ping;
                advance(key.phase, w);
                advance(key.phase2, w2);
                float x = key.level * std::sin(key.phase);
                out[2 * i] += .032f * (x / (1 - bend * x) + chime * key.bright * std::sin(key.phase2));
            }
            swing[k] = .1f * key.level;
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
    // Conn gave every note its own oscillator, with a slow, pipe-like attack. Ranks borrow
    // from the same oscillators, so octaves share them and no two notes are quite in tune.
    void organ(int n) {
        static constexpr struct { int offset; float tibia, string; } ranks[] = {{-12, .5f, 0}, {0, 1, 1}, {12, .5f, 0}};
        const float bright = .25f * std::exp2(2 * tone), rise = 1 - std::exp(-1 / (.012f * rate));
        const float fall = 1 - std::exp(-1 / (.02f * rate)), wave = TAU * 6.2f / rate;
        for (int k = 0; k < 88; k++) swing[k] = keys[k].down ? .05f : 0;
        for (int p = 0; p < PITCHES; p++) {
            float tibia = 0, string = 0;
            for (auto& rank : ranks) {
                int k = p + LOWEST - rank.offset - 21;
                if (k >= 0 && k < 88 && keys[k].down) tibia += rank.tibia, string += rank.string;
            }
            Pipe& pipe = pipes[p];
            if (tibia == 0 && pipe.tibia < 1e-6f) { pipe = {}; continue; }
            const float w = step(p + LOWEST + .02f * std::sin(p * 12.9898f));  // within 2 cents
            const int top = std::min(8, int(.45f * TAU / w));
            float sway = lfo;
            for (int i = 0; i < n; i++) {
                pipe.tibia += (tibia - pipe.tibia) * (tibia > pipe.tibia ? rise : fall);
                pipe.string += (string - pipe.string) * (string > pipe.string ? rise : fall);
                sway += wave;
                pipe.phase += w * (1 + .005f * std::sin(sway));
                if (pipe.phase > TAU) pipe.phase -= TAU;
                float x = std::sin(pipe.phase), twice = 2 * std::cos(pipe.phase), before = 0, reed = 0, flute = 0;
                for (int h = 1; h <= top; h++) {
                    reed += x / h;
                    if (h == 1) flute += x;
                    if (h == 3) flute += .06f * x;
                    float next = twice * x - before;
                    before = x; x = next;
                }
                out[2 * i] += .03f * (pipe.tibia * flute + bright * pipe.string * reed);
            }
        }
        lfo = std::fmod(lfo + n * wave, TAU);
    }
};
