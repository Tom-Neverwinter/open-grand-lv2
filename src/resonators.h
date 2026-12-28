#pragma once
// Plucked and struck instruments as sets of damped vibration modes, like the piano's own
// engine but computed from a few physical properties instead of fitted to recordings.
// The properties are estimates, with these exceptions. How long marimba, xylophone and glockenspiel ring and how
// bright they are follows single notes of the University of Iowa's Musical Instrument Samples. The Clavinet and
// the electric grand: see stretch and clavinet() for what comes from measurements and manuals.
#include "simd.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <iterator>

class Resonators {
public:
    static constexpr int KIDS_XYLOPHONE = 21;  // the last row of the table below
    float tuning = 1, tone = 0;  // for new notes: frequency ratio, and -1 mellow to 1 bright
    bool pedal = false;
    int pickups = 0;             // Clavinet: 0 both, 1 centre, 2 bridge, 3 both out of phase
    int switches = 15;           // Clavinet: 1 Soft, 2 Medium, 4 Treble, 8 Brilliant. Silent with none, like the real one
    float swing[88] = {};        // loudness of each key, for the display

    void init(int sampleRate) { rate = float(sampleRate); std::fill(std::begin(eq), std::end(eq), 1.f); reset(); }
    void reset() {
        for (auto& pair : notes) for (auto& note : pair) note.groups = 0;
        std::fill(std::begin(down), std::end(down), false);
        std::fill(std::begin(swing), std::end(swing), 0.f);
    }
    // body: a row of the table below
    void press(int body, int m, int velocity) {
        const int k = m - 21;
        const Body& b = bodies[body];
        down[k] = true;
        // The hand or hammer stops the earlier vibration while the new one starts from rest.
        latest[k] = !latest[k];
        notes[k][!latest[k]].stopped = true;
        Note& note = notes[k][latest[k]];
        note = {};
        std::fill(std::begin(note.gain), std::end(note.gain), 1.f);
        note.rings = b.rings;

        const float v = b.steady ? .7f : velocity / 127.f, octave = (m - 60) / 12.f;
        const bool clavi = body == CLAVINET, grand = body == ELECTRIC_GRAND;
        const float f0 = 440 * tuning * std::exp2((m - 69 + (grand ? .01f * between(stretch, m) : 0)) / 12.f);
        const float stiff = grand ? std::exp2(between(stiffness, m)) : b.stiff;
        const float hard = b.hard * std::exp2(1.5f * tone + .3f * octave) * (.3f + .7f * v);
        const float sigma = b.loss * std::exp2(b.lossPerOctave * octave);
        // The parts list of the CP-70B gives single strings below G2 and pairs from there up.
        const int wires = b.cents > 0 && !(grand && m < 43) ? 2 : 1;
        const int partials = b.bar ? 7 : (clavi || grand ? MODES : 40) / wires;
        alignas(16) float a[MODES] = {}, c[MODES] = {}, s[MODES] = {};
        float power = 0;
        int count = 0;
        for (int n = 1; n <= partials; n++) for (int w = 0; w < wires; w++) {
            const float ratio = b.bar ? b.bar[n - 1] : n * std::sqrt((1 + stiff * n * n) / (1 + stiff));
            if (ratio == 0) break;
            const float f = f0 * ratio * (1 + (w - .5f * (wires - 1)) * b.cents * .00057779f);
            if (f > .45f * rate || ((clavi || grand) && f > 12000)) break;
            float x = clavi ? clavinet(m, n, f) : b.bar ? 1.f / n : std::sin(3.14159265f * n * b.position) / (b.plucked ? n : 1);
            x /= 1 + f * f / (hard * hard);                             // a soft finger or mallet
            x *= f * f / (f * f + b.low * b.low);                       // a small body has no deep bass
            if (b.hum > 0) x *= 1 + 1.5f / (1 + std::pow((f - b.hum) / (.25f * b.hum), 2.f));  // its main resonance
            const float keep = std::exp(-(sigma + b.lossPerKHz * f * .001f) / rate), turn = 6.283185307f * f / rate;
            if (grand) note.hz[count] = f, note.gain[count] = equalizer(f);
            a[count] = x; c[count] = keep * std::cos(turn); s[count] = keep * std::sin(turn);
            power += x * x;
            count++;
        }
        if (power == 0) return;
        const float level = b.gain * std::pow(v, 1.4f) / std::sqrt(power);
        note.groups = (count + 3) / 4;
        note.electric = grand;
        if (grand) for (int i = 0; i < count; i++) a[i] *= note.gain[i];  // after the level: the knobs change it
        for (int g = 0; g < note.groups; g++) {
            note.x[g] = Vec::load(a + 4 * g) * level;  // swings through rest, so there is no click
            note.y[g] = Vec::zero();
            note.c[g] = Vec::load(c + 4 * g);
            note.s[g] = Vec::load(s + 4 * g);
        }
    }
    void release(int m) { down[m - 21] = false; }
    // The electric grand's tone controls, for the notes that sound too. gain: by frequency in Hz.
    template <class F> void equalize(F gain) {
        for (int i = 0; i < EQ; i++) eq[i] = gain(20 * std::exp2(i / 6.f));
        for (auto& pair : notes) for (auto& note : pair) if (note.electric) for (int g = 0; g < note.groups; g++) {
            alignas(16) float by[4];
            for (int i = 0; i < 4; i++) {
                const float now = equalizer(note.hz[4 * g + i]);
                by[i] = now / note.gain[4 * g + i];
                note.gain[4 * g + i] = now;
            }
            note.x[g] = note.x[g] * Vec::load(by);
            note.y[g] = note.y[g] * Vec::load(by);
        }
    }

