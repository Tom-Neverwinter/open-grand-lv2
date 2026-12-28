// The plugin for desktop music programs: the same code as the LV2 plugin, in a JUCE wrapper.
#include "../src/open_grand.cpp"
#include <BinaryData.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace {
constexpr int CONTROLS = PORTS - GAIN;
// In the order of Port, with the LV2 plugin's symbols and names.
const char* const symbols[CONTROLS] = {"gain", "tone", "room", "width", "pedal", "touch", "quality", "tuning", "resonance", "evenness", "instrument"};
const char* const names[CONTROLS] = {"Output", "Voicing", "Concert Room", "Stereo Width", "Sustain Depth", "Touch", "Quality",
    "A4 Tuning", "String Resonance", "Key Evenness", "Instrument"};
const char* const units[CONTROLS] = {"dB", "", "%", "%", "%", "", "", "Hz", "%", "%", ""};
const juce::StringArray touches{"Balanced", "Gentle", "Linear", "Original"}, qualities{"Eco", "Balanced", "Full"};
// In the order of the scale points in open_grand.ttl. test/plugin.py compares the two.
const juce::StringArray instruments{
    "Concert Grand", "PSR-36 Piano", "PSR-16 Piano", "Conn Trinidad 553", "PSR-36 Elec. Piano", "PSR-36 Harpsichord",
    "PSR-36 Music Box", "PSR-36 Vibes", "Old Upright", "Honky-Tonk", "Rhodes Stage 73", "Wurlitzer 200A", "Fortepiano",
    "Concert Harp", "Nylon Guitar", "Hammered Dulcimer", "Marimba", "Toy Piano", "PSR-36 Brass", "PSR-36 Horn",
    "PSR-36 Flute", "PSR-36 Oboe", "PSR-36 Clarinet", "PSR-36 Strings", "PSR-36 Jazz Organ", "PSR-36 Elec. Guitar",
    "Steel-String Guitar", "Banjo", "Koto", "Ukulele", "Harpsichord", "Clavichord", "Upright Bass", "Pizzicato Strings",
    "Celesta", "Vibraphone", "Xylophone", "Glockenspiel", "Kalimba", "Tubular Bells", "Clavinet-Style", "Yamaha CP-80",
    "Conn Theatrette 552", "Conn Minuet 544", "Purple Toy Guitar", "Kids' Xylophone"};

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    auto add = [&](int port) {
        const int i = port - GAIN;
        const juce::ParameterID id{symbols[i], 1};
        if (port == TOUCH || port == QUALITY || port == INSTRUMENT)
            all.add(std::make_unique<juce::AudioParameterChoice>(id, names[i],
                port == TOUCH ? touches : port == QUALITY ? qualities : instruments,
                port == QUALITY ? 1 : int(initial[port])));  // Balanced, for modest laptops
        else
            all.add(std::make_unique<juce::AudioParameterFloat>(id, names[i],
                juce::NormalisableRange<float>(lowest[port], highest[port], port == TONE ? .01f : .1f), initial[port],
                juce::AudioParameterFloatAttributes().withLabel(units[i])));
    };
    add(INSTRUMENT);  // first in the window
    for (int port = GAIN; port < INSTRUMENT; port++) add(port);
    return all;
}

class Plugin : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener {
public:
    juce::MidiKeyboardState keys;  // the keyboard in the window
    juce::AudioProcessorValueTreeState state{*this, nullptr, "OpenGrand", layout()};

