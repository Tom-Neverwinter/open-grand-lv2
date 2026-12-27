// The plugin for a web page: the same code as the LV2 plugin, with a plain C interface.
#include "../src/open_grand.cpp"
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

static Piano* piano;
static float left[128], right[128], controls[PORTS];
alignas(8) static uint8_t events[16384];
static auto* sequence = reinterpret_cast<LV2_Atom_Sequence*>(events);
static void clear() { sequence->atom.size = sizeof(sequence->body); }

EXPORT(create) void* create() {
    piano = new Piano;
    piano->midiEvent = 1;
    piano->midi = sequence;
    piano->left = left;
    piano->right = right;
    for (int i = GAIN; i < PORTS; i++) controls[i] = initial[i], piano->control[i] = &controls[i];
    clear();
    return piano->params();  // copy lune.bin here, then call start
}
EXPORT(paramsSize) int paramsSize() { return sizeof(Lune::Model); }
EXPORT(start) void start(double rate) { piano->start(rate); }
// Index as in the LV2 ports, counted from Output = 0, with Instrument = 10.
EXPORT(control) void control(int i, float x) { if (i >= 0 && i < PORTS - GAIN) controls[GAIN + i] = x; }
EXPORT(midi) void midi(int a, int b, int c) {
    struct { LV2_Atom_Event e; uint8_t m[8]; } x{};
    x.e.body = {3, 1};
    x.m[0] = uint8_t(a); x.m[1] = uint8_t(b); x.m[2] = uint8_t(c);
    lv2_atom_sequence_append_event(sequence, sizeof(events) - sizeof(LV2_Atom), &x.e);
}
EXPORT(run) void run(int n) { piano->run(uint32_t(n)); clear(); }
EXPORT(beat) int beat() { return piano->beat(); }
EXPORT(leftChannel) float* leftChannel() { return left; }
EXPORT(rightChannel) float* rightChannel() { return right; }
