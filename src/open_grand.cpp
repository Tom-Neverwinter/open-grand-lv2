// LV2 wrapper for Open Grand's Lune Physical piano. MIDI, touch, pedal, width and
// limiter behaviour follow upstream's plugin/Processor.cpp, without JUCE.
#include "Lune.inc"
#include "keyboards.h"
#include "resonators.h"
#include "organ.h"
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/midi/midi.h>
#include <lv2/urid/urid.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

namespace {
// Decaying resonators end in denormals, which are slow. Restored on exit.
struct FlushDenormals {
#if defined(__aarch64__)
    uint64_t old;
    FlushDenormals() {
        asm volatile("mrs %0, fpcr" : "=r"(old));
        asm volatile("msr fpcr, %0" : : "r"(old | (1ull << 24)));
    }
    ~FlushDenormals() { asm volatile("msr fpcr, %0" : : "r"(old)); }
#elif defined(__SSE__)
    unsigned old = _mm_getcsr();
    FlushDenormals() { _mm_setcsr(old | 0x8040); }
    ~FlushDenormals() { _mm_setcsr(old); }
#endif
};

enum Port { MIDI, LEFT, RIGHT, GAIN, TONE, ROOM, WIDTH, PEDAL, TOUCH, QUALITY, TUNING, RESONANCE, EVENNESS, INSTRUMENT, PORTS };
// Output ports for the display, between EVENNESS and INSTRUMENT, which was added later. Whole numbers below 2^24, which a float
// holds exactly: 22 with four strings of 6 bits, 4 with the held keys, 1 with the pedals.
constexpr int STRINGS = 22, KEYS = 4, DISPLAY = STRINGS + KEYS + 1;
constexpr float lowest[PORTS] = {0, 0, 0, -36, -1, 0, 0, 0, 0, 0, 415, 0, 0, 0};
constexpr float highest[PORTS] = {0, 0, 0, 12, 1, 100, 150, 100, 3, 2, 466, 200, 100, Keyboards::LAST};
constexpr float initial[PORTS] = {0, 0, 0, 0, 0, 100, 100, 10, 0, 2, 440, 100, 80, 0};

class Piano {
public:
    const LV2_Atom_Sequence* midi = nullptr;
    float *left = nullptr, *right = nullptr;
    const float* control[PORTS] = {};
    float* display[DISPLAY] = {};
    LV2_URID midiEvent = 0;

    bool load(const char* bundle, double sampleRate) {
        std::string path = std::string(bundle) + "/lune.bin";
        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        bool ok = std::fread(p->params(), sizeof(Lune::Model), 1, f) == 1 && std::fgetc(f) == EOF;
        std::fclose(f);
        if (ok) start(sampleRate);
        return ok;
    }
    void* params() { return p->params(); }
    int beat() const { return organ.beat(); }  // of the organ's rhythm, from 1. 0 when stopped
    // Call once, when the parameters are in place.
    void start(double sampleRate) {
        // The fitted piano sits near A4 = 442.4 Hz. Bring it to 440 so it plays in
        // tune with other instruments. The stretch between keys is kept.
        const float retune = std::pow(2.f, -9.5f / 1200);
        auto& model = p->bank.model;
        for (auto& course : model.curve) course.freq *= retune;
        for (auto& mode : model.modes) mode.f *= retune;
        rate = std::clamp(int(sampleRate + .5), 8000, 192000);
        p->live = true;  // the extensions in tools/gen.py
        p->init(rate);
        keyboards.init(rate);
        resonators.init(rate);
        organ.init(rate);
        slew = 1 - std::exp(-1.f / (.008f * rate));
        reset();
    }

    void reset() {
        p->reset();
        keyboards.reset();
        resonators.reset();
        organ.reset();
        std::fill(std::begin(owners), std::end(owners), 0u);
        sustain = 0;
        lastPedal = -1;
        silent = 0;
        sleeping = true;
        std::fill(std::begin(swing), std::end(swing), 0.f);
        std::fill(std::begin(tape), std::end(tape), 0.f);
        bending = false;
        untilDisplay = 0;
    }

