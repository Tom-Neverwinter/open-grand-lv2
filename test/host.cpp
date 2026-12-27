// Minimal LV2 host: loads the built bundle, checks behaviour, times it, renders WAVs.
#include <dlfcn.h>
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/midi/midi.h>
#include <lv2/urid/urid.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static std::map<std::string, LV2_URID> urids;
static LV2_URID mapUri(LV2_URID_Map_Handle, const char* u) { return urids.try_emplace(u, urids.size() + 1).first->second; }
static LV2_URID_Map urid{nullptr, mapUri};
static LV2_Feature feature{LV2_URID__map, &urid};
static const LV2_Feature* features[] = {&feature, nullptr};
static const LV2_Descriptor* d;
static std::string bundle;
struct Ev { long at; int a, b, c; };
enum { GAIN, TONE, ROOM, WIDTH, PEDAL, TOUCH, QUALITY, TUNING, RESONANCE, EVENNESS, INSTRUMENT, CONTROLS };

struct Host {
    LV2_Handle h;
    double rate;
    float c[CONTROLS] = {0, 0, 100, 100, 10, 0, 2, 440, 100, 80, 0};
    float display[27];
    std::vector<float> l, r;
    std::vector<double> us;
    alignas(8) uint8_t buf[65536];
    explicit Host(double hz = 48000) : rate(hz) {
        h = d->instantiate(d, rate, bundle.c_str(), features);
        if (!h) { std::puts("instantiate failed"); std::exit(2); }
        for (int i = 0; i < CONTROLS; i++) d->connect_port(h, i == INSTRUMENT ? 40 : 3 + i, &c[i]);
        for (int i = 0; i < 27; i++) display[i] = -1, d->connect_port(h, 13 + i, &display[i]);
        d->connect_port(h, 0, buf);
        d->activate(h);
    }
    ~Host() { d->cleanup(h); }
    void play(std::vector<Ev> ev, double seconds, int block = 128) {
        std::stable_sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.at < b.at; });
        long total = long(seconds * rate);
        l.assign(total, 9.f); r.assign(total, 9.f); us.clear();
        size_t k = 0;
        for (long t = 0; t < total;) {
            int n = int(std::min<long>(block, total - t));
            auto* s = reinterpret_cast<LV2_Atom_Sequence*>(buf);
            s->atom.type = mapUri(nullptr, LV2_ATOM__Sequence);
            s->body = {0, 0};
            s->atom.size = sizeof(s->body);
            for (; k < ev.size() && ev[k].at < t + n; k++) {
                struct { LV2_Atom_Event e; uint8_t m[8]; } x{};
                x.e.time.frames = ev[k].at - t;
                x.e.body = {3, mapUri(nullptr, LV2_MIDI__MidiEvent)};
                auto* m = reinterpret_cast<uint8_t*>(&x) + sizeof(LV2_Atom_Event);
                m[0] = ev[k].a; m[1] = ev[k].b; m[2] = ev[k].c;
                lv2_atom_sequence_append_event(s, sizeof(buf), &x.e);
            }
            d->connect_port(h, 1, &l[t]); d->connect_port(h, 2, &r[t]);
            auto a = std::chrono::steady_clock::now();
            d->run(h, n);
            us.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count());
            t += n;
        }
    }
    // Unpack the display ports, as the Zynthian widget does.
    int string(int key) const { int k = key - 21; return int(display[k / 4]) >> (6 * (k % 4)) & 63; }
    bool struck(int key) const { return string(key) & 32; }
    int level(int key) const { return string(key) & 31; }
    bool held(int key) const { int k = key - 21; return int(display[22 + k / 22]) >> (k % 22) & 1; }
    int pedal(int i) const { return int(display[26]) >> (7 * i) & 127; }
    double rms(double from, double to) const {
        double s = 0; long a = long(from * rate), b = long(to * rate);
        for (long i = a; i < b; i++) s += l[i] * l[i] + r[i] * r[i];
        return std::sqrt(s / (2 * (b - a)));
    }
    void wav(const std::string& path) const {
        std::FILE* f = std::fopen(path.c_str(), "wb");
        uint32_t n = l.size() * 4, hz = uint32_t(rate), x;
        uint16_t w;
        auto u32 = [&](uint32_t v) { x = v; std::fwrite(&x, 4, 1, f); };
        auto u16 = [&](uint16_t v) { w = v; std::fwrite(&w, 2, 1, f); };
        std::fwrite("RIFF", 4, 1, f); u32(36 + n); std::fwrite("WAVEfmt ", 8, 1, f);
        u32(16); u16(1); u16(2); u32(hz); u32(hz * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(n);
        for (size_t i = 0; i < l.size(); i++) { u16(int16_t(std::lround(l[i] * 32767))); u16(int16_t(std::lround(r[i] * 32767))); }
        std::fclose(f);
    }
};
static int failures = 0;
static void check(bool ok, const char* name, double a = 0, double b = 0) {
    std::printf("%s  %-46s %.6g  %.6g\n", ok ? "ok  " : "FAIL", name, a, b);
    failures += !ok;
}
static double db(double a, double b) { return 20 * std::log10(a / b); }
// Strongest component near f, in cents from f.
static double cents(const Host& h, double f) {
    double best = -1, at = 0;
    long a = long(.1 * h.rate), n = long(.9 * h.rate);
    for (double c = -60; c <= 60; c += 2) {
        double w = 2 * M_PI * f * std::pow(2, c / 1200) / h.rate, re = 0, im = 0, cr = 1, ci = 0, kr = std::cos(w), ki = std::sin(w);
        for (long i = 0; i < n; i++) {
            double x = (h.l[a + i] + h.r[a + i]) * (.5 - .5 * std::cos(2 * M_PI * i / n));
            re += x * cr; im += x * ci;
            double t = cr * kr - ci * ki; ci = cr * ki + ci * kr; cr = t;
        }
        double p = re * re + im * im;
        if (p > best) { best = p; at = c; }
    }
    return at;
}
static int tests() {
    {
        Host h; h.play({}, .5);
        check(h.rms(0, .5) == 0, "silent without notes");
        h.play({{1000, 0x90, 60, 100}}, 1);
        double before = 0, peak = 0;
        for (long i = 0; i < 1000; i++) before = std::max<double>(before, std::fabs(h.l[i]));
        long first = 0; while (first < 48000 && std::fabs(h.l[first]) < 1e-5) first++;
        for (float x : h.l) peak = std::max<double>(peak, std::fabs(x));
        check(before == 0 && first >= 1000 && first < 1300, "note starts at its frame offset", first, before);
        check(peak > .01 && peak < 1, "note level sane", peak);
    }
    for (int q = 0; q < 3; q++) {
        double last = 0; bool up = true;
        for (int v : {10, 30, 50, 70, 90, 110, 127}) {
            Host h; h.c[QUALITY] = q; h.play({{0, 0x90, 60, v}}, .6);
            double x = h.rms(0, .6); up &= x > last; last = x;
        }
        check(up, "louder with velocity, quality", q, last);
    }
    for (int key : {33, 45, 57, 69, 81, 93}) {
        Host h; h.c[ROOM] = 0; h.play({{0, 0x90, key, 90}}, 1.1);
        double c = cents(h, 440 * std::pow(2, (key - 69) / 12.));
        check(std::fabs(c) <= (key == 69 ? 3 : 15), "in tune (key, cents)", key, c);
    }
    {
        Host a, b, c;
        for (Host* h : {&a, &b, &c}) h->c[ROOM] = 0, h->c[PEDAL] = 0;
        a.play({{0, 0x90, 60, 100}}, 2);
        b.play({{0, 0x90, 60, 100}, {24000, 0x80, 60, 0}}, 2);
        c.play({{0, 0xb0, 64, 127}, {0, 0x90, 60, 100}, {24000, 0x90, 60, 0}}, 2);
        check(db(a.rms(1, 2), b.rms(1, 2)) > 30, "damper stops the note (dB below held)", db(a.rms(1, 2), b.rms(1, 2)));
        check(std::fabs(db(a.rms(1, 2), c.rms(1, 2))) < 1, "sustain pedal keeps it ringing (dB)", db(a.rms(1, 2), c.rms(1, 2)));
        Host e; e.play({{0, 0x90, 60, 110}, {24000, 0xb0, 120, 0}}, 1);
        check(e.rms(.5, 1) == 0, "CC120 silences immediately", e.rms(.5, 1));
        Host s; s.play({{0, 0x90, 60, 110}, {24000, 0xb0, 123, 0}}, 40, 1024);
        check(s.rms(39, 40) == 0, "goes fully to sleep after release", s.rms(39, 40));
    }
    {
        std::vector<Ev> ev;
        for (int i = 0; i < 40; i++) ev.push_back({i * 1777L, 0x90, 30 + (i * 7) % 60, 40 + (i * 13) % 80});
        Host a, b; a.play(ev, 2, 128); b.play(ev, 2, 1024);
        double e = 0, p = 0;
        for (size_t i = 0; i < a.l.size(); i++) { e += std::pow(a.l[i] - b.l[i], 2); p += std::pow(a.l[i], 2); }
        check(std::sqrt(e / p) < 1e-3, "same sound at block 128 and 1024", std::sqrt(e / p));
    }
    {
        auto dry = [](std::vector<Ev> ev, double from, double to, float resonance = 100, float tuning = 440) {
            Host h; h.c[ROOM] = 0; h.c[PEDAL] = 0; h.c[RESONANCE] = resonance; h.c[TUNING] = tuning;
            h.play(ev, to);
            return h.rms(from, to);
        };
        const Ev on{0, 0x90, 48, 90}, off{24000, 0x80, 48, 0};
        double held = dry({on}, 1.5, 2);
        double caught = db(dry({on, off, {24000 + 2880, 0xb0, 64, 127}}, 1.5, 2), held);
        check(caught > -18 && caught < -5, "pedal catches a note 60 ms after release (dB)", caught);
        double last = -200, biggest = 0; bool up = true;
        for (int cc = 0; cc <= 127; cc += 4) {
            double x = std::max(-60., db(dry({{0, 0xb0, 64, cc}, on, off}, .8, 1), dry({on}, .8, 1)));
            up &= x >= last - .1;
            if (last > -200) biggest = std::max(biggest, x - last);
            last = x;
        }
        check(up && biggest < 12 && last > -.5, "half pedal is gradual (biggest step, full)", biggest, last);
        std::vector<Ev> soft{{0, 0xb0, 64, 127}, {0, 0x90, 60, 100}, {28800, 0x90, 60, 40}};
        double ring = db(dry(soft, .7, 1.2), dry({soft[0], soft[1]}, .7, 1.2));
        check(ring > -6 && ring < 1, "soft repeat keeps the loud note ringing (dB)", ring);
        // A softly held C3 should answer a short, loud C4. Compare with the note alone.
        double r[3]; int n = 0;
        for (float amount : {0.f, 100.f, 200.f}) {
            Host a, b;
            for (Host* h : {&a, &b}) h->c[ROOM] = 0, h->c[PEDAL] = 0, h->c[RESONANCE] = amount;
            a.play({{0, 0x90, 48, 1}, {9600, 0x90, 60, 110}, {19200, 0x80, 60, 0}}, 1.7);
            b.play({{0, 0x90, 48, 1}}, 1.7);
            double strike = a.rms(.2, .4);
            for (size_t i = 0; i < a.l.size(); i++) a.l[i] -= b.l[i], a.r[i] -= b.r[i];
            r[n++] = std::max(-120., db(a.rms(1.2, 1.7), strike));
        }
        check(r[0] < -100 && r[1] > -52 && r[1] < -40 && r[2] > r[1] + 4, "held strings answer other notes (dB)", r[1], r[2]);
        for (float hz : {415.f, 466.f}) {
            Host h; h.c[ROOM] = 0; h.c[TUNING] = hz; h.play({{0, 0x90, 69, 90}}, 1.1);
            check(std::fabs(cents(h, hz)) <= 3, "follows the tuning control (Hz, cents)", hz, cents(h, hz));
        }
    }
    {
        // Tone should not jump where one hammer layer hands over to the next. The layers
        // are separate fits: version 0.1 averages 250 to 280 cents here and 0.2 about 170.
        // Only Full mixes neighbouring layers, which nearly removes the steps.
        for (int q : {1, 2}) {
        double total = 0;
        for (int key : {40, 60, 72}) for (int v : {31, 56, 79, 103}) {
            double c[2];
            for (int i = 0; i < 2; i++) {
                Host h; h.c[ROOM] = 0; h.c[TOUCH] = 2; h.c[QUALITY] = q; h.play({{0, 0x90, key, v + i}}, .3);
                double slope = 0, power = 0;  // rms of the derivative over rms: a brightness measure
                for (size_t n = 1; n < h.l.size(); n++) { slope += std::pow(h.l[n] - h.l[n - 1], 2); power += h.l[n] * h.l[n]; }
                c[i] = std::sqrt(slope / power);
            }
            total += std::fabs(1200 * std::log2(c[1] / c[0])) / 12;
        }
        check(total < (q == 2 ? 60 : 190), "small brightness steps between layers (quality, cents)", q, total);
        }
    }
    {
        // Neighbouring keys should be about equally loud, unless evenness is turned down.
        int uneven[2]; double worst = 0;
        for (int on = 0; on < 2; on++) {
            Host h; h.c[ROOM] = 0; h.c[TOUCH] = 2; h.c[EVENNESS] = on ? 80 : 0;
            std::vector<Ev> ev;
            for (int i = 0; i < 88; i++) ev.push_back({i * 19200L, 0xb0, 120, 0}), ev.push_back({i * 19200L, 0x90, 21 + i, 60});
            h.play(ev, 88 * .4);
            uneven[on] = 0;
            for (int i = 1; i < 88; i++) {
                double step = std::fabs(db(h.rms(i * .4 + .012, i * .4 + .28), h.rms(i * .4 - .388, i * .4 - .12)));
                uneven[on] += step > 3;
                if (on) worst = std::max(worst, step);
            }
        }
        check(uneven[0] > 5 && uneven[1] == 0, "even keyboard (steps over 3 dB without, worst dB)", uneven[0], worst);
    }
    {
        Host h; h.c[ROOM] = 0; h.c[PEDAL] = 0;
        h.play({}, .1);
        bool still = true;
        for (float x : h.display) still &= x == 0;
        check(still, "display: at rest");
        h.play({{0, 0x90, 48, 100}, {0, 0x90, 108, 100}}, .2);
        int others = 0, lit = 0;
        for (int k = 21; k <= 108; k++) others += h.held(k), lit += h.struck(k);
        check(h.held(48) && h.held(108) && others == 2 && h.struck(48) && h.struck(108) && lit == 2, "display: keys and struck strings", others, lit);
        int loud = h.level(48);
        h.play({}, 2);
        check(h.level(48) < loud && h.level(48) > 0, "display: a held note fades", loud, h.level(48));
        int answering = 0;
        for (int k = 21; k <= 91; k++) answering += !h.struck(k) && h.level(k) > 12;
        check(answering == 0, "display: damped strings stay dark", answering);
        h.play({{0, 0xb0, 64, 64}, {0, 0xb0, 67, 127}, {0, 0xb0, 66, 127}, {0, 0x80, 48, 0}, {0, 0x80, 108, 0}}, .1);
        check(h.pedal(0) == 64 && h.pedal(1) == 127 && h.pedal(2) == 127 && !h.held(48), "display: pedals", h.pedal(0), h.pedal(2));
        h.play({{0, 0xb0, 64, 127}, {0, 0x90, 48, 110}}, 1);
        answering = 0;
        for (int k = 21; k <= 108; k++) answering += !h.struck(k) && h.level(k) > 12;
        check(answering > 5, "display: undamped strings answer", answering);
        h.play({{0, 0xb0, 120, 0}}, .1);
        lit = 0;
        for (int k = 21; k <= 108; k++) lit += h.level(k);
        check(lit == 0, "display: dark after CC120", lit);
        Host quiet, bare; quiet.play({{0, 0x90, 60, 90}}, 1);
        for (int i = 0; i < 27; i++) d->connect_port(bare.h, 13 + i, nullptr);
        bare.play({{0, 0x90, 60, 90}}, 1);
        check(quiet.l == bare.l && quiet.r == bare.r, "same sound without the display ports");
    }
    Host grand; grand.play({}, .2); grand.play({{0, 0x90, 60, 100}}, 1);
    // Harmonics 2 to 5 against the first, in dB, as in published recordings of real instruments. See keyboards.h.
    struct Real { int kind, key, velocity; double hz, at, dB[4]; };
    for (auto& x : std::vector<Real>{{10, 69, 111, 440, .03, {7.4, -2.9, -6.6, -19.2}}, {10, 69, 111, 440, 1.03, {-1.8, -16.8, -31.1, -46.8}},
                                     {10, 39, 115, 77.78, .05, {4.3, 4.9, -15.2, 1}}, {11, 43, 112, 98, .055, {5.3, 5.8, -4.4, 3.1}}}) {
        Host h; h.c[INSTRUMENT] = x.kind; h.c[TOUCH] = 2; h.play({{0, 0x90, x.key, x.velocity}}, x.at + .2);
        const int length = int(48000 * 8 / x.hz);
        double first = 0;
        for (int harmonic = 1; harmonic <= 5; harmonic++) {
            double a = 0, b = 0;
            for (int i = 0; i < length; i++) {
                double turn = 2 * M_PI * i / length, v = (1 - std::cos(turn)) * h.l[size_t(x.at * 48000) + i];
                a += v * std::cos(8 * harmonic * turn); b += v * std::sin(8 * harmonic * turn);
            }
            const double size = std::hypot(a, b);
            if (harmonic == 1) { first = size; continue; }
            const double off = db(size, first) - x.dB[harmonic - 2];
            // The bass recording is not clean enough to place its nearly silent 4th harmonic.
            if (x.dB[harmonic - 2] > -10 || x.key == 69) check(std::fabs(off) < 4, "electric: harmonics as recorded (instrument, dB off)", x.kind, off);
        }
    }
    {
        auto wobble = [](int cc) {
            Host h; h.c[INSTRUMENT] = 11; h.play({{0, 0xb0, 1, cc}, {0, 0x90, 60, 90}}, 1);
            double low = 1e9, high = 0;
            for (double t = .3; t < .65; t += .02) { double r = h.rms(t, t + .02); low = std::min(low, r); high = std::max(high, r); }
            return db(high, low);
        };
        check(wobble(127) > wobble(0) + 4, "electric: vibrato follows the wheel (dB)", wobble(127), wobble(0));
    }
    for (int kind : {1, 2, 4, 5, 6, 7, 10, 11, 18, 19, 20, 21, 22, 23, 24, 25}) {
        for (double hz : {44100., 48000., 96000.}) for (int key : {45, 69, 93}) {
            Host h(hz); h.c[INSTRUMENT] = kind; h.play({{0, 0x90, key, 90}}, 1.1);
            double c = cents(h, 440 * std::pow(2, (key - 69) / 12.));
            // With vibrato, the strongest component can be a sideband.
            check(std::fabs(c) <= (kind >= 18 ? 10 : 3), "keyboards: in tune (instrument, cents)", kind, c);
        }
        Host h, soft; h.c[INSTRUMENT] = soft.c[INSTRUMENT] = kind;
        h.play({{0, 0x90, 60, 127}, {24000, 0x80, 60, 0}}, 2);
        soft.play({{0, 0x90, 60, 1}, {24000, 0x80, 60, 0}}, 2);
        check(kind != 10 && kind != 11 ? h.l == soft.l : h.rms(0, .4) > 10 * soft.rms(0, .4), "keyboards: only electric pianos follow velocity", kind);
        check(std::fabs(db(h.rms(0, .4), grand.rms(0, .4))) < 6, "keyboards: about as loud as the grand (dB)", kind, db(h.rms(0, .4), grand.rms(0, .4)));
        check(h.rms(1.8, 2) < 1e-6, "keyboards: silent after release", kind, h.rms(1.8, 2));
        Host held; held.c[INSTRUMENT] = kind;
        held.play({{0, 0xb0, 64, 127}, {0, 0x90, 60, 90}, {24000, 0x80, 60, 0}}, 2);
        check(held.rms(1.8, 2) > 1e-4, "keyboards: pedal sustains", kind, held.rms(1.8, 2));
        std::vector<Ev> ev;
        for (int i = 0; i < 40; i++) ev.push_back({i * 1777L, i % 3 == 2 ? 0x80 : 0x90, 30 + (i / 3 * 7) % 60, 90});
        Host a, b; a.c[INSTRUMENT] = b.c[INSTRUMENT] = kind; a.play(ev, 2, 128); b.play(ev, 2, 1024);
        double worst = 0;
        for (size_t i = 0; i < a.l.size(); i++) worst = std::max<double>(worst, std::fabs(a.l[i] - b.l[i]));
        check(worst < 1e-3, "keyboards: same sound at block 128 and 1024", kind, worst);
        h.play({{0, 0x90, 48, 90}}, .2);
        check(h.held(48) && h.struck(48) && !h.struck(60), "keyboards: display", kind);
        h.c[INSTRUMENT] = 0;
        h.play({}, .2);
        check(h.rms(0, .2) == 0 && !h.held(48), "keyboards: changing instrument stops the notes", kind);
        h.play({{0, 0x90, 60, 100}}, 1);
        check(h.l == grand.l && h.r == grand.r, "keyboards: the grand is unchanged afterwards", kind);
    }
    {
        auto organ = [](std::vector<Ev> ev, double seconds, int block = 128) {
            Host h; h.c[ROOM] = 0; h.c[INSTRUMENT] = 3; h.play({}, .1, block); h.play(ev, seconds, block); return h;
        };
        // All tabs off, then the ones asked for
        auto tabs = [&](std::vector<int> ccs) {
            std::vector<Ev> ev;
            for (int cc : {14, 15, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 85, 86, 87, 89, 90}) ev.push_back({0, 0xb0, cc, 0});
            for (int cc = 70; cc <= 81; cc++) ev.push_back({0, 0xb0, cc, 0});
            for (int cc = 102; cc <= 118; cc++) ev.push_back({0, 0xb0, cc, 0});
            for (int cc : ccs) ev.push_back({0, 0xb0, cc, 127});
            return ev;
        };
        auto with = [&](std::vector<int> ccs, std::vector<Ev> notes, double seconds) {
            auto ev = tabs(ccs);
            ev.insert(ev.end(), notes.begin(), notes.end());
            return organ(ev, seconds);
        };
        Host h = organ({{0, 0x90, 60, 100}}, 1);
        check(std::fabs(db(h.rms(.1, .5), grand.rms(0, .4))) < 6, "organ: about as loud as the grand (dB)", db(h.rms(.1, .5), grand.rms(0, .4)));
        check(organ({{0, 0x90, 60, 1}}, 1).l == h.l, "organ: velocity is ignored");
        const Ev on{0, 0x90, 60, 100}, off{24000, 0x80, 60, 0};
        check(organ({on, off}, 2).rms(1.6, 2) < 1e-6, "organ: stops on release");
        check(with({}, {on}, 1).rms(0, 1) < 1e-6, "organ: silent with every tab off");
        // Each tibia tab of the upper manual sounds at its own pitch.
        const int tibias[] = {-12, 0, 7, 12, 19, 24, 28, 36};
        bool good = true;
        for (int i = 0; i < 8; i++) {
            auto x = with({111 + i}, {{0, 0x90, 57, 100}}, 1.1);
            good &= std::fabs(cents(x, 220 * std::pow(2, tibias[i] / 12.))) <= 3 && x.rms(.2, 1) > .001;
        }
        check(good, "organ: tibia tabs sound at their footages");
        // Every other stop makes a sound on its own manual and on no other.
        struct { int channel; std::vector<int> ccs; } manuals[] = {{0, {90, 102, 103, 104, 105, 106, 110, 70, 71, 72, 73, 74, 75}}, {1, {24, 25, 26, 27, 29, 30, 31}}, {2, {14, 15, 20, 21, 22}}};
        int wrong = 0;
        for (auto& m : manuals) for (int cc : m.ccs) for (int channel = 0; channel < 3; channel++)
            wrong += (with({cc}, {{0, 0x90 | channel, 48, 100}}, .4).rms(0, .4) > 1.5e-4) != (channel == m.channel);
        check(!wrong, "organ: each stop plays on its own manual", wrong);
        // [C04] Conn 544/552 Type 1 p. 23B, selected pulse rows relative to
        // Trumpet C5. This checks level, not timbre. See docs/conn-audit.md.
        struct { int channel, cc, key; double level; } chart[] = {{0, 90, 60, -3}, {0, 90, 84, -1}, {0, 103, 60, -1}, {0, 103, 84, -11}, {0, 104, 72, -8}, {0, 105, 72, -13},
            {0, 106, 60, -16}, {0, 106, 89, -18}, {0, 106, 77, -10}, {1, 24, 65, 3}, {1, 25, 48, -1}, {1, 26, 72, -13}, {1, 27, 60, -2}, {1, 27, 84, -22}};
        const double reference = with({90}, {{0, 0x90, 72, 100}}, 1.1).rms(.1, 1);
        double worst = 0;
        for (auto& c : chart) worst = std::max(worst, std::fabs(db(with({c.cc}, {{0, 0x90 | c.channel, c.key, 100}}, 1.1).rms(.1, 1), reference) - c.level));
        check(worst < 3, "organ: levels follow the service manual (dB)", worst);
        check(with({112, 81}, {on, off}, 1).rms(.8, 1) > 10 * with({112}, {on, off}, 1).rms(.8, 1), "organ: tibia sustain");
        // A generator has one keyer, so the 4' of one key and the 8' of its octave sound no louder together.
        const Ev upper{0, 0x90, 72, 100};
        check(std::fabs(db(with({114, 112}, {upper, on}, 1).rms(.3, 1), with({114, 112}, {upper, on, {0, 0x91, 72, 100}}, 1).rms(.3, 1))) < .1, "organ: shared tibia keyers do not add up");
        // Pedals: the lowest wins.
        auto both = with({20}, {{0, 0x92, 36, 100}, {0, 0x92, 43, 100}}, 1), low = with({20}, {{0, 0x92, 36, 100}}, 1);
        check(std::fabs(db(both.rms(.3, 1), low.rms(.3, 1))) < .1, "organ: pedals play one note at a time");
        auto once = with({72}, {on}, 3), twice = with({72}, {on, {96000, 0x90, 64, 100}}, 3), single = with({72, 76}, {on, {96000, 0x90, 64, 100}}, 3);
        check(once.rms(1.7, 2) < .3 * once.rms(0, .3), "organ: percussion fades");
        check(twice.rms(2, 2.3) > 3 * once.rms(2, 2.3) && single.rms(2, 2.3) < 2 * once.rms(2, 2.3), "organ: a new key strikes again, unless single touch");
        // Only the tibias and the vox humana turn. Their left and right then differ.
        auto spread = [](const Host& x) { double d = 0; for (size_t i = 24000; i < x.l.size(); i++) d = std::max<double>(d, std::fabs(x.l[i] - x.r[i])); return d; };
        check(spread(with({112, 87}, {on}, 2)) > 1e-3 && spread(with({103, 87}, {on}, 2)) < 1e-6, "organ: Leslie affects tibia and leaves Horn Diapason dry");
        // Couplers: 16 alone plays an octave down, 4 an octave up. Unison off silences the key itself.
        good = true;
        for (int cc : {107, 109}) good &= std::fabs(cents(with({103, 108, cc}, {{0, 0x90, 57, 100}}, 1.1), cc == 107 ? 110 : 440)) <= 3;
        check(good, "organ: solo couplers");
        good = true;
        for (int m = 0; m < 6; m++) good &= (with({103}, {{0, 0xb0, 82, m}, on}, .5).rms(.1, .5) > 1e-4) == (m != 3) && with({112}, {{0, 0xb0, 82, m}, on}, .5).rms(.1, .5) > 1e-3;
        check(good, "organ: modifiers, of which Tibia mutes the solo voices");
        // A tab turned on under a held key sounds, even after a silence.
        check(with({}, {on, {96000, 0xb0, 112, 127}}, 3).rms(2.2, 3) > 1e-3, "organ: a tab sounds a held key");
        // Tabs last through a change of instrument.
        auto kept = organ(tabs({}), .1); kept.c[INSTRUMENT] = 1; kept.play({}, .1); kept.c[INSTRUMENT] = 3; kept.play({{0, 0x90, 60, 100}}, .5);
        check(kept.rms(0, .5) < 1e-6, "organ: tabs stay when the instrument changes");
        for (int r = 1; r <= 11; r++) {
            auto x = organ({{0, 0xb0, 3, r}, {96000, 0xb0, 3, 0}}, 3);
            check(x.rms(0, 2) > .003 && x.rms(2.6, 3) == 0, "organ: rhythm plays and stops", r, x.rms(0, 2));
        }
        std::vector<Ev> ev{{0, 0xb0, 3, 6}};
        for (int i = 0; i < 40; i++) ev.push_back({i * 1777L, (i % 3 == 2 ? 0x80 : 0x90) | i / 3 % 3, 36 + (i / 3 * 7) % 48, 90});
        Host a = organ(ev, 2), b = organ(ev, 2, 1024);
        worst = 0;
        for (size_t i = 0; i < a.l.size(); i++) worst = std::max<double>(worst, std::fabs(a.l[i] - b.l[i]));
        check(worst < 1e-3, "organ: same sound at block 128 and 1024", worst);
        h.c[INSTRUMENT] = 0; h.c[ROOM] = 100; h.play({}, .2); h.play({{0, 0x90, 60, 100}}, 1);
        check(std::fabs(db(h.rms(0, 1), grand.rms(0, 1))) < .1, "organ: the grand is back afterwards");
    }
    for (int kind : {8, 9, 12}) {
        // Beating between the wires makes the level of a held note swell and fade.
        auto wobble = [](int kind) {
            Host h; h.c[ROOM] = 0; h.c[INSTRUMENT] = kind; h.play({{0, 0x90, 60, 90}}, 3);
            double rough = 0;
            for (int i = 10; i < 58; i++) rough += std::fabs(db(h.rms(i * .05, i * .05 + .05), h.rms(i * .05 - .05, i * .05)));
            return rough / 48;
        };
        for (int q = 0; q < 3; q++) for (double hz : {44100., 96000.}) {
            Host h(hz); h.c[QUALITY] = q; h.c[ROOM] = 0; h.c[INSTRUMENT] = kind; h.play({{0, 0x90, 69, 90}}, 1.1);
            check(std::fabs(cents(h, 440)) <= 16, "pianos: near pitch (instrument, cents)", kind, cents(h, 440));
        }
        Host h; h.c[INSTRUMENT] = kind; h.play({}, .2); h.play({{0, 0x90, 60, 100}}, 1);
        check(std::fabs(db(h.rms(0, .4), grand.rms(0, .4))) < 6, "pianos: about as loud as the grand (dB)", kind, db(h.rms(0, .4), grand.rms(0, .4)));
        check(kind != 9 || wobble(9) > 1.5 * wobble(0), "pianos: the honky-tonk beats (dB, grand)", wobble(kind), wobble(0));
        h.play({{0, 0x80, 60, 0}}, 4);
        check(h.rms(3.8, 4) < 1e-5, "pianos: damper stops the note", kind, h.rms(3.8, 4));
        h.c[INSTRUMENT] = 0; h.play({}, .2); h.play({{0, 0x90, 60, 100}}, 1);
        check(h.l == grand.l && h.r == grand.r, "pianos: the grand is unchanged afterwards", kind);
    }
    {
        // The Clavinet's switches, on E3: its string is 67.8 cm and the pickups are 4 and 13.8 cm from the end.
        auto harmonic = [](int n, int pickups, int switches) {
            Host h; h.c[ROOM] = 0; h.c[INSTRUMENT] = 40;
            h.play({{0, 0xb0, 16, pickups * 32}, {0, 0xb0, 17, switches * 8}, {0, 0x90, 52, 100}}, .6);
            double best = 0;
            for (double bend = 1; bend < 1.03; bend += .0005) {  // stiff strings: partials lie a little high
                double a = 0, b = 0, turn = 2 * M_PI * n * bend * 440 * std::pow(2, -17 / 12.) / 48000;
                for (int i = 2400; i < 26400; i++) { double v = h.l[i] * (1 - std::cos(2 * M_PI * (i - 2400) / 24000.)); a += v * std::cos(i * turn); b += v * std::sin(i * turn); }
                best = std::max(best, std::hypot(a, b));
            }
            return best;
        };
        check(db(harmonic(5, 1, 15), harmonic(4, 1, 15)) < -10, "clavinet: the centre pickup misses the 5th harmonic");
        check(db(harmonic(17, 2, 15), harmonic(12, 2, 15)) < -10, "clavinet: the bridge pickup misses the 17th harmonic");
        check(db(harmonic(1, 3, 15), harmonic(7, 3, 15)) < db(harmonic(1, 0, 15), harmonic(7, 0, 15)) - 10, "clavinet: out of phase has a weaker fundamental");
        check(db(harmonic(10, 0, 8), harmonic(1, 0, 8)) > 12 + db(harmonic(10, 0, 1), harmonic(1, 0, 1)), "clavinet: Brilliant is brighter than Soft");
        check(harmonic(1, 0, 0) < 1e-9, "clavinet: silent with no tone switch");
    }
    for (int kind = 13; kind <= 41; kind++) {
        if (kind == 18) kind = 26;
        // Which ones have no dampers, so that they ring on when the key is released.
        const bool rings = kind == 13 || (kind >= 15 && kind <= 17) || kind == 28 || (kind >= 36 && kind <= 38);
        for (double hz : {44100., 48000., 96000.}) for (int key : {45, 69, 93}) {
            Host h(hz); h.c[ROOM] = 0; h.c[INSTRUMENT] = kind; h.play({{0, 0x90, key, 90}}, 1.1);
            double c = cents(h, 440 * std::pow(2, (key - 69) / 12.));
            // Tubular bells have no component at the pitch the ear hears. Look an octave above.
            if (kind == 39) c = cents(h, 880 * std::pow(2, (key - 69) / 12.));
            if (kind == 41) c -= key == 45 ? -4 : key == 93 ? 9 : 0;  // the CP-80's own stretched tuning
            check(std::fabs(c) <= 4, "resonators: in tune (instrument, cents)", kind, c);
        }
        Host h; h.c[INSTRUMENT] = kind; h.play({}, .2); h.play({{0, 0x90, 60, 100}}, 1);
        check(std::fabs(db(h.rms(0, .4), grand.rms(0, .4))) < 6, "resonators: about as loud as the grand (dB)", kind, db(h.rms(0, .4), grand.rms(0, .4)));
        auto dry = [&](std::vector<Ev> ev, double from, double to) { Host h; h.c[ROOM] = 0; h.c[INSTRUMENT] = kind; h.play(ev, to); return h.rms(from, to); };
        const Ev on{0, 0x90, 48, 100}, off{4800, 0x80, 48, 0};
        check((dry({on}, 0, .4) > 5 * dry({{0, 0x90, 48, 20}}, 0, .4)) == (kind != 30), "resonators: louder with velocity, but for the harpsichord", kind);
        const double left = db(dry({on, off}, .5, .7) + 1e-12, dry({on}, .5, .7));
        check(rings ? std::fabs(left) < .01 : left < -40, "resonators: release (dB below held)", kind, left);
        check(std::fabs(db(dry({{0, 0xb0, 64, 127}, on, off}, .5, .7), dry({on}, .5, .7))) < .01, "resonators: pedal sustains", kind);
        Host again; again.c[ROOM] = 0; again.c[INSTRUMENT] = kind;
        again.play({on, {24000, 0x90, 48, 100}}, .6);
        double jump = 0, usual = 0;
        for (int i = 1; i < 28000; i++) (std::abs(i - 24000) < 3 ? jump : usual) = std::max<double>(std::abs(i - 24000) < 3 ? jump : usual, std::fabs(again.l[i] - again.l[i - 1]));
        // The old and new vibration overlap for a moment, so the slope may double. A click is steeper.
        check(jump <= 2 * usual, "resonators: no click on a repeated note", jump, usual);
        std::vector<Ev> ev;
        for (int i = 0; i < 40; i++) ev.push_back({i * 1777L, i % 3 == 2 ? 0x80 : 0x90, 30 + (i / 3 * 7) % 60, 90});
        Host a, b; a.c[INSTRUMENT] = b.c[INSTRUMENT] = kind; a.play(ev, 2, 128); b.play(ev, 2, 1024);
        double worst = 0;
        for (size_t i = 0; i < a.l.size(); i++) worst = std::max<double>(worst, std::fabs(a.l[i] - b.l[i]));
        check(worst < 1e-3, "resonators: same sound at block 128 and 1024", kind, worst);
        Host s; s.c[INSTRUMENT] = kind; s.play({{0, 0x90, 48, 110}, {24000, 0x80, 48, 0}}, 40, 1024);
        check(s.rms(39, 40) == 0, "resonators: goes fully to sleep", kind, s.rms(39, 40));
        h.c[INSTRUMENT] = 0; h.play({}, .2);
        check(h.rms(0, .2) == 0, "resonators: changing instrument stops the notes", kind);
        h.play({{0, 0x90, 60, 100}}, 1);
        check(h.l == grand.l && h.r == grand.r, "resonators: the grand is unchanged afterwards", kind);
    }
    for (double hz : {44100., 96000.}) {
        Host h(hz); h.c[ROOM] = 0; h.play({{0, 0x90, 69, 90}}, 1.1);
        check(std::fabs(cents(h, 440)) <= 3, "in tune at rate", hz, cents(h, 440));
    }
    {
        // Every key, junk MIDI, and controls jumping about, including out-of-range values.
        Host h; std::srand(1); bool ok = true; float peak = 0;
        for (int s = 0; s < 30; s++) {
            std::vector<Ev> ev;
            for (int i = 0; i < 60; i++) ev.push_back({std::rand() % 12000, 0x80 + std::rand() % 128, std::rand() % 256, std::rand() % 256});
            for (int i = 0; i < 40; i++) ev.push_back({std::rand() % 12000, 0x90, 21 + std::rand() % 88, 127});
            for (float& c : h.c) c = std::rand() % 9 ? float(std::rand() % 300 - 100) / 10 : NAN;
            h.play(ev, .25, 1 + std::rand() % 300);
            for (size_t i = 0; i < h.l.size(); i++) for (float x : {h.l[i], h.r[i]}) { ok &= std::isfinite(x); peak = std::max(peak, std::fabs(x)); }
        }
        check(ok && peak < 1, "stress: finite and limited", peak);
    }
    std::printf("%d failures\n", failures);
    return failures != 0;
}
static void timing(int block) {
    std::printf("budget %.0f us per %d frames\n%-9s %-34s %8s %8s %8s\n", block / .048, block, "quality", "scene", "avg %", "p99 %", "max %");
    for (int q = 2; q >= 0; q--) for (int scene = 0; scene < 4; scene++) {
        std::vector<Ev> ev;
        const char* name[] = {"8-note chords, 1/s, no pedal", "pedal down, 12 notes/s for 5 s", "32-note ff cluster, pedal down", "pedal down, 12/s, any velocity"};
        if (scene == 0) for (int b = 0; b < 5; b++) for (int k : {36, 43, 48, 52, 60, 64, 67, 72}) { ev.push_back({b * 48000L, 0x90, k, 90}); ev.push_back({b * 48000L + 40000, 0x80, k, 0}); }
        if (scene == 1) { ev.push_back({0, 0xb0, 64, 127}); for (int i = 0; i < 60; i++) { ev.push_back({i * 4000L, 0x90, 28 + (i * 5) % 61, 80}); ev.push_back({i * 4000L + 3000, 0x80, 28 + (i * 5) % 61, 0}); } }
        if (scene == 2) { ev.push_back({0, 0xb0, 64, 127}); for (int i = 0; i < 32; i++) ev.push_back({100, 0x90, 24 + i * 2, 120}); }
        if (scene == 3) { ev.push_back({0, 0xb0, 64, 127}); for (int i = 0; i < 60; i++) ev.push_back({i * 4000L, 0x90, 28 + (i * 5) % 61, 20 + (i * 37) % 100}); }
        Host h; h.c[QUALITY] = q; h.play(ev, 5, block);
        auto u = h.us; std::sort(u.begin(), u.end());
        double s = 0; for (double x : u) s += x;
        double k = 100 / (block / .048);
        std::printf("%-9s %-34s %8.1f %8.1f %8.1f\n", (const char*[]){"Eco", "Balanced", "Full"}[q], name[scene], k * s / u.size(), k * u[size_t(u.size() * .99)], k * u.back());
    }
}
// C major arpeggio with pedal, then chords at three dynamics, then a repeated low octave.
static void demo(const std::string& out) {
    std::vector<Ev> ev; long t = 4800;
    auto play = [&](int k, int v, long len) { ev.push_back({t, 0x90, k, v}); ev.push_back({t + len, 0x80, k, 0}); };
    ev.push_back({t, 0xb0, 64, 127});
    for (int k : {36, 48, 55, 60, 64, 67, 72, 76, 79, 84}) { play(k, 62 + k / 4, 12000); t += 10000; }
    t += 70000; ev.push_back({t, 0xb0, 64, 0}); t += 12000;
    for (int v : {35, 75, 118}) { for (int k : {41, 53, 57, 60, 65}) play(k, v, 40000); t += 60000; }
    for (int i = 0; i < 4; i++) { play(33, 100, 14000); play(45, 100, 14000); t += 18000; }
    const char* q[] = {"eco", "balanced", "full"};
    for (int i = 0; i < 3; i++) { Host h; h.c[QUALITY] = i; h.play(ev, t / 48000. + 3);
        float peak = 0; for (float x : h.l) peak = std::max(peak, std::fabs(x));
        std::printf("%s peak %.1f dBFS, rms %.1f dBFS\n", q[i], db(peak, 1), db(h.rms(0, t / 48000.), 1)); h.wav(out + "/open-grand-" + q[i] + ".wav"); }
}
// render <events.txt> <out.f32 or out.wav> <seconds> [control=value ...]
// Each event line is: milliseconds status data1 data2
static int renderFile(int argc, char** argv) {
    if (argc < 6) return 1;
    static const char* names[] = {"gain", "tone", "room", "width", "pedal", "touch", "quality", "tuning", "resonance", "evenness", "instrument"};
    std::vector<Ev> ev;
    std::FILE* f = std::fopen(argv[3], "r");
    if (!f) return 1;
    double ms; int a, b, c;
    while (std::fscanf(f, "%lf %d %d %d", &ms, &a, &b, &c) == 4) ev.push_back({std::lround(ms * 48), a, b, c});
    std::fclose(f);
    Host h;
    for (int i = 6; i < argc; i++) for (int j = 0; j < CONTROLS; j++) {
        size_t n = std::strlen(names[j]);
        if (!std::strncmp(argv[i], names[j], n) && argv[i][n] == '=') h.c[j] = float(std::atof(argv[i] + n + 1));
    }
    h.play(ev, std::atof(argv[5]));
    std::string out = argv[4];
    if (out.ends_with(".wav")) { h.wav(out); return 0; }
    f = std::fopen(out.c_str(), "wb");
    for (size_t i = 0; i < h.l.size(); i++) { std::fwrite(&h.l[i], 4, 1, f); std::fwrite(&h.r[i], 4, 1, f); }
    return std::fclose(f);
}
// watch <events.txt> <seconds>: print the display ports 30 times a second.
static int watch(int argc, char** argv) {
    if (argc < 5) return 1;
    std::vector<Ev> ev;
    std::FILE* f = std::fopen(argv[3], "r");
    if (!f) return 1;
    double ms; int a, b, c;
    while (std::fscanf(f, "%lf %d %d %d", &ms, &a, &b, &c) == 4) ev.push_back({std::lround(ms * 48), a, b, c});
    std::fclose(f);
    Host h;
    for (int i = 0; i < std::atof(argv[4]) * 30; i++) {
        std::vector<Ev> now;
        for (auto e : ev) if (e.at >= i * 1600L && e.at < (i + 1) * 1600L) now.push_back({e.at - i * 1600L, e.a, e.b, e.c});
        h.play(now, 1600 / 48000.);
        for (float x : h.display) std::printf("%.0f ", x);
        std::puts("");
    }
    return 0;
}
int main(int argc, char** argv) {
    if (argc < 3) return 1;
    bundle = argv[1];
    void* so = dlopen((bundle + "/open_grand.so").c_str(), RTLD_NOW);
    if (!so) { std::puts(dlerror()); return 1; }
    d = reinterpret_cast<LV2_Descriptor_Function>(dlsym(so, "lv2_descriptor"))(0);
    std::string mode = argv[2];
    if (mode == "test") return tests();
    if (mode == "render") return renderFile(argc, argv);
    if (mode == "watch") return watch(argc, argv);
    if (mode == "time") timing(argc > 3 ? std::atoi(argv[3]) : 128);
    if (mode == "demo") demo(argc > 3 ? argv[3] : ".");
}