    Plugin() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo())) {
        jassert(instruments.size() == Keyboards::LAST + 1);
        for (auto& tab : tabs) tab = -1;
        for (int i = 0; i < CONTROLS; i++) wanted[i] = state.getRawParameterValue(symbols[i]);
        state.addParameterListener("instrument", this);
    }

    void prepareToPlay(double sampleRate, int) override {
        keys.reset();
        if (piano && rate == sampleRate) { piano->reset(); return; }
        // Piano::start() may run only once, so another rate takes a new piano.
        auto next = std::make_unique<Piano>();
        jassert(size_t(BinaryData::lune_binSize) == sizeof(Lune::Model));
        std::memcpy(next->params(), BinaryData::lune_bin, sizeof(Lune::Model));
        next->midiEvent = 1;
        next->midi = sequence();
        for (int i = 0; i < CONTROLS; i++) next->control[GAIN + i] = &controls[i];
        next->start(sampleRate);
        piano = std::move(next);
        rate = sampleRate;
        restore = true;
    }
    // Whatever the window plays or switches.
    void play(const juce::MidiMessage& m) {
        const juce::SpinLock::ScopedLockType lock(pendingLock);
        if (pending.data.size() < 32768) pending.addEvent(m, 0);  // nobody listens while the sound is off
        if (m.isController() && setup(m.getControllerNumber())) tabs[m.getControllerNumber()] = m.getControllerValue();
    }
    // Controllers that set the instrument up, and so belong in a saved project: the organ's tabs and tempo, the
    // Clavinet's switches, the panel of the PSRs. Not the rhythm (3), which would start to play by itself.
    static bool setup(int cc) {
        return cc == 9 || (cc >= 40 && cc <= 61) || (cc >= 14 && cc <= 31) || (cc >= 70 && cc <= 118 && cc != 88 && !(cc >= 91 && cc <= 101));
    }
    std::array<std::atomic<int>, 128> tabs;  // -1 when never touched
    // Another instrument starts with a fresh PSR panel. The window sends its own after the choice.
    void parameterChanged(const juce::String&, float value) override {
        if (const int now = juce::roundToInt(value); now != chosen.exchange(now))
            for (size_t cc = 40; cc <= 61; cc++) tabs[cc] = -1;
    }
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override {
        const int frames = audio.getNumSamples();
        // From the window first, then the music program.
        if (const juce::SpinLock::ScopedTryLockType lock(pendingLock); lock.isLocked() && !pending.isEmpty()) {
            pending.addEvents(midi, 0, frames, 0);
            midi.swapWith(pending);
            pending.clear();
        }
        // A saved setup of the organ's tabs or the Clavinet's switches goes before everything else.
        if (restore.exchange(false)) {
            juce::MidiBuffer all;
            for (int cc = 0; cc < 128; cc++)
                if (const int v = tabs[cc]; v >= 0) all.addEvent(juce::MidiMessage::controllerEvent(1, cc, v), 0);
            all.addEvents(midi, 0, frames, 0);
            midi.swapWith(all);
        }
        keys.processNextMidiBuffer(midi, 0, frames, true);
        for (int i = 0; i < CONTROLS; i++) controls[i] = wanted[i]->load();
        sequence()->atom.size = sizeof(LV2_Atom_Sequence_Body);
        for (const auto event : midi) {
            if (event.numBytes != 3) continue;
            if ((event.data[0] & 0xf0) == 0xb0 && setup(event.data[1])) tabs[event.data[1]] = event.data[2];
            struct { LV2_Atom_Event e; uint8_t m[8]; } x{};
            x.e.time.frames = event.samplePosition;
            x.e.body = {3, 1};
            std::memcpy(x.m, event.data, 3);
            lv2_atom_sequence_append_event(sequence(), sizeof(events) - sizeof(LV2_Atom), &x.e);
        }
        midi.clear();
        piano->left = audio.getWritePointer(0);
        piano->right = audio.getWritePointer(1);
        piano->run(uint32_t(frames));
    }
    void reset() override { if (piano) piano->reset(); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }

    void getStateInformation(juce::MemoryBlock& out) override {
        auto xml = state.copyState().createXml();
        if (!xml) return;
        juce::StringArray list;
        for (int cc = 0; cc < 128; cc++) if (tabs[cc] >= 0) list.add(juce::String(cc) + ":" + juce::String(tabs[cc].load()));
        xml->setAttribute("tabs", list.joinIntoString(" "));
        copyXmlToBinary(*xml, out);
    }
    void setStateInformation(const void* data, int size) override {
        auto xml = getXmlFromBinary(data, size);
        if (!xml || !xml->hasTagName(state.state.getType())) return;
        const auto saved = xml->getStringAttribute("tabs");
        xml->removeAttribute("tabs");
        state.replaceState(juce::ValueTree::fromXml(*xml));  // before the tabs: a new instrument clears the panel
        for (auto& tab : tabs) tab = -1;
        for (const auto& item : juce::StringArray::fromTokens(saved, " ", "")) {
            const int cc = item.upToFirstOccurrenceOf(":", false, false).getIntValue();
            if (cc > 0 && cc < 128 && setup(cc)) tabs[cc] = juce::jlimit(0, 127, item.fromFirstOccurrenceOf(":", false, false).getIntValue());
        }
        restore = true;
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

private:
    std::unique_ptr<Piano> piano;
    double rate = 0;
    juce::SpinLock pendingLock;
    juce::MidiBuffer pending;
    std::atomic<bool> restore{false};
    std::atomic<int> chosen{0};
    std::atomic<float>* wanted[CONTROLS] = {};
    float controls[CONTROLS] = {};
    alignas(8) uint8_t events[65536] = {};
    LV2_Atom_Sequence* sequence() { return reinterpret_cast<LV2_Atom_Sequence*>(events); }
};

// The web page, web/index.html, as the plugin's window. It draws the instruments. The sound stays here.
class Window : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Window(Plugin& p) : AudioProcessorEditor(p), plugin(p), page(options()) {
        addAndMakeVisible(page);
        setResizable(true, true);
        setResizeLimits(700, 480, 2400, 1600);
        int width = 1240, height = 780;
        if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {  // never larger than a small laptop's
            width = std::min(width, screen->userArea.getWidth() - 40);
            height = std::min(height, screen->userArea.getHeight() - 80);
        }
        setSize(width, height);
        page.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    }
    static bool possible() { return juce::WebBrowserComponent::areOptionsSupported(basic()); }
    void resized() override { page.setBounds(getLocalBounds()); }

