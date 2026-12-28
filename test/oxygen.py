# Checks the Oxygen Pro Mini driver without a Zynthian: python test/oxygen.py
import importlib.util, re, sys, types
from pathlib import Path
from types import SimpleNamespace as N

calls, sent = [], []
class Zyncore:
    def __getattr__(self, name): return lambda *a: (sent if name.startswith('ui_send') else calls).append((name, *a))
def module(name, **what):
    m = types.ModuleType(name); m.__dict__.update(what); sys.modules[name] = m; return m
module('zyncoder'); module('zyncoder.zyncore', lib_zyncore=Zyncore())
class Base:
    def __init__(s, sm, i, o=None): s.state_manager, s.chain_manager, s.idev = sm, sm.chain_manager, i
    def init(s): s.refresh()
    def end(s): pass
module('zyngine'); module('zyngine.ctrldev'); module('zyngine.ctrldev.zynthian_ctrldev_base', zynthian_ctrldev_base=Base)
module('zyngine.zynthian_signal_manager', zynsigman=N(S_CHAIN_MAN=1, S_STATE_MAN=2, register_queued=lambda *a: 0, unregister=lambda *a: 0))
module('zynautoconnect', get_midi_in_devid=lambda i: f'Oxygen Pro Mini IN {i}')
module('zyngui', zynthian_gui_config=N(font_family='', color_panel_bg='', color_panel_tx=''), zynthian_widget_base=N(zynthian_widget_base=object))
def load(path):
    s = importlib.util.spec_from_file_location(Path(path).stem, path); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); return m
m = load('src/zynthian_ctrldev_oxygen_pro_mini.py'); m.SCREEN = Path('src/zynthian_widget_open_grand.py').resolve()

# The controls as the plugin has them
class Control:
    def __init__(s, low, high): s.value_min, s.value_range, s.value = low, high - low, low
    def set_value(s, v): s.value = v
class Piano:
    eng_code, midi_chan = m.ENGINE, 0
    def __init__(s):
        s.controllers_dict = {n: Control(*r) for n, r in dict(gain=(-36, 12), tone=(-1, 1), room=(0, 100), width=(0, 150), pedal=(0, 100), resonance=(0, 200), evenness=(0, 100), touch=(0, 3), instrument=(0, 43)).items()}
piano = Piano(); synths = [piano]
panic, tape = [], []
state = N(**{n: lambda *a, n=n: tape.append(n) for n in ('stop_midi_playback', 'toggle_midi_record', 'stop_midi_record', 'start_midi_playback')}, all_sounds_off=lambda: panic.append(1), SS_LOAD_SNAPSHOT=1, chain_manager=N(SS_SET_ACTIVE_CHAIN=1, get_active_chain=lambda: N(get_processors=lambda: synths)))
one, three = (m.zynthian_ctrldev_oxygen_pro_mini(state, i) for i in (1, 3))
one.init(); three.init()
signals = m.zynsigman; old = one.signals(); assert [x[:2] for x in old] == [(1, 1), (2, 1)]
m.zynsigman = N(S_CHAIN_MAN=1, S_STATE_MAN=2, SS_SET_ACTIVE_CHAIN=7, SS_LOAD_SNAPSHOT=8)  # Vangelis
assert [x[:2] for x in one.signals()] == [(1, 7), (2, 8)]; m.zynsigman = signals
assert three.unroute_from_chains is True and not one.unroute_from_chains
assert ('zmip_set_ui_midi_chans', 1, 1 << 9) in calls and ('set_midi_filter_event_map', 11, 0, 110, 11, 9, 110) in calls
assert not any(c[1] == 3 for c in calls if c[0].startswith('zmip'))  # port 3 stays unrouted as a whole
c = piano.controllers_dict

# Keys, wheels and sustain pass through
for ev in ((0x90, 60, 99), (0x80, 60, 0), (0xe0, 0, 99), (0xb0, 64, 127), (0xf8, 0, 0)): assert not one.midi_event(ev), ev
assert one.midi_event((0xb0, 1, 99)) and not sent
# Both sets of sliders and knobs work on a piano, 
for first in (33, 44):
    for i, name in enumerate(('gain', 'tone', 'room', 'resonance')):
        for v in (127, 0): assert one.midi_event((0xb0, first + i, v)); assert c[name].value == c[name].value_min + c[name].value_range * (v > 0), name
