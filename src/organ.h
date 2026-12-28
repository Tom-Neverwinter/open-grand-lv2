#pragma once
// Theatre organs after the Conn Trinidad 553, Theatrette 552 and Minuet 544: two manuals, pedals, tabs,
// Leslie and rhythm. The 552 and 544 are the ones in the manual. The 553 adds estimates to them.
// [p. N] is a printed page of the Conn Minuet 544 / Theatrette 552 Type 1 service manual.
// docs/conn-sources.md lists every number with its page, its sum and how sure it is. The 553 layout is
// inferred from the visual reference in README.md. No 553 circuit was verified.
// MIDI assignments, DSP constants and fits are implementation choices unless cited.
//
// In loving memory of Lee and June Winterringer. From your grandson.
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <iterator>

class Organ {
public:
    static constexpr int TABS = 49;  // 36 tabs, then 12 rocker switches, then a tab that only the older models have
    // The controller number of each, in panel order from left to right.
    static constexpr uint8_t tabs[TABS] = {14, 15, 20, 21, 22, 23,  24, 25, 26, 27, 28,  29, 30, 31,  85, 86, 87, 89,
        90, 102, 103, 104, 105, 106,  107, 108, 109, 110,  111, 112, 113, 114, 115, 116, 117, 118,
        70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81,  83};
    enum { RHYTHM = 3, TEMPO = 9, MODIFIER = 82 };

    float tuning = 1, tone = 0;
    float wheel = 0;     // modulation, 0 to 1: turns the Leslie from slow to fast. At rest the tabs decide
    bool older = false;  // the 552 and 544. They differ only in the range of the solo keyboard, which is not enforced
    float swing[88] = {};

    void init(int sampleRate) {
        rate = float(sampleRate);
        for (int v = 0; v < VOICES; v++) for (int p = 0; p < 128; p++) weight[v][p] = balance(v, p);
        std::copy(std::begin(weight[VOX]), std::end(weight[VOX]), weight[VOX_HIGH]);
        for (int i : {1, 2, 7, 11, 12, 15, 16, 28, 29, 31}) on[i] = true;  // a warm theatre sound
        reset();
    }
    // Stops the notes. The tabs stay as they are.
    void reset() {
        for (auto& manual : held) std::fill(std::begin(manual), std::end(manual), false);
        for (auto& bus : level) std::fill(std::begin(bus), std::end(bus), 0.f);
        for (int p = 0; p < 128; p++) phase[p] = .5f + .5f * std::sin(p * 78.233f);
        for (auto& f : filters) f.a = f.b = 0;
        std::fill(std::begin(line), std::end(line), 0.f);
        std::fill(std::begin(drum), std::end(drum), 0.f);
        std::fill(std::begin(swing), std::end(swing), 0.f);
        sway = angle = clock = repeat = hiss = shot = strum = pluck = dark[0] = dark[1] = 0;
        speed = leslie();
        depth = leslie() > 0;
        rhythm = step = write = 0;
    }
    // Channel 1 plays the upper manual (solo), 2 the lower (accompaniment), 3 the pedals. Others the upper.
    void key(int channel, int m, bool down) {
        const int manual = channel == 1 || channel == 2 ? channel : 0;
        const bool legato = std::any_of(std::begin(held[manual]), std::end(held[manual]), [](bool x) { return x; });
        held[manual][m] = down;
        if (!down) return;
        // Audit P1: every pedal press retriggers, even above a held lower pedal.
        // [p. 13] Q718/C721 describe the trigger separately from pitch selection.
        if (manual == 2) pluck = 1;
        // [p. 22] routine check 9, Single Touch.
        // Each new key strikes all the held ones again, unless Single Touch is on.
        if (manual == 0 && !(on[SINGLE_TOUCH] && legato)) shot = 1;
    }
    bool control(int cc, int v) {
        for (int i = 0; i < TABS; i++) if (tabs[i] == cc) { on[i] = v > 63; return true; }
        if (cc == RHYTHM) { rhythm = std::min(v, RHYTHMS); step = 0; clock = 0; if (rhythm) hit(); }
        else if (cc == TEMPO) tempo = 40 + 1.5f * v;
        else if (cc == MODIFIER) modifier = std::min(v, int(FULL));
        else return false;
        return true;
    }
    bool playing() const { return rhythm; }
    int beat() const { return rhythm ? 1 + step / rhythms[rhythm - 1].perBeat : 0; }