private:
    using Browser = juce::WebBrowserComponent;
    Plugin& plugin;
    bool ready = false;
    float shown[CONTROLS] = {};
    int tabsShown[128] = {};
    bool lit[16][128] = {};
    Browser page;

    static Browser::Options basic() {
        return Browser::Options().withBackend(Browser::Options::Backend::webview2)
            .withWinWebView2Options(Browser::Options::WinWebView2()
                // The default is beside the program, where a music program may not write.
                .withUserDataFolder(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("OpenGrandFamily"))
                .withBackgroundColour(juce::Colour(0xff17120e)));
    }
    Browser::Options options() {
        return basic().withNativeIntegrationEnabled()
            .withEventListener("hello", [this](const juce::var&) { hello(); })
            .withEventListener("play", [this](const juce::var& message) { play(message); })
            .withResourceProvider([](const juce::String& path) -> std::optional<Browser::Resource> {
                if (path != "/") return std::nullopt;
                const auto* data = reinterpret_cast<const std::byte*>(BinaryData::window_html);
                return Browser::Resource{std::vector<std::byte>(data, data + BinaryData::window_htmlSize), "text/html; charset=utf-8"};
            });
    }
    void hello() {  // the page is there and knows nothing yet
        for (auto& x : shown) x = std::numeric_limits<float>::quiet_NaN();
        for (auto& x : tabsShown) x = -1;
        for (auto& channel : lit) std::fill(std::begin(channel), std::end(channel), false);
        ready = true;
        startTimerHz(30);
        timerCallback();
    }
    void play(const juce::var& message) {
        if (const auto* m = message["midi"].getArray(); m && m->size() == 3) {
            const int a = (*m)[0], b = (*m)[1], c = (*m)[2];
            if (a < 0x80 || a > 0xef || b < 0 || b > 127 || c < 0 || c > 127) return;
            plugin.play(juce::MidiMessage(a, b, c));
            if ((a & 0xf0) == 0xb0) tabsShown[b] = c;
        }
        if (const auto* m = message["control"].getArray(); m && m->size() == 2) {
            const int i = (*m)[0];
            if (i < 0 || i >= CONTROLS) return;
            auto* parameter = plugin.state.getParameter(symbols[i]);
            const float x = parameter->convertTo0to1(float((*m)[1]));
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(x);
            parameter->endChangeGesture();
            shown[i] = parameter->convertFrom0to1(x);  // the page has this already
        }
    }
    static void add(juce::Array<juce::var>& list, std::initializer_list<juce::var> item) { list.add(juce::Array<juce::var>(item)); }
    void timerCallback() override {
        if (!ready) return;
        juce::Array<juce::var> controls, tabs, notes;
        for (int i = 0; i < CONTROLS; i++)
            if (const float x = plugin.state.getRawParameterValue(symbols[i])->load(); x != shown[i]) {
                add(controls, {i, shown[i] = x});
                if (GAIN + i == INSTRUMENT) std::fill(tabsShown + 40, tabsShown + 62, -1);  // the page draws a new PSR panel
            }
        for (int cc = 0; cc < 128; cc++)
            if (const int v = plugin.tabs[size_t(cc)]; v >= 0 && v != tabsShown[cc]) add(tabs, {cc, tabsShown[cc] = v});
        for (int channel = 0; channel < 16; channel++) for (int key = 21; key <= 108; key++)
            if (const bool on = plugin.keys.isNoteOn(channel + 1, key); on != lit[channel][key]) add(notes, {channel, key, lit[channel][key] = on});
        if (!controls.isEmpty()) page.emitEventIfBrowserIsVisible("controls", controls);
        if (!tabs.isEmpty()) page.emitEventIfBrowserIsVisible("tabs", tabs);
        if (!notes.isEmpty()) page.emitEventIfBrowserIsVisible("notes", notes);
    }
};

// For a computer without Microsoft's WebView2: JUCE's own list of controls, with a keyboard under it.
class PlainWindow : public juce::AudioProcessorEditor {
public:
    explicit PlainWindow(Plugin& p) : AudioProcessorEditor(p), list(p), piano(p.keys, juce::MidiKeyboardComponent::horizontalKeyboard) {
        addAndMakeVisible(list);
        addAndMakeVisible(piano);
        piano.setAvailableRange(21, 108);
        piano.setLowestVisibleKey(36);
        piano.setOctaveForMiddleC(4);
        setSize(840, 560);
    }
    void resized() override {
        auto area = getLocalBounds();
        piano.setBounds(area.removeFromBottom(110));
        list.setBounds(area);
    }

private:
    juce::GenericAudioProcessorEditor list;
    juce::MidiKeyboardComponent piano;
};
juce::AudioProcessorEditor* Plugin::createEditor() {
    if (Window::possible()) return new Window(*this);
    return new PlainWindow(*this);
}
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Plugin; }