for ccs in ((37, 38, 39, 40), (62, 63, 75, 76)):
    for cc, name in zip(ccs, m.PIANO_KNOBS): one.midi_event((0xb9 if cc in m.CLASHES else 0xb0, cc, 127)); assert c[name].value == c[name].value_min + c[name].value_range; one.midi_event((0xb0, cc, 0))
# Nothing on the controller changes the instrument
for ev in [(0x99, note, 80) for note in range(36, 52)] + [(0xb9, cc, v) for cc in (102, 103, 110, 111) for v in (127, 65, 63, 0)]: assert one.midi_event(ev) and not sent
one.midi_event((0xb9, 104, 127)); one.midi_event((0xb9, 104, 0)); assert panic == [1]
one.midi_event((0xb0, 54, 127)); assert not sent
for cc, does in ((119, 'toggle_midi_record'), (118, 'start_midi_playback'), (117, 'stop_midi_playback')):
    tape.clear(); three.midi_event((0xb0, cc, 127)); three.midi_event((0xb0, cc, 0)); assert tape[-1] == does and tape.count(does) == 1
    assert cc == 119 or tape[0] == 'stop_midi_record'
# The Conn: port 3's second copy does nothing, tabs and screen agree
for conn in (3, 42, 43):
    c['instrument'].value = conn; stops = one.screen.shared_stops(piano)
    three.midi_event((0xb0, 22, 127)); assert not sent
    one.midi_event((0x99, 49, 9)); one.midi_event((0x99, 38, 9)); assert stops[3] == 0 and not any(stops[t] for t in one.screen.REGISTERED)
    one.midi_event((0xb0, 34, 127)); assert [t for t in stops if t in one.screen.REGISTERED and stops[t]] == [t for t in one.screen.REGISTERED if t in m.CONN_SLIDERS[1]]
    one.midi_event((0xb0, 34, 30)); assert stops[112] and not stops[114]
    one.midi_event((0x99, 40, 9)); assert {t for t in one.screen.REGISTERED if stops[t]} == set(one.screen.REGISTRATIONS['Theatre'])
    one.midi_event((0x99, 50, 9)); assert stops[3] == 3; three.midi_event((0xb0, 117, 127)); assert stops[3] == 0; one.midi_event((0x99, 50, 9)); one.midi_event((0x99, 50, 9)); assert stops[3] == 0
    one.midi_event((0xb0, 39, 127)); assert stops[82] == 5; one.midi_event((0xb0, 39, 0)); one.midi_event((0xb0, 40, 0))
    was = {t: stops[t] for t in m.HEAVY}
    assert not one.midi_event((0xb0, 64, 127)) and {t: stops[t] for t in m.HEAVY} == m.HEAVY; one.midi_event((0xb0, 64, 90)); one.midi_event((0xb0, 64, 0)); assert {t: stops[t] for t in m.HEAVY} == was
    for cc, tab in m.MODE_BUTTONS.items():
        for on in (127, 0): one.midi_event((0xb0, cc, 127)); one.midi_event((0xb0, cc, 0)); assert stops[tab] == on
    now = {}; [now.__setitem__(cc, v) for _, _, cc, v in sent]; assert all(stops[cc] == v for cc, v in now.items()); assert all(0 <= v <= 127 and cc in stops for cc, v in now.items()); sent.clear()
    for tabs in m.CONN_SLIDERS:  # every tab of a slider exists on all three organs
        if isinstance(tabs, tuple): assert not set(tabs) & (set(one.screen.ONLY_553) | {one.screen.CHIME})
# Another synth gets everything back
synths[:] = [N(eng_code='ZY/ZynAddSubFX')]; calls.clear(); one.refresh()
assert ('zmip_set_ui_midi_chans', 1, 0) in calls and ('del_midi_filter_event_map', 11, 0, 110) in calls
assert not one.midi_event((0x99, 36, 99)) and not one.midi_event((0xb0, 33, 99)) and not one.midi_event((0xb0, 1, 99))
print('oxygen driver ok')