    void run(uint32_t frames) {
        FlushDenormals guard;
        if (int wanted = int(value(INSTRUMENT) + .5f); wanted != instrument) {
            const float held = sustain;
            reset();
            sustain = held;
            instrument = wanted;
            std::fill(std::begin(keyboards.panel), std::end(keyboards.panel), 0);
            keyboards.preamp.factory(instrument == Keyboards::TINE);
            resonators.equalize([](float) { return 1.f; });
            p->build = instrument == Keyboards::UPRIGHT ? 1 : instrument == Keyboards::HONKY_TONK ? 2 : instrument == Keyboards::FORTEPIANO ? 3 : 0;
        }
        targetGain = std::pow(10.f, value(GAIN) / 20.f);
        targetWidth = value(WIDTH) * .01f;
        targetMix = value(ROOM) * .01f;
        p->colour = 22 * value(TONE) + (p->build == 2 ? 12 : 0);  // worn, hard hammers
        resonators.tone = organ.tone = value(TONE);
        organ.wheel = keyboards.vibrato;
        organ.older = instrument == Keyboards::CONN_552 || instrument == Keyboards::CONN_544;
        resonators.tuning = organ.tuning = value(TUNING) / 440.f;
        keyboards.tone = value(TONE);
        keyboards.tuning = value(TUNING) / 440.f;
        p->setCpuMode(int(value(QUALITY) + .5f));
        p->setTuning(value(TUNING) / 440.f);
        p->evenness = value(EVENNESS) * .01f;
        targetResonance = value(RESONANCE) * .01f * fullResonance;
        updatePedal();
        uint32_t pos = 0;
        if (midi) LV2_ATOM_SEQUENCE_FOREACH(midi, e) {
            if (e->body.type != midiEvent || e->body.size != 3) continue;
            const auto* m = reinterpret_cast<const uint8_t*>(e + 1);
            int type = m[0] & 0xf0;
            if (type != 0x80 && type != 0x90 && type != 0xb0 && type != 0xe0) continue;
            auto at = uint32_t(std::clamp<int64_t>(e->time.frames, pos, frames));
            render(pos, at);
            pos = at;
            int k = m[1] & 127, v = m[2] & 127;
            unsigned source = 1u << (m[0] & 15);
            if (type == 0xb0) controller(k, v, source);
            else if (type == 0xe0) bend = 2 * ((v << 7 | k) - 8192) / 8192.f;
            else note(k, type == 0x90 ? v : 0, source);
        }
        render(pos, frames);
        untilDisplay -= int(frames);
        if (untilDisplay <= 0) {
            untilDisplay = rate / 40;
            updateDisplay();
        }
        for (int i = 0; i < DISPLAY; i++) if (display[i]) *display[i] = shown[i];
    }

private:
    std::unique_ptr<Lune> p = std::make_unique<Lune>();
    Keyboards keyboards;
    Resonators resonators;
    Organ organ;
    int instrument = Keyboards::GRAND;
    bool strings() const {
        return instrument == Keyboards::GRAND || instrument == Keyboards::UPRIGHT || instrument == Keyboards::HONKY_TONK
            || instrument == Keyboards::FORTEPIANO;
    }
    bool modal() const {
        return (instrument >= Keyboards::HARP && instrument <= Keyboards::TOY_PIANO) || (instrument >= Keyboards::STEEL_GUITAR && instrument <= Keyboards::ELECTRIC_GRAND) || instrument == Keyboards::KIDS_XYLOPHONE;
    }
    // Row of the instrument in the resonators' table, which has no gap where the FM voices are.
    int body() const {
        if (instrument == Keyboards::KIDS_XYLOPHONE) return Resonators::KIDS_XYLOPHONE;
        return instrument - Keyboards::HARP - (instrument >= Keyboards::STEEL_GUITAR ? Keyboards::STEEL_GUITAR - Keyboards::BRASS : 0);
    }
    // Exchange with the undamped strings at 100 %, relative to upstream.
    static constexpr float fullResonance = 18;
    static constexpr float sympathyTop = .5f;  // brightest sympathetic string on the display
    float targetResonance = fullResonance;
    unsigned owners[128] = {};
    int rate = 48000, silent = 0;
    bool sleeping = true;
    float gain = 1, width = 1, mix = 1, slew = 0, targetGain = 1, targetWidth = 1, targetMix = 1;
    float sustain = 0, lastPedal = -1;
    float swing[88] = {}, shown[DISPLAY] = {};  // recent peak of each struck string, port values
    int untilDisplay = 0;

