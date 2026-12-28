"""Check the built VST3: its lists match the LV2 plugin, every instrument plays, and settings are saved.

    pip install pedalboard
    python test/plugin.py "build-plugin/OpenGrandFamily_artefacts/Release/VST3/Open Grand Family.vst3/Contents/x86_64-win/Open Grand Family.vst3"
"""
import re
import sys
from pathlib import Path

import numpy as np
from pedalboard import load_plugin

root = Path(__file__).resolve().parents[1]
ttl = (root / "src/open_grand.ttl").read_text(encoding="utf-8")
plugin = load_plugin(str(Path(sys.argv[1]).resolve()))
rate, note = 48000, [(bytes([0x90, 60, 100]), 0.0), (bytes([0x80, 60, 0]), 0.5)]


def play(events, seconds=1.0, hz=rate):
    return plugin(events, duration=seconds, sample_rate=hz, num_channels=2, buffer_size=512, reset=True)


for symbol in ("touch", "quality", "instrument"):
    port = ttl.split(f'lv2:symbol "{symbol}"')[1].split("] , [\n")[0]
    wanted = re.findall(r'rdfs:label "([^"]+)" ; rdf:value', port)
    found = list(plugin.parameters[symbol].valid_values)
    assert found == wanted, (symbol, found, wanted)

assert np.abs(play([])).max() == 0, "silent without notes"
for name in plugin.parameters["instrument"].valid_values:
    plugin.instrument = name
    sound = play(note)
    assert np.isfinite(sound).all() and .01 < np.abs(sound).max() < 1, (name, np.abs(sound).max())

# Another sample rate keeps the pitch. A4, within half a percent.
plugin.instrument = "Concert Grand"
for hz in (44100, 48000, 96000, 44100):
    sound = play([(bytes([0x90, 69, 90]), 0.0)], 1.0, hz)[0]
    spectrum = np.abs(np.fft.rfft(sound * np.hanning(len(sound))))
    low, high = int(400 * len(sound) / hz), int(480 * len(sound) / hz)
    peak = (low + spectrum[low:high].argmax()) * hz / len(sound)
    assert abs(peak - 440) < 2.2, (hz, peak)

plugin.instrument = "Marimba"
saved = plugin.raw_state
plugin.instrument = "Koto"
plugin.raw_state = saved
assert plugin.instrument == "Marimba", plugin.instrument
# The PSR's panel is saved, and choosing another instrument in the music program starts afresh.
plugin.instrument = "PSR-36 Piano"
piano = play(note)
play([(bytes([0xb0, 52, 31]), 0.0)], .1)
koto, saved = play(note), plugin.raw_state
assert np.abs(koto - piano).max() > .01, "the voice changes"
plugin.instrument = "Koto"
play(note)
plugin.raw_state = saved
assert np.abs(play(note) - koto).max() < 1e-3, "the panel is saved"
plugin.instrument = "PSR-36 Vibes"
vibes = play(note)
plugin.instrument = "PSR-36 Piano"
assert np.abs(vibes - koto).max() > .01 and np.abs(play(note) - piano).max() < 1e-3, "a fresh panel"
# The organ's tabs are set by controllers, and belong to the saved project too.
plugin.instrument = "Conn Trinidad 553"
plugin.room = 0
theatre = play(note)
play([(bytes([0xb0, tab, 0]), 0.0) for tab in (111, 112, 114)] + [(bytes([0xb0, 90, 127]), 0.0)], .1)
trumpet, saved = play(note), plugin.raw_state
play([(bytes([0xb0, tab, 127]), 0.0) for tab in (111, 112, 114)] + [(bytes([0xb0, 90, 0]), 0.0)], .1)
level = lambda a, b: np.abs(a - b).max()
assert level(theatre, trumpet) > .01, "tabs change the sound"
assert level(play(note), trumpet) > .01
plugin.raw_state = saved
again = play(note)
loud = lambda x: np.abs(np.fft.rfft(x[0]))
assert np.corrcoef(loud(again), loud(trumpet))[0, 1] > .99, "tabs come back with the project"
print("plugin ok:", len(plugin.parameters["instrument"].valid_values), "instruments")