    // Fills interleaved stereo. At most 128 frames.
    void render(float* out, int n) {
        float target[BUSES][128] = {};
        const bool repeating = on[TIBIA_REPEAT];
        // [p. 12] C711/Q710 select the lowest pedal. Per-pitch release tails are a DSP approximation.
        const int foot = int(std::find(std::begin(held[2]), std::end(held[2]), true) - std::begin(held[2]));
        for (int i = 0; i < TABS; i++) if (on[i] && stops[i].bus != NONE && has(i)) {
            const Stop& s = stops[i];
            // [p. 5] Fig. 2: no generator below note 18, and the chime starts at note 30
            const int lowest = !older || s.manual == 2 ? 12 : i == CHIME ? 53 : 41;
            for (int m = s.manual == 2 ? foot : 21; m <= (s.manual == 2 ? std::min(foot, 108) : 108); m++) {
                if (!held[s.manual][m]) continue;
                auto add = [&](int p) {
                    if (p < lowest) return;
                    p = std::max(p, 12);
                    // [p. 5] Fig. 2, the 552's keying chart, folds down an octave above notes 85 and 73.
                    while (p > (s.bus == TIBIA ? 108 : 96)) p -= 12;  // the organ has no generators above these
                    float& to = target[s.bus][p];
                    to += s.gain * (s.bus < VOICES ? weight[s.bus][s.bus >= BANJO ? m : p] : 1);
                    if (s.bus == TIBIA) to = std::min(to, 1.f);  // two stops that share a generator do not add up
                    if (s.bus == VOX) target[VOX_HIGH][p] = to;
                };
                // The couplers act on the voices, not on the tibias or the percussion.
                if (s.bus == HARPSICHORD) add(m + 12);
                const bool couples = s.manual < 2 && s.bus < BANJO;
                if (!couples || s.manual == 1 || !on[UNISON_OFF]) add(m + s.offset);
                if (couples && s.manual == 0 && on[SOLO_16]) add(m + s.offset - 12);
                if (couples && on[s.manual ? ACCOMP_4 : SOLO_4]) add(m + s.offset + 12);
            }
        }
        // [p. 6] bias and supply modulation. [p. 23B] gives 6.4 CPS with L+F.
        // The tremolo bends all the generators: Light, Full, or both for fast and heavy. The speed of
        // both together is Conn's 6.4 Hz. The slow speed and the depths are estimates.
        float time[128], bent = 0, swell[128], again[128];
        const bool light = on[TREMOLO_L], heavy = on[TREMOLO_F];
        const bool chime = older && on[CHIME];  // [p. 6, 9] stops the tremolo, and has the longest decay
        const float bend = modifier == NO_TREM || chime ? 0 : light && heavy ? .0075f : heavy ? .006f : light ? .0025f : 0;
        const float strummed = 1 - follow(.05f);
        const float beatRate = light && heavy ? 6.4f : 5.2f;
        for (int i = 0; i < n; i++) {
            sway = wrap(sway + beatRate / rate);
            const float turn = bend * std::sin(TAU * sway);
            time[i] = bent += 1 + turn;
            swell[i] = 1 + 12 * turn;  // it modulates the supply of the generators too
            repeat += 10 / rate;       // [p. 17] Q420/R511 shared 10 Hz maximum. Speed control omitted.
            strum *= strummed;
            if (repeat >= 1) repeat -= 1, strum = 1;
            again[i] = strum;
        }
        for (auto& bus : mix) std::fill(bus, bus + n, 0.f);
        float direct[128] = {}, rotor[128] = {};
        // [p. 7] lowest tibia octave directly keyed, others use Fig. 7 [p. 8]. The times are R x C:
        // 18K, 100K and 2.23M with C90, .68 uF.
        // [p. 24A] tests 11-14: blocking voltages 0/+20/+14/-30 V.
        // [p. 8-9] give +30/+80 V drives and a 24 V clamp circuit. The 28 V
        // normalization below is an approximation. Do not use it as a bench voltage.
        const float contact = follow(.0015f), open = follow(.0122f), close = follow(.068f), linger = follow(1.5f);
        const bool fast = on[FAST_ATTACK];  // charges from 80 V, clamped at the usual level
        const float knee = chime ? 9 : on[SUSTAIN_LONG] ? 20 / 28.f : on[SUSTAIN_REVERB] ? 14 / 28.f : 0;
        // [p. 61] 47K x .56 uF = 26 ms. The releases are estimates.
        const float footOpen = follow(.026f), footClose = follow(on[PEDAL_SUSTAIN] ? .5f : .05f);
        for (int p = 12; p <= 108; p++) {
            // [p. 6-7] octave detuning. The cent offsets and alternating signs are estimates.
            // Chorus puts the octaves out of tune with each other.
            const float cents = 2 * std::sin(p * 12.9898f) + (on[CHORUS] ? 5.f * (p / 12 % 2 ? 1 : -1) : 0);
            const float w = 440 * tuning * std::exp2((p - 69 + .01f * cents) / 12) / rate;
            int used[BUSES], count = 0;
            for (int b = 0; b < BUSES; b++) {
                if (target[b][p] > 1e-6f || level[b][p] > 1e-6f) used[count++] = b;
                else level[b][p] = 0;
            }
            if (count && w < .45f) {
                float still = tibiaLevel(TIBIA_STILL, p), moving = tibiaLevel(TIBIA_ROTOR, p);
                if (modifier == NO_TREM) still += moving, moving = 0;
                const bool pulses = used[0] < VOICES, sines = used[count - 1] >= VOICES;
                for (int i = 0; i < n; i++) {
                    const float x = wrap(phase[p] + w * time[i]);
                    const float pulse = pulses ? saw(x, w) - saw(wrap(x + WIDTH), w) : 0, sine = sines ? std::sin(TAU * x) : 0;
                    for (int u = 0; u < count; u++) {
                        const int b = used[u];
                        float& now = level[b][p];
                        const float to = target[b][p];
                        if (b < VOICES) {
                            now += (to - now) * (b <= STRING_BASS ? (to > now ? footOpen : footClose) : contact);
                            mix[b][i] += now * swell[i] * pulse;
                        } else if (b == TIBIA) {
                            if (p <= 52) now += (to - now) * contact;
                            else if (to > now) now = std::min(to, now + ((fast ? 80 / 28.f : to) - now) * open);
                            else if (now > to) now = std::max(to, now + ((fast && !knee ? -30 / 28.f : to) - now) * (now > knee ? close : linger));
                            const float x = now * swell[i] * (repeating ? again[i] : 1) * sine;
                            direct[i] += still * x;
                            rotor[i] += moving * x;
                        } else {
                            now += (to - now) * (to > now ? footOpen : footClose);
                            direct[i] += now * sine;
                        }
                    }
                }
            }
            phase[p] = wrap(phase[p] + w * bent);
        }
        // [p. 16] C431 (1 uF), 1.32/.795/.570 Mohm in descending priority.
        // The half-RC envelope is estimated. [p. 17] Normal/Special switching is omitted.
        const float struck = 1 - follow(.5f * (on[PIANO_TAB] ? 1.32f : on[GUITAR_TAB] || on[HARPSICHORD_TAB] ? .795f : .57f));
        const float plucked = 1 - follow(on[PEDAL_SUSTAIN] ? .6f : .25f);
        float pulse[2][128] = {}, envelope[128];
        for (int v = 0; v < VOICES; v++) {
            const Voicing& s = voicings[v];
            Filter& f = filters[v];
            const float g = std::tan(TAU / 2 * std::min(.4f, s.hz * std::exp2(tone) / rate)), k = 1 / s.q, a1 = 1 / (1 + g * (g + k));
            float e = v == STRING_BASS ? pluck : shot;
            for (int i = 0; i < n; i++) {
                e *= v == STRING_BASS ? plucked : struck;
                envelope[i] = v == BANJO || v == MANDOLIN ? again[i] : v == STRING_BASS || v >= PIANO ? e : 1;
            }
            if (v == STRING_BASS) nextPluck = e;
            else if (v == HARP) nextShot = e;
            // [p. 10] No Trem redirects Vox and tibias away from the rotor.
            // Audit M1: Vox otherwise bypasses the TIBIA_ONLY mute below.
            float* to = (v == VOX || v == VOX_HIGH) && modifier != NO_TREM ? rotor : v <= STRING_BASS ? direct : pulse[v >= TUBA && v <= HORN];
            for (int i = 0; i < n; i++) {
                const float high = (mix[v][i] - (g + k) * f.a - f.b) * a1, mid = g * high + f.a, bottom = g * mid + f.b;
                f.a = 2 * mid - f.a;
                f.b = 2 * bottom - f.b;
                to[i] += envelope[i] * (s.low * bottom + s.band * mid + s.high * high);
            }
        }
        pluck = nextPluck; shot = nextShot;
        // [p. 10-11] C338-C340/R340-R341. Simplified EQ. FULL omits the
        // documented pedal boost and pulse bass network change (audit M2).
        for (int k = 0; k < 2; k++) {
            const float c = follow(modifier == BRIGHT ? 1 / (TAU * 350) : 1 / (TAU * 900));
            for (int i = 0; i < n; i++) {
                const float x = pulse[k][i];
                dark[k] += (x - dark[k]) * c;
                direct[i] += modifier == BRIGHT ? x - .8f * dark[k] : modifier == MELLOW ? dark[k] : modifier == TIBIA_ONLY ? k * dark[k] : x;
            }
        }
        for (int i = 0; i < n; i++) spin(LOUDNESS * direct[i], LOUDNESS * rotor[i], out + 2 * i);
        if (rhythm) for (int i = 0; i < n; i++) {
            const float x = drums();
            out[2 * i] += x;
            out[2 * i + 1] += x;
        }
        for (int k = 0; k < 88; k++) swing[k] = held[0][k + 21] || held[1][k + 21] || held[2][k + 21] ? .05f : 0;
    }

private:
    static constexpr float TAU = 6.283185307f, WIDTH = .2f, LOUDNESS = .016f;
    // The voices made from the pulse, each with a filter, then the two kinds of pure tone.
    enum Bus : int8_t { PEDAL_TUBA, PEDAL_DIAPASON, STRING_BASS, TRUMPET, CLARINET, HORN_DIAPASON, VIOLE, SOFT_STRING, VOX, VOX_HIGH, KINURA,
        TUBA, DIAPASON, CELLO, HORN, BANJO, MANDOLIN, PIANO, GUITAR, HARPSICHORD, HARP, VOICES, TIBIA = VOICES, BOURDON, BUSES, NONE };
    enum Modifier { NORMAL, NO_TREM, BRIGHT, TIBIA_ONLY, MELLOW, FULL };
    // Tabs that are not stops, and the rockers
    enum { PEDAL_SUSTAIN = 5, ACCOMP_4 = 10, TREMOLO_L = 14, TREMOLO_F, LESLIE_FAST, LESLIE_SLOW, SOLO_16 = 24, UNISON_OFF, SOLO_4,
           PIANO_TAB = 38, GUITAR_TAB, HARPSICHORD_TAB, SINGLE_TOUCH = 42, TIBIA_REPEAT, CHORUS, FAST_ATTACK, SUSTAIN_REVERB, SUSTAIN_LONG, CHIME };
    // [p. 30-35] Figs. 20-33. The 552 and 544 lack the pedal flute, accompaniment nazard, clarinet, kinura
    // and tibias 5 1/3, 1 3/5 and 1. Whether the 553 has a Chime Harmonic is not known.
    bool has(int i) const { return older ? i != 3 && i != 13 && i != 19 && i != 27 && i != 30 && i != 34 && i != 35 : i != CHIME; }
    struct Stop { int8_t manual; Bus bus; int8_t offset; float gain; };
    static constexpr Stop stops[TABS] = {
        // Pedal: tuba 16, diapason 16, bourdon 16, flute 8, string bass 8, sustain. The tuba, diapason
        // and string bass are 5 dB below their levels, for the bass that Conn's speakers would lose. The
        // bourdon is 1 to 2 dB below the chart. The flute is an estimate.
        {2, PEDAL_TUBA, -12, .56f}, {2, PEDAL_DIAPASON, -12, .56f}, {2, BOURDON, -12, 3.2f}, {2, BOURDON, 0, 1.6f}, {2, STRING_BASS, 0, .56f}, {2, NONE, 0, 0},
        // Accompaniment: tuba 8, diapason 8, cello 8, French horn 8, coupler 4
        {1, TUBA, 0, 1}, {1, DIAPASON, 0, 1}, {1, CELLO, 0, 1}, {1, HORN, 0, 1}, {1, NONE, 0, 0},
        // Accompaniment tibias 8, 4, 2 2/3
        {1, TIBIA, 0, 1}, {1, TIBIA, 12, 1}, {1, TIBIA, 19, 1},
        // General tremolo light and full, Leslie tremolo and celeste
        {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0},
        // Solo: brass trumpet, clarinet, horn diapason, viole d'orchestre, soft string, vox humana, all 8.
        // Couplers 16, unison off, 4. Kinura 8. The clarinet and kinura are estimates.
        {0, TRUMPET, 0, 1}, {0, CLARINET, 0, 1}, {0, HORN_DIAPASON, 0, 1}, {0, VIOLE, 0, 1}, {0, SOFT_STRING, 0, 1}, {0, VOX, 0, 1},
        {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, KINURA, 0, 1},
        // Solo tibias 16, 8, 5 1/3, 4, 2 2/3, 2, 1 3/5, 1
        {0, TIBIA, -12, 1}, {0, TIBIA, 0, 1}, {0, TIBIA, 7, 1}, {0, TIBIA, 12, 1}, {0, TIBIA, 19, 1}, {0, TIBIA, 24, 1}, {0, TIBIA, 28, 1}, {0, TIBIA, 36, 1},
        // Rockers: banjo 16, mandolin 4, piano 16, guitar 16, harpsichord 8 and 4, string harp 4
        {0, BANJO, -12, 1}, {0, MANDOLIN, 12, 1}, {0, PIANO, -12, 1}, {0, GUITAR, -12, 1}, {0, HARPSICHORD, 0, .7f}, {0, HARP, 12, 1},
        // Single touch, tibia repeat, chorus, fast tibia attack, tibia sustain reverb and long
        {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0}, {0, NONE, 0, 0},
        // Chime harmonic: [p. 5] four semitones up. Its level is an estimate.
        {0, TIBIA, 4, 1},
    };
    struct Voicing { float hz, q, low, band, high; };
    // Estimated filter shapes. A level match alone cannot determine harmonic content.
    static constexpr Voicing voicings[VOICES] = {
        {300, 1.2f, 1, .6f, 0}, {250, .7f, 1, .2f, 0}, {500, .8f, 1, .5f, .2f},
        {777, 1.48f, .01f, 1, .62f}, {1100, 1.5f, .8f, .6f, .05f}, {343, .65f, 1, .85f, .05f}, {917, 1.81f, 1, .49f, .62f}, {914, 1.15f, 1, .74f, .52f},
        {723, 5, 0, .32f, 0}, {2288, 5, 0, 1, 0},  // Vox pair, fitted parameters
        {3200, 2, 0, .8f, .6f},
        {472, .86f, .02f, 1, 0}, {624, .51f, 1, .36f, 0}, {1061, 1.07f, 1, .02f, .47f}, {312, 3.3f, .05f, 1, 0},
        {1362, 1.95f, 0, 1, 0}, {1221, .91f, 1, .12f, .41f}, {755, .92f, 1, .01f, .33f}, {649, 1.44f, .08f, 0, 1}, {411, 2.21f, .76f, 1, .67f}, {981, 1.59f, 1, .56f, .77f}};
    // [p. 23B] relative dB, Full, maximum expression. Columns F2/C3/.../C8,
    // pedals C1/F1/C2. X terminates a row. VOX_HIGH inherits VOX weights.
    // Model additions: pedal mix, Clarinet/Kinura, percussion padding below F3,
    // and still tibia C7/F7/C8 (-40/-50/-60). See test/conn-audit.cjs.
    static constexpr float X = 99;
    static constexpr float levels[VOICES + 2][12] = {
        {2, 5, 9, X}, {13, 15, 15, X}, {12, 12, 12, X},
        {-9, -8, -5, -3, -1, 0, 0, -1, -4, -5, X}, {-6, X}, {2, 0, 1, -1, -2, -6, -8, -11, -15, -17, X}, {-7, -8, -6, -7, -6, -8, -8, -10, -12, -12, X},
        {-11, -13, -11, -12, -11, -13, -13, -15, -17, -18, X}, {-22, -20, -17, -16, -11, -13, -10, -12, -18, -13, X}, {X}, {-8, X},
        {-2, -1, .5f, 2, 3, 1, 0, -4, X}, {2, -1, 1, -1, -2, -5, -7, -11, X}, {-10, -12, -10, -11, -11, -13, -14, -17, X}, {-10, -6, -4, -2, -3, -11, -16, -22, X},
        {-17, -17, -17, -14, -11, -10, -8, -6, -4, X}, {1, 1, 1, -.5f, -2, -4, -8, -10, X}, {11, 11, 11, 10, 11, 10, 9, 7, 5, X}, {-5, -5, -5, -3, 1, 3, 5, 7, 9, X},
        {8, 8, 8, 7, 7, 5, 3, 2, 2, X}, {4, 4, 4, 3, 3, 2, 1, 1, X},
        {0, 2, 5, 0, -3, -9, -16, -23, -29, -40, -50, -60},  // the tibias from the still speaker
        {-17, -8, 0, 2, 4, 3, 1, 0, 0, -3, -2, -10}};       // and from the Leslie
    enum { TIBIA_STILL = VOICES, TIBIA_ROTOR };
    struct Filter { float a = 0, b = 0; };