    float value(Port i) const {
        float x = control[i] ? *control[i] : initial[i];
        return std::isfinite(x) ? std::clamp(x, lowest[i], highest[i]) : initial[i];
    }
    void updatePedal() {
        keyboards.pedal = resonators.pedal = sustain >= .5f;
        float x = std::max(sustain, value(PEDAL) * .01f);
        if (x != lastPedal) p->event(3, 64, lastPedal = x);
    }
    // Follow the loudness of the struck strings. Only reads the engine.
    void follow(int n) {
        if (!strings()) {
            const auto& from = modal() ? resonators.swing : Keyboards::conn(instrument) ? organ.swing : keyboards.swing;
            std::copy(std::begin(from), std::end(from), swing);
            return;
        }
        const float fall = std::exp(-float(n) / (.06f * rate));
        for (int k = 0; k < 88; k++) {
            float peak = 0;
            if (p->ownUsed[k]) for (int i = 0; i < n; i++) peak = std::max(peak, std::abs(p->own[k][i]));
            swing[k] = std::max(peak, swing[k] * fall);
        }
    }
    // 0 is at rest, 1 to 31 are 2 dB apart.
    static int steps(float amplitude, float top) {
        if (!(amplitude > 0)) return 0;
        return std::clamp(int(std::lround(31 + 10 * std::log10(amplitude / top))), 0, 31);
    }
    void updateDisplay() {
        const bool bed = !sleeping && p->cpuMode >= 1 && p->resonance > 0;
        for (int port = 0; port < STRINGS; port++) {
            int bits = 0;
            for (int i = 0; i < 4; i++) {
                int k = port * 4 + i, level = sleeping ? 0 : steps(swing[k], .1f), struck = level > 0;
                if (!struck && bed) {
                    float energy = p->sum(p->bed[k].x * p->bed[k].x + p->bed[k].y * p->bed[k].y);
                    level = steps(std::sqrt(energy), sympathyTop);
                }
                bits |= (level | struck << 5) << (6 * i);
            }
            shown[port] = float(bits);
        }
        for (int port = 0; port < KEYS; port++) {
            int bits = 0;
            for (int i = 0; i < 22; i++) bits |= (owners[21 + port * 22 + i] != 0) << i;
            shown[STRINGS + port] = float(bits);
        }
        auto seven = [](float x) { return int(std::lround(127 * std::clamp(x, 0.f, 1.f))); };
        shown[STRINGS + KEYS] = float(seven(sustain) | seven(p->hold) << 7 | seven(p->soft) << 14);
    }
    void note(int k, int v, unsigned source) {
        if (k < 21 || k > 108) return;
        if (Keyboards::home(instrument) && source >= 1u << 13) {  // channels 14 to 16: the PSR's bass, chords and drums
            keyboards.back(source == 1u << 13 ? 0 : source == 1u << 14 ? 1 : 2, k, v);
            if (v) sleeping = false, silent = 0;
            return;
        }
        auto& mask = owners[k];
        // Audit R1 (docs/conn-audit.md): source is a channel bit, held[] is per
        // manual. A release here precedes the ownership check and can silence
        // other solo channels, including via CC123. See test/conn-audit.cjs.
        if (Keyboards::conn(instrument)) organ.key(source == 2 ? 1 : source == 4 ? 2 : 0, k, v > 0);
        if (v) {
            mask |= source;
            int mode = int(value(TOUCH) + .5f);
            float x = (v - 1) / 126.f;
            v = int(std::lround(v - 4 * (mode == 0 ? 9 : mode == 1 ? 18 : 0) * x * (1 - x)));
            if (modal()) resonators.press(body(), k, v);
            // Audit R2: CONN currently falls through to the piano note-on below,
            // while release goes to keyboards. Isolate the organ before reusing.
            else if (!strings() && !Keyboards::conn(instrument)) keyboards.press(k, v);
            else p->event(mode == 3 ? 1 : 4, k, v);
            sleeping = false;
            silent = 0;
        } else if ((mask & source) && !(mask &= ~source)) {
            if (modal()) resonators.release(k);
            else if (!strings()) keyboards.release(k);
            else p->event(2, k, 0);
        }
    }
    void controller(int k, int v, unsigned source) {
        switch (k) {
            case 1: keyboards.vibrato = v / 127.f; break;  // the Wurlitzer's own, a Leslie on the Conns, pulse for the rest
            case 16: if (instrument == Keyboards::CLAVINET) resonators.pickups = v >> 5; break;   // for the next notes
            case 17: if (instrument == Keyboards::CLAVINET) resonators.switches = v >> 3; break;
            case 64: sustain = v / 127.f; updatePedal(); break;
            case 66: p->event(3, 66, v >= 64); break;
            case 67: p->event(3, 67, v / 127.f); break;
            case 120: reset(); updatePedal(); break;
            case 121: sustain = keyboards.vibrato = bend = 0; updatePedal(); p->event(3, 66, 0); p->event(3, 67, 0); break;
            default:
                if (k >= Preamp::BASS && k < Preamp::KNOBS_END && (instrument == Keyboards::TINE || instrument == Keyboards::ELECTRIC_GRAND)) {
                    keyboards.preamp.knobs[k - Preamp::BASS] = v;
                    if (instrument == Keyboards::ELECTRIC_GRAND && k <= Preamp::BRILLIANCE) resonators.equalize([this](float hz) { return keyboards.preamp.tone(hz); });
                    break;
                }
                if (Keyboards::home(instrument) && k >= Keyboards::VOICE && k < Keyboards::PANEL_END) keyboards.panel[k - Keyboards::VOICE] = v;
                if (Keyboards::conn(instrument) && organ.control(k, v)) sleeping = false, silent = 0; break;  // a tab can sound a held key
            case 123: for (int i = 21; i <= 108; i++) note(i, 0, source); break;
        }
    }
    // The pitch wheel bends whatever plays, by reading it faster or slower. At rest it changes nothing.
    float bend = 0, bent = 0;     // semitones
    float pulse = 0, sway = 0;    // depth and phase of the modulation wheel's tremolo
    bool bending = false;
    double place = 0;             // between tape[1] and tape[2]
    float tape[2 * 160] = {};     // the frames being read, four of them from before
    float bentOut[2 * 64] = {};
    const float* play(int n) {
        if (!bending && bend == 0) {
            const float* audio = engine(n);
            if (n > 1) std::copy(audio + 2 * n - 4, audio + 2 * n, tape);
            else std::copy(tape + 2, tape + 4, tape), std::copy(audio, audio + 2, tape + 2);
            return audio;
        }
        auto pull = [&](int at, int count) {
            if (count > 0) { const float* audio = engine(count); std::copy(audio, audio + 2 * count, tape + 2 * at); }
        };
        if (!bending) bending = true, place = 0, bent = 0, pull(2, 2);  // starts without a jump
        double at[64];
        const float ease = 1 - std::exp(-1 / (.005f * rate));
        for (int i = 0; i < n; i++) {
            bent += (bend - bent) * ease;
            at[i] = place += std::exp2(bent / 12);
        }
        const int used = int(place);
        pull(4, used);
        for (int i = 0; i < n; i++) {
            const int from = int(at[i]);
            const float x = float(at[i] - from);
            for (int side = 0; side < 2; side++) {
                const float* t = tape + 2 * from + side;
                const float a = t[0], b = t[2], c = t[4], d = t[6];
                bentOut[2 * i + side] = b + .5f * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
            }
        }
        std::copy(tape + 2 * used, tape + 2 * used + 8, tape);
        place -= used;
        return bentOut;
    }
    const float* engine(int n) {
        const float* audio = p->output;
        if (strings()) p->render(n);
        else if (modal() || Keyboards::conn(instrument)) {
            if (modal()) resonators.render(p->output, n);
            else organ.render(p->output, n);
            if (p->concert) p->room_process(p->output, n);
        } else audio = keyboards.render(instrument, n);
        follow(n);
        return audio;
    }
    void render(uint32_t pos, uint32_t end) {
        while (pos < end) {
            if (sleeping) {
                std::fill(left + pos, left + end, 0.f);
                std::fill(right + pos, right + end, 0.f);
                gain = targetGain; width = targetWidth; mix = targetMix;
                p->setResonance(targetResonance);
                return;
            }
            int n = int(std::min<uint32_t>(bending || bend != 0 ? 64 : 128, end - pos));
            mix += (targetMix - mix) * (1 - std::exp(-float(n) / (.025f * rate)));
            if (std::abs(targetMix - mix) < .00001f) mix = targetMix;
            float step = targetResonance - p->resonance;
            p->setResonance(std::abs(step) < .001f ? targetResonance : p->resonance + .1f * step);
            // A dry piano skips the room entirely. space(0) also clears its old tail.
            if (mix == 0 && p->concert) p->space(0);
            else if (mix > 0) p->concert = 1;
            p->wet = std::min(1.f, mix / .38f);
            p->echo = std::max(0.f, mix - .38f) * .45f;
            const float* audio = play(n);
            const float deep = instrument == Keyboards::REED || Keyboards::conn(instrument) ? 0 : .6f * keyboards.vibrato;  // an estimate, as the Wurlitzer's
            if (deep == 0 && pulse < .0001f) pulse = sway = 0;
            float magnitude = 0;
            for (int i = 0; i < n; i++) {
                gain += (targetGain - gain) * slew;
                width += (targetWidth - width) * slew;
                float mid = .5f * (audio[2*i] + audio[2*i+1]), side = .5f * width * (audio[2*i] - audio[2*i+1]);
                float a = mid + side, c = mid - side;
                if (deep > 0 || pulse > 0) {
                    pulse += (deep - pulse) * slew;
                    sway += 5.5f / rate;
                    if (sway >= 1) sway -= 1;
                    const float dip = 1 - pulse * (.5f - .5f * std::cos(6.2831853f * sway));
                    a *= dip; c *= dip;
                }
                if (instrument == Keyboards::ELECTRIC_GRAND) { const float t = keyboards.preamp.tremolo(rate); a *= 1 + t; c *= 1 - t; }
                float raw = std::max(std::abs(a), std::abs(c)), g = gain;
                magnitude = std::max(magnitude, raw);
                if (gain * raw > .9f) {  // soft limiter, never above 0.985
                    float excess = gain * raw - .9f, u = excess / .085f;
                    g = (.9f + excess / std::sqrt(1 + u * u)) / raw;
                }
                left[pos + i] = a * g;
                right[pos + i] = c * g;
            }
            pos += n;
            silent = magnitude < 1e-7f ? silent + n : 0;
            if (silent > rate / 2 && !p->ringing() && !organ.playing()) sleeping = true, bending = false;
        }
    }
};

LV2_Handle instantiate(const LV2_Descriptor*, double rate, const char* bundle, const LV2_Feature* const* features) {
    const LV2_URID_Map* map = nullptr;
    for (; features && *features; features++)
        if (!std::strcmp((*features)->URI, LV2_URID__map)) map = static_cast<const LV2_URID_Map*>((*features)->data);
    if (!map) return nullptr;
    try {
        auto piano = std::make_unique<Piano>();
        piano->midiEvent = map->map(map->handle, LV2_MIDI__MidiEvent);
        if (piano->load(bundle, rate)) return piano.release();
        std::fprintf(stderr, "open-grand: cannot read lune.bin in %s\n", bundle);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "open-grand: %s\n", e.what());
    }
    return nullptr;
}
void connect(LV2_Handle h, uint32_t port, void* data) {
    auto& p = *static_cast<Piano*>(h);
    if (port == MIDI) p.midi = static_cast<const LV2_Atom_Sequence*>(data);
    else if (port == LEFT) p.left = static_cast<float*>(data);
    else if (port == RIGHT) p.right = static_cast<float*>(data);
    else if (port < INSTRUMENT) p.control[port] = static_cast<const float*>(data);
    else if (port < INSTRUMENT + DISPLAY) p.display[port - INSTRUMENT] = static_cast<float*>(data);
    else if (port == INSTRUMENT + DISPLAY) p.control[INSTRUMENT] = static_cast<const float*>(data);
}
void activate(LV2_Handle h) { static_cast<Piano*>(h)->reset(); }
void run(LV2_Handle h, uint32_t n) { static_cast<Piano*>(h)->run(n); }
void cleanup(LV2_Handle h) { delete static_cast<Piano*>(h); }
const LV2_Descriptor descriptor = {"urn:open-grand-lv2:piano", instantiate, connect, activate, run, nullptr, cleanup, nullptr};
} // namespace

LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t i) { return i ? nullptr : &descriptor; }
