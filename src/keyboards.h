#pragma once
// The other instruments: Yamaha home keyboards and electric pianos. Mono, no samples.
// Approximations from documents, not measured from the real instruments.
#include <algorithm>
#include <cmath>
#include <iterator>

class Keyboards {
public:
    // The values of the Instrument control. GRAND, UPRIGHT, HONKY_TONK and FORTEPIANO are
    // played by Lune. HARP to TOY_PIANO, and STEEL_GUITAR onwards,
    // by Resonators. CONN is played by Organ.
    enum Model { GRAND, PSR36, PSR16, CONN, ELECTRIC, HARPSICHORD, MUSIC_BOX, VIBES, UPRIGHT, HONKY_TONK, TINE, REED,
                 FORTEPIANO, HARP, GUITAR, DULCIMER, MARIMBA, TOY_PIANO,
                 BRASS, HORN, FLUTE, OBOE, CLARINET, STRINGS, JAZZ_ORGAN, ELECTRIC_GUITAR,
                 STEEL_GUITAR, CLAVINET = STEEL_GUITAR + 14, ELECTRIC_GRAND, LAST = ELECTRIC_GRAND };
    float tuning = 1, tone = 0;                // frequency ratio, and -1 mellow to 1 bright
    float vibrato = 0;                         // 0 to 1, the knob of the Wurlitzer
    bool pedal = false;
    float swing[88] = {};                      // loudness of each key, for the display

    void init(int sampleRate) { rate = float(sampleRate); reset(); }
    void reset() {
        for (auto& key : keys) key = {};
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

    // Interleaved stereo, like the piano. At most 128 frames.
    const float* render(int model, int n) {
        std::fill(out, out + 2 * n, 0.f);
        if (model == TINE || model == REED) {
            electric(n, model == REED);
            speaker(n, model == REED ? 6500 : 12000, model == REED ? 90 : 20);
        } else {
            fm(n, patch(model));
            speaker(n, model == PSR16 ? 5000 : 8000, model == PSR16 ? 180 : 100);
        }
        for (int i = 0; i < n; i++) out[2 * i + 1] = out[2 * i];
        return out;
    }

private:
    static constexpr float TAU = 6.283185307f;
    struct Key { bool down = false, attack = false; float phase = 0, phase2 = 0, level = 0, bright = 0, strength = 0, last = 0, before = 0; };
    Key keys[88];
    float rate = 48000, lfo = 0, lfo2 = 0, low = 0, bass = 0, load = 0, before = 0, out[256] = {};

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
            const float level = reed ? .27f * width / .12f : .1f / closer * std::exp2(.55f * octave), still = capacitance(rest);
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