    // Rhythms: bass drum, brush, cymbal, wood block. One character is one step.
    // [p. 17-18] describe 22 patterns in two banks and two breaks. These 11 patterns
    // are approximations. The separate Composite Rhythm Unit manual is needed.
    struct Rhythm { int steps, perBeat; const char* parts[4]; };
    static constexpr int RHYTHMS = 11;
    static constexpr Rhythm rhythms[RHYTHMS] = {
        {8, 2, {"x.x.x.x.", "......xx", "........", "x.x.x.x."}},                                      // tango
        {16, 2, {"x.....x.x.....x.", "....x.......x...", "x.xxx.xxx.xxx.xx", "x..x..x...x.x..."}},      // rhumba
        {16, 2, {"x..xx..xx..xx..x", "................", "xxxxxxxxxxxxxxxx", "x..x..x...x..x.."}},      // bossa nova
        {8, 2, {"x...x...", "..x...xx", "........", "........"}},                                      // march
        {8, 2, {"x..xx...", "..x...x.", "xxxxxxxx", "........"}},                                      // teen beat
        {8, 2, {"x...x...", "..x...x.", "x.x.x.x.", "........"}},                                      // fox trot
        {6, 2, {"x.....", "..x.x.", "x.x.x.", "......"}},                                              // waltz
        {18, 6, {"x...........x.....", "x.xxx.x.xxx.xxxxxx", "..................", ".................."}},  // bolero
        {12, 3, {"x.....x.....", "...x.....x..", "x..x.xx..x.x", "............"}},                      // swing
        {12, 3, {"x..x..x..x..", "..x..x..x..x", "x..x..x..x..", "............"}},                      // bounce
        {12, 3, {"x.....x.....", "...x.x...x.x", "x..x.xx..x.x", "x..........."}},                      // dixieland
    };