    // Fills interleaved stereo. At most 128 frames.
    void render(float* out, int n) {
        std::fill(out, out + 2 * n, 0.f);
        const float damp = std::exp(-1 / (.05f * rate)), stop = std::exp(-1 / (.004f * rate));
        const float fall = std::exp(-float(n) / (.06f * rate));
        for (int k = 0; k < 88; k++) {
            float peak = 0;
            const float side = .3f * (k - 43.5f) / 43.5f;  // low notes a little to the left
            for (Note& note : notes[k]) {
                if (!note.groups) continue;
                const float loss = note.stopped ? stop : note.rings || down[k] || pedal ? 1 : damp;
                for (int i = 0; i < n; i++) {
                    Vec total = Vec::zero();
                    for (int g = 0; g < note.groups; g++) {
                        const Vec x = note.x[g] * note.c[g] - note.y[g] * note.s[g];
                        note.y[g] = note.x[g] * note.s[g] + note.y[g] * note.c[g];
                        note.x[g] = x;
                        total += note.y[g];
                    }
                    const float y = note.level * lune_simd::sum(total);
                    note.level *= loss;
                    out[2 * i] += y * (1 - side);
                    out[2 * i + 1] += y * (1 + side);
                    peak = std::max(peak, std::abs(y));
                }
                float energy = 0;
                for (int g = 0; g < note.groups; g++) energy += lune_simd::sum(note.x[g] * note.x[g] + note.y[g] * note.y[g]);
                if (energy * note.level * note.level < 1e-13f) note.groups = 0;
            }
            swing[k] = std::max(peak, swing[k] * fall);
        }
    }

private:
    using Vec = lune_simd::Vec4;
    static constexpr int MODES = 160, EQ = 60;  // six points per octave from 20 Hz
    float eq[EQ];
    float equalizer(float hz) const {
        const float at = std::clamp(6 * std::log2(std::max(hz, 1.f) / 20), 0.f, EQ - 1.001f);
        const int i = int(at);
        return eq[i] + (at - i) * (eq[i + 1] - eq[i]);
    }
    static constexpr int CLAVINET = 19, ELECTRIC_GRAND = 20;  // rows of the table below
    // Tuning of the Yamaha CP-80 in cents, at each A and at C8, from page 14 of its service manual.
    static constexpr float stretch[9] = {-23, -8, -4, -1, 0, 4, 9, 29, 49};  // the last makes C8 +34
    // Inharmonicity as a power of two, from that stretch: octaves are taken to be tuned until the 2nd
    // partial of the lower note meets the upper one, or below A3 the 4th partial and the 2nd.
    static constexpr float stiffness[9] = {-9.5f, -11.3f, -11.7f, -11.3f, -9.3f, -9.f, -7.f, -5.6f, -4.2f};
    static float between(const float (&atA)[9], int m) {
        const int i = (m - 21) / 12;
        return atA[i] + (atA[i + 1] - atA[i]) * float((m - 21) % 12) / 12;
    }
    // How strongly partial n of a Hohner Clavinet D6 comes out. The tangent strikes the very end of the
    // string, so every partial moves equally fast, and a magnetic pickup hears speed. Pickup positions
    // are from Remaggi et al, "A pickup model for the Clavinet", DAFx 2012. The strings run along the
    // keyboard, so their length is that paper's 67.8 cm near E3 plus the width of the keys between.
    // The circuit is from Hohner's schematic. The resistances into the two transistors are estimates.
    // shortcut: the slight distortion of the pickup and the phase of the circuit are left out, add them
    // if recordings of single notes turn up to compare with.
    float clavinet(int m, int n, float f) const {
        const float key = std::clamp(m, 29, 88);
        const float length = 67.8f + 1.37f * (52 - key), centre = 18.5f - 12 * (key - 29) / 59, bridge = 4;  // cm
        const float a = std::sin(3.14159265f * n * centre / length), c = std::sin(3.14159265f * n * bridge / length);
        const float heard = pickups == 1 ? a : pickups == 2 ? c : pickups == 3 ? a - c : a + c;
        using Z = std::complex<float>;
        const Z s(0, 6.283185307f * f);
        auto beside = [](Z x, Z y) { return x * y / (x + y); };
        auto capacitor = [&](float farad) { return 1.f / (s * farad); };
        Z shunt = 0;  // each switch that is off shorts its part
        if (switches & 1) shunt += beside(30e3f, capacitor(100e-9f));
        if (switches & 2) shunt += beside(10e3f, capacitor(15e-9f));
        if (switches & 4) shunt += beside(2.f * s, capacitor(4.7e-9f));
        if (switches & 8) shunt += .6f * s;
        if (switches % 16 == 0) return 0;
        const float in = 17e3f, next = 16e3f;
        const Z rest = 30e3f + capacitor(10e-9f) + next, load = beside(shunt, rest);
        return heard * std::abs(in / (in + capacitor(10e-9f)) * load / (load + 51e3f + capacitor(220e-9f)) * next / rest);
    }
    struct Body {
        const float* bar;        // seven mode ratios of a bar, or null for a string
        bool plucked, rings;     // rings: nothing damps the note when the key is released
        float position, stiff;   // where it is played along the string, and inharmonicity
        float loss, lossPerOctave, lossPerKHz;  // decay at middle C and how it grows, 1/s
        float hard;              // Hz above which the finger or mallet is too soft to excite
        float low, hum;          // Hz: lower limit and main resonance of the body
        float cents, gain;       // between the two strings of a course, or 0 for a single one
        bool steady;              // as loud however hard the key is played
    };
    static constexpr float marimba[7] = {1, 4, 10};           // undercut to tune the overtones
    static constexpr float xylophone[7] = {1, 3, 6.6f};
    static constexpr float plate[7] = {1, 2.756f, 5.404f, 8.933f};  // free at both ends
    static constexpr float rod[7] = {1, 6.27f, 17.55f};       // fixed at one end
    // A long tube. The ear hears a note from the overtones at 2, 3 and 4 times its pitch.
    static constexpr float tube[7] = {2, 2.99f, 4.17f, 1.209f, 5.55f, .617f, 7.1f};
    static constexpr Body bodies[] = {
        // 13 to 17: harp, nylon guitar, hammered dulcimer, marimba, toy piano
        {nullptr, true, true, .42f, 5e-5f, 1.6f, .6f, 1.8f, 2200, 60, 200, 0, .08f},
        {nullptr, true, false, .2f, 6e-5f, 1.8f, .4f, 2.5f, 2600, 80, 110, 0, .065f},
        {nullptr, false, true, .12f, 2e-4f, 1.3f, .4f, .5f, 4000, 130, 300, 4, .05f},
        {marimba, false, true, 0, 0, 4, .7f, 2, 450, 25, 0, 0, .125f},
        {rod, false, true, 0, 0, 3, .5f, .8f, 6000, 250, 700, 0, .08f},
        // 26 to 39: steel guitar, banjo, koto, ukulele, harpsichord, clavichord, upright bass, pizzicato
        {nullptr, true, false, .15f, 1.2e-4f, 1, .4f, .6f, 5000, 80, 200, 0, .065f},
        {nullptr, true, false, .1f, 1e-4f, 4.5f, .5f, .8f, 7000, 180, 600, 0, .095f},
        {nullptr, true, true, .08f, 1e-4f, 1.6f, .5f, 1, 5500, 100, 400, 0, .065f},
        {nullptr, true, false, .25f, 5e-5f, 4, .4f, 2.5f, 3000, 200, 450, 0, .1f},
        {nullptr, true, false, .13f, 6e-5f, 1.1f, .4f, .4f, 12000, 80, 300, 1.5f, .042f, true},
        {nullptr, false, false, .02f, 1.5e-4f, 3, .4f, .8f, 1600, 200, 500, 2, .06f},
        {nullptr, true, false, .22f, 2e-4f, 3, .3f, 5, 1200, 45, 110, 0, .11f},
        {nullptr, true, false, .2f, 1e-4f, 9, .3f, 6, 2500, 150, 450, 0, .12f},
        // celesta, vibraphone, xylophone, glockenspiel, kalimba, tubular bells
        {plate, false, false, 0, 0, 2.5f, .6f, .5f, 3000, 100, 500, 0, .085f},
        {marimba, false, false, 0, 0, .7f, .4f, .5f, 1800, 60, 300, 0, .06f},
        {xylophone, false, true, 0, 0, 4, .9f, 1.5f, 3000, 100, 600, 0, .09f},
        {plate, false, true, 0, 0, .42f, .48f, .2f, 4000, 200, 2000, 0, .04f},
        {rod, true, true, 0, 0, 3.5f, .4f, 4, 3000, 100, 350, 0, .115f},
        {tube, false, false, 0, 0, .5f, .3f, .4f, 3500, 60, 500, 0, .045f},
        // 40 and 41: Clavinet, electric grand. No body, so no resonance. Decay and hammers are estimates.
        {nullptr, false, false, 0, 1.5e-4f, 1, .5f, .35f, 7000, 0, 0, 0, .06f},
        {nullptr, false, false, .125f, 0, .5f, .5f, .5f, 3200, 30, 0, .8f, .042f},
        // Kids' xylophone: thin steel bars on pegs, so they ring shorter than a glockenspiel. A hard plastic mallet
        {plate, false, true, 0, 0, 2.4f, .4f, .3f, 9000, 300, 2600, 0, .07f},
    };
    struct Note {
        int groups = 0;
        bool rings = false, stopped = false, electric = false;
        float level = 1, hz[MODES] = {}, gain[MODES];  // of each mode, for equalize()
        Vec x[MODES / 4], y[MODES / 4], c[MODES / 4], s[MODES / 4];
    };
    Note notes[88][2];
    bool latest[88] = {}, down[88] = {};
    float rate = 48000;
};
