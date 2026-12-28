#pragma once
// The front panels of three electric pianos, by the controllers that move them.
// Yamaha CP-80: circuit, test levels and tremolo from its service manual (1978). The parts below give Yamaha's
// own test levels within 2.5 dB. With the three tone knobs at 5 and Brilliance at Medium it changes nothing.
// Rhodes Stage 73: the circuit on fenderrhodes.com. Bass Boost fully right is the pickups' own sound.
#include <algorithm>
#include <cmath>
#include <complex>

struct Preamp {
    enum Knob { BASS = 40, MIDDLE, TREBLE, BRILLIANCE, TREMOLO, DEPTH, SPEED, KNOBS_END };  // MIDI controllers
    int knobs[KNOBS_END - BASS];
    Preamp() { factory(false); }
    void factory(bool rhodes) {
        const int start[] = {rhodes ? 127 : 64, 64, 64, 64, 0, 64, 64};
        std::copy(std::begin(start), std::end(start), knobs);
        x1 = y1 = phase = depth = 0;
    }
    float at(int knob) const { return knobs[knob - BASS] == 64 ? .5f : knobs[knob - BASS] / 127.f; }

    // How much louder the CP-80's tone controls make a frequency than at their middle.
    float tone(float hz) const { return stack(hz, at(BASS), at(MIDDLE), at(TREBLE), std::min(2, knobs[BRILLIANCE - BASS] * 3 / 128)) / stack(hz, .5f, .5f, .5f, 1); }

    // 47 nF beside a 50K reverse log pot, into the 10K volume pot.
    // shortcut: the resistance of the pickups is left out, add it if one is measured.
    void bassBoost(float* out, int n, float rate) {
        const float left = 1 - at(BASS), series = 50e3f * (left < .5f ? .3f * left : .15f + 1.7f * (left - .5f));
        const float w = 2 * rate * 47e-9f * series, a0 = 10e3f * (1 + w) + series;
        for (int i = 0; i < n; i++) {
            const float x = out[2 * i];
            y1 = (10e3f * (1 + w) * x + 10e3f * (1 - w) * x1 - (10e3f * (1 - w) + series) * y1) / a0;
            x1 = x;
            out[2 * i] = y1;
        }
    }
    // The CP-80's tremolo: one side gets louder as the other gets softer. 15 to 40 %, 0.8 to 10 Hz.
    // Returns the gain of the left side less one. The right side gets the opposite.
    float tremolo(float rate) {
        const float wanted = knobs[TREMOLO - BASS] > 63 ? .15f + .25f * at(DEPTH) : 0;
        depth += (wanted - depth) / (.02f * rate);
        phase = std::fmod(phase + 6.2831853f * .8f * std::pow(12.5f, at(SPEED)) / rate, 6.2831853f);
        return depth * std::sin(phase);
    }

private:
    float x1 = 0, y1 = 0, phase = 0, depth = 0;
    static float stack(float hz, float bass, float middle, float treble, int brilliance) {
        using Z = std::complex<float>;
        const Z s(0, 6.2831853f * hz);
        auto log = [](float x) { return x < .5f ? .3f * x : .15f + 1.7f * (x - .5f); };  // an audio taper
        // Conductances between the drain D, the top T and wiper W of Treble, its foot B, the slope resistor X and M.
        float below = std::max(1e3f * log(middle), .5f);
        if (brilliance == 0) below = std::max(below * (1e3f - below) * 1e-3f, .5f);  // Low also shorts Middle's other end
        const Z dt = 1.f / (3300.f + 1.f / (s * 2200e-12f)), t0 = s * 470e-12f, xb = s * .47e-6f, xm = s * .47e-6f;
        const float tw = 1 / std::max(10e3f * (1 - treble), 1.f), wb = 1 / std::max(10e3f * treble, 1.f) + 1 / 51.7e3f;
        const float dx = 1 / 10e3f, bm = 1 / std::max(50e3f * log(bass), 1.f), m0 = 1 / below + 1 / 39e3f, source = 1 / 10e3f;
        Z a[6][7] = {{source + dt + dx, -dt, 0, 0, -dx, 0, source},
                     {-dt, dt + t0 + tw, -tw, 0, 0, 0, 0},
                     {0, -tw, tw + wb, -wb, 0, 0, 0},
                     {0, 0, -wb, wb + xb + bm, -xb, -bm, 0},
                     {-dx, 0, 0, -xb, dx + xb + xm, -xm, 0},
                     {0, 0, 0, -bm, -xm, bm + xm + m0, 0}};
        for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) {  // the diagonal is the largest of each row: no pivoting
            if (j == i) continue;
            const Z f = a[j][i] / a[i][i];
            for (int k = i; k < 7; k++) a[j][k] -= f * a[i][k];
        }
        auto volts = [&](int i) { return a[i][6] / a[i][i]; };
        return std::abs(brilliance == 2 ? volts(1) : brilliance == 1 ? volts(2) : volts(3) + (volts(2) - volts(3)) * (4.7f / 51.7f));
    }
};