    float rate = 48000;
    bool on[TABS] = {}, held[3][128] = {};
    int modifier = NORMAL;
    float weight[VOICES][128] = {}, phase[128] = {}, level[BUSES][128] = {}, mix[VOICES][128] = {}, dark[2] = {};
    Filter filters[VOICES];
    float sway = 0, repeat = 0, shot = 0, strum = 0, pluck = 0, nextShot = 0, nextPluck = 0;
    int write = 0;
    float speed = 0, depth = 0, angle = 0, line[2048] = {};
    int rhythm = 0, step = 0;
    float tempo = 110, clock = 0, drum[4] = {}, thump = 0, hiss = 0;
    uint32_t noise = 1;

    static float wrap(float x) { return x - std::floor(x); }
    float follow(float seconds) const { return 1 - std::exp(-1 / (seconds * rate)); }
    // Turns a second. Both tabs up stop the Leslie.
    float leslie() const { return wheel > 0 ? .8f + 5.8f * wheel : on[LESLIE_FAST] ? 6.6f : on[LESLIE_SLOW] ? .8f : 0; }
    // Reads a row of the chart. Its columns are a fourth and a fifth apart by turns.
    static float chart(int row, int p) {
        const float* db = levels[row];
        int last = 0;
        while (last < 11 && db[last + 1] != X) last++;
        const float first = row <= STRING_BASS ? 24 : 41, x = (p - first) / 12.f, whole = std::floor(x), part = x - whole;
        const float split = row <= STRING_BASS ? 5 / 12.f : 7 / 12.f;
        const float at = std::clamp(2 * whole + (part < split ? part / split : 1 + (part - split) / (1 - split)), 0.f, float(last));
        const int k = std::min(int(at), std::max(0, last - 1));
        return last ? db[k] + (at - k) * (db[k + 1] - db[k]) : db[0];
    }
    // How strongly to drive the filter of a voice so that it comes out at the level on the chart.
    static float balance(int voice, int p) {
        const Voicing& s = voicings[voice];
        // The percussion is charted by key. These are the octaves its pulses are taken from.
        const int from = voice == BANJO || voice == PIANO || voice == GUITAR ? -12 : voice == MANDOLIN || voice == HARP ? 12 : 0;
        const float f = 440 * std::exp2((p + from - 69) / 12.f);
        float power = 0;
        for (int h = 1; h * f < 15000; h++) {
            const float a = 4 / (TAU / 2 * h) * std::sin(TAU / 2 * h * WIDTH);
            power += .5f * a * a * std::norm(response(s, h * f) + (voice == VOX ? response(voicings[VOX_HIGH], h * f) : 0));
        }
        return std::pow(10.f, chart(voice, p) / 20) * .7071f / std::sqrt(std::max(power, 1e-9f));
    }
    static std::complex<float> response(const Voicing& s, float hz) {
        const std::complex<float> x(0, hz / s.hz);
        return (s.low + s.band * x + s.high * x * x) / (1.f + x / s.q + x * x);
    }
    float tibiaLevel(int row, int p) const {
        const float f = 440 * std::exp2((p - 69) / 12.f);
        // [p. 10] Bright endpoints F2 -10 dB, A6 -13 dB. Linear dB interpolation is estimated.
        // The chart was measured with Full on, which removes a capacitor that dulls the tibias, as does Tibia.
        const float corner = modifier == NORMAL || modifier == NO_TREM ? 1800 : modifier == MELLOW ? 700 : 1e9f;  // estimates
        const float db = chart(row, p) - (modifier == BRIGHT ? 10 + 3 * std::clamp((p - 41) / 52.f, 0.f, 1.f) : 0);
        return std::pow(10.f, db / 20) / std::sqrt(1 + f / corner * f / corner);
    }
    // Sawtooth with its corner rounded off, to keep it from aliasing.
    static float saw(float x, float w) {
        float y = 2 * x - 1;
        if (x < w) { const float t = x / w; y -= t + t - t * t - 1; }
        else if (x > 1 - w) { const float t = (x - 1) / w; y -= t * t + t + t + 1; }
        return y;
    }
    // [p. 22] check 15 documents fast/stop/slow. Speeds, delay and inertia are estimates.
    // Leslie: a turning horn heard from two sides. It takes time to change speed. Only the tibias
    // and the vox humana go through it.
    void spin(float still, float x, float* out) {
        const float ease = 1 / (.7f * rate);
        speed += (leslie() - speed) * ease;
        depth += ((leslie() > 0) - depth) * ease;
        angle = wrap(angle + speed / rate);
        line[write] = x;
        for (int side = 0; side < 2; side++) {
            const float turn = std::sin(TAU * (angle + .3f * side));
            const float back = (.0005f + .00018f * depth * turn) * rate;
            const int whole = int(back);
            const float part = back - whole, a = line[(write - whole) & 2047], b = line[(write - whole - 1) & 2047];
            out[side] = still + (a + part * (b - a)) * (1 - .22f * depth * (1 + turn));
        }
        write = (write + 1) & 2047;
    }
    void hit() {
        for (int d = 0; d < 4; d++) if (rhythms[rhythm - 1].parts[d][step] == 'x') {
            drum[d] = 1;
            if (d == 0) thump = 0;
        }
    }
    float drums() {
        const Rhythm& r = rhythms[rhythm - 1];
        clock += tempo * r.perBeat / (60 * rate);
        if (clock >= 1) { clock -= 1; step = (step + 1) % r.steps; hit(); }
        noise = noise * 1664525u + 1013904223u;
        const float white = float(int32_t(noise)) * 4.6566e-10f;
        hiss += (white - hiss) * .35f;
        const float sharp = white - hiss;
        thump += (50 + 70 * drum[0] * drum[0]) / rate;
        const float x = .22f * drum[0] * std::sin(TAU * thump) + .06f * drum[1] * hiss * 2 + .03f * drum[2] * sharp
                      + .06f * drum[3] * std::sin(TAU * 1900 * clock * 60 / (tempo * r.perBeat));
        static constexpr float seconds[4] = {.09f, .06f, .035f, .012f};
        for (int d = 0; d < 4; d++) drum[d] -= drum[d] / (seconds[d] * rate);
        return x;
    }
};
