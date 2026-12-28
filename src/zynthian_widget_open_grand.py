# -*- coding: utf-8 -*-
# Open Grand LV2: Zynthian widget. Shows the strings, keys and pedals of the piano, or the console of a Conn.
#
# The plugin packs its state into whole numbers (see updateDisplay() in open_grand.cpp):
#   strings_1..22  four strings each, 6 bits per string: level 0-31 (2 dB steps), then 32 if struck
#   keys_1..4      22 keys each, one bit per held key
#   pedals         sustain, sostenuto and soft, 7 bits each

import math
import tkinter

from zyncoder.zyncore import lib_zyncore
from zyngui import zynthian_gui_config
from zyngui import zynthian_widget_base

MULTI_INSTANCE = True

STRINGS = [f"strings_{i + 1}" for i in range(22)]
KEYS = [f"keys_{i + 1}" for i in range(4)]
PAGES = ("Sound", "Playing", "Setup")  # Zynthian may add its own, such as "MIDI Controllers"
BLACK = (1, 3, 6, 8, 10)
WOUND = 24  # strings with a copper winding

BG = "#0d0f12"
FELT = "#7d1f24"
COPPER = "#6b4835"
STEEL = "#4a525d"
GOLD = "#ffc766"
BLUE = "#8fc3ff"
WHITE_KEY = "#e9e7e1"
BLACK_KEY = "#15171a"
PRESSED = "#e09a3a"
PEDAL = "#2a323d"
ACCENT = "#e3b25c"
DIM_TEXT = "#a4adb8"
TAB = "#1a1e24"

# The Conns, as on the browser page (web/index.html): controller, colour, lettering
CONNS = CONN, CONN_552, CONN_544 = 3, 42, 43  # values of the instrument control
CHIME, ONLY_553 = 83, (21, 31, 102, 110, 113, 117, 118)  # tabs only on the older two, and only on the 553
RED, MAROON, AMBER, CREAM, BLACK_TAB = "#a5122c", "#6b1020", "#c98320", "#e8e0c8", "#26262a"
INK, LAMP, LIT = "#2a2118", "#ff9a3c", "#ffd28a"
SMALL_FONT = "DejaVu Sans Condensed"  # Zynthian's own font is too wide for the stop tabs
ARCS = (
    (((14, RED, "Tuba\n16"), (15, CREAM, "Diap\n16"), (20, CREAM, "Bour\n16"), (21, CREAM, "Flute\n8"), (22, CREAM, "Str\nbass"), (23, CREAM, "Ped\nsus")),
     ((24, MAROON, "Tuba\n8"), (25, CREAM, "Diap\n8"), (26, AMBER, "Cello\n8"), (27, MAROON, "Horn\n8"), (28, BLACK_TAB, "Acc\nacc\n4")),
     ((29, CREAM, "Tibia\n8"), (30, CREAM, "Tibia\n4"), (31, CREAM, "Naz\n2⅔")),
     ((85, CREAM, "Trem\nL"), (86, CREAM, "Trem\nF"), (87, CREAM, "Tibia\nLesl\ntrem"), (89, CREAM, "Tibia\nLesl\ncel"))),
    (((90, RED, "Brass\nTrpt\n8"), (102, RED, "Clar\n8"), (103, CREAM, "Horn\nDiap\n8"), (104, AMBER, "Viole\n8"), (105, AMBER, "Soft\nstr\n8"),
      (106, RED, "Vox\n8"), (107, BLACK_TAB, "Solo\nsolo\n16"), (108, BLACK_TAB, "Uni\noff"), (109, BLACK_TAB, "Solo\nsolo\n4"), (110, MAROON, "Kin\n8")),
     ((111, CREAM, "Tibia\n16"), (112, CREAM, "Tibia\n8"), (113, CREAM, "Tibia\n5⅓"), (114, CREAM, "Tibia\n4"), (115, CREAM, "Naz\n2⅔"),
      (116, CREAM, "Tibia\n2"), (117, CREAM, "Tibia\n1⅗"), (118, CREAM, "Tibia\n1"), (CHIME, CREAM, "Chm\nharm"))),
)
TREMOLOS = (23, CHIME, 85, 86, 87, 89)  # red lettering
RHYTHM, TEMPO, MODIFIER = 3, 9, 82
# Buttons: controller, the value it sets, lettering. A value of None switches between on and off.
ROWS = (
    tuple((70 + i, None, t) for i, t in enumerate(("Banjo", "Mandolin", "Piano", "Guitar", "Harpsi-\nchord", "String\nHarp", "Single\nTouch", "Tibia\nRepeat"))),
    tuple((RHYTHM, i + 1, t) for i, t in enumerate(("Tango", "Rhumba", "Bossa\nNova", "March", "Teen\nBeat", "Fox\nTrot", "Waltz", "Bolero", "Swing", "Bounce", "Dixie-\nland")))
    + ((TEMPO, -4, "Tempo\n−"), (TEMPO, 4, "Tempo\n+")),
    tuple((MODIFIER, i, t) for i, t in enumerate(("Normal", "No\nTrem", "Bright", "Tibia", "Mellow", "Full")))
    + ((80, None, "Sustain\nReverb"), (81, None, "Sustain\nLong"), (79, None, "Attack\nFast"), (78, None, "Chorus")),
    tuple(("registration", t, t) for t in ("Theatre", "Tibias", "Strings", "Reeds", "Percussion", "Full Organ", "Cancel")),
)
REGISTRATIONS = {
    "Theatre": (15, 20, 25, 29, 30, 86, 87, 111, 112, 114),  # as the plugin starts
    "Tibias": (20, 29, 30, 86, 87, 112, 114, 115),
    "Strings": (15, 26, 86, 89, 104, 105, 112),
    "Reeds": (14, 24, 27, 86, 87, 90, 102, 106),
    "Percussion": (22, 29, 72, 74),
    "Full Organ": (14, 15, 20, 24, 25, 26, 29, 30, 86, 87, 90, 103, 104, 109, 111, 112, 114, 116),
    "Cancel": (),
}
REGISTERED = [tab[0] for arc in ARCS for group in arc for tab in group] + list(range(70, 78))


def shared_stops(processor):
    """The tabs of a Conn as they stand, kept with its processor for the screen and the hardware controls"""
    if not hasattr(processor, "open_grand_stops"):
        stops = {cc: 0 for cc in REGISTERED + [78, 79, 80, 81, RHYTHM, MODIFIER]}
        stops[TEMPO] = 47
        stops.update({cc: 127 for cc in REGISTRATIONS["Theatre"]})
        processor.open_grand_stops = stops
    return processor.open_grand_stops


def blend(a, b, t):
    """Colour between a (t=0) and b (t=1)"""
    a, b = (tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) for c in (a, b))
    return "#%02x%02x%02x" % tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def string_colours(rest):
    """Colour of a string for each 6-bit value: ringing along (0-31), then struck (32-63)"""
    along = [blend(rest, BLUE, max(0.0, (v - 12) / 19)) for v in range(32)]
    struck = [blend(rest, GOLD, min(1.0, 0.2 + v / 28)) for v in range(32)]
    return along + struck


COLOURS = (string_colours(COPPER), string_colours(STEEL))
GLOW = [BG] * 32 + [blend(BG, "#ffa030", max(0.0, (v - 14) / 34)) for v in range(32)]


class zynthian_widget_open_grand(zynthian_widget_base.zynthian_widget_base):

    def __init__(self, parent):
        super().__init__(parent)
        self.widget_canvas = tkinter.Canvas(self, highlightthickness=0, bd=0, relief='flat', bg=BG)
        self.widget_canvas.grid(sticky='news')
        self.ready = False
        self.forget()

        c = self.widget_canvas
        self.glows = [c.create_rectangle(0, 0, 0, 0, width=0, fill=BG) for _ in range(88)]
        self.strings = [c.create_rectangle(0, 0, 0, 0, width=0, fill=COLOURS[k >= WOUND][0]) for k in range(88)]
        self.felt = c.create_rectangle(0, 0, 0, 0, width=0, fill=FELT)
        self.black = [(k + 21) % 12 in BLACK for k in range(88)]
        self.keys = [None] * 88
        for black in (False, True):  # black keys on top
            for k in range(88):
                if self.black[k] == black:
                    self.keys[k] = c.create_rectangle(0, 0, 0, 0, width=0, fill=BLACK_KEY if black else WHITE_KEY)
        self.pedal_boxes = [c.create_rectangle(0, 0, 0, 0, width=0, fill=PEDAL) for _ in range(3)]
        self.pedal_fills = [c.create_rectangle(0, 0, 0, 0, width=0, fill=ACCENT) for _ in range(3)]
        self.pedal_names = [c.create_text(0, 0, anchor='n', fill=DIM_TEXT, text=t) for t in ("Soft", "Sost", "Sustain")]
        self.tabs = []
        for i in range(3):
            tag = f"tab{i}"
            self.tabs.append((c.create_rectangle(0, 0, 0, 0, width=0, fill=TAB, tags=tag),
                              c.create_rectangle(0, 0, 0, 0, width=0, fill=TAB, tags=tag),
                              c.create_text(0, 0, fill=DIM_TEXT, text=PAGES[i], tags=tag)))
        # The controls of the page, for the fullscreen option, which hides the knobs
        self.values = [c.create_text(0, 0, anchor='w', fill=DIM_TEXT, state='hidden') for _ in range(4)]
        self.piano_items = self.strings + self.glows + self.pedal_boxes + self.pedal_fills + self.pedal_names + [self.felt]

        self.conn = None  # which Conn, if any
        # shortcut: follows only controllers with a driver that uses shared_stops(), others need output ports from the plugin
        self.stops, self.lit = {}, {}
        self.stops_sent = False
        self.spots = []  # what can be touched: x0, y0, x1, y1, action
        c.bind('<ButtonPress-1>', self.on_press)

    def forget(self):
        """Forget what is drawn, so the next refresh draws everything"""
        self.drawn_strings = [None] * 88
        self.drawn_ports = {}
        self.drawn_keys = [None] * 88
        self.drawn_pedals = [None] * 3
        self.drawn_page = ''  # not None, which means no page
        self.drawn_values = [None] * 4

    # --- Layout ---------------------------------------------------------------------

    def on_size(self, event):
        before = self.width, self.height
        super().on_size(event)  # Zynthian 2601 and older do not return whether the size changed
        if (self.width, self.height) == before:
            return False
        self.layout()
        return True

    def layout(self):
        c, w, h = self.widget_canvas, self.width, self.height
        self.ready = w >= 100 and h >= 100
        if not self.ready:
            return
        c.delete("conn")
        self.spots = []
        self.lamps = {}
        for item in self.piano_items:
            c.itemconfigure(item, state='hidden' if self.conn else 'normal')
        family = zynthian_gui_config.font_family
        gap = max(2, h // 90)
        tab_h = max(24, min(46, int(h * 0.11)))
        small = -max(9, min(20, int(h * 0.034)))  # negative sizes are pixels

        for i, (box, line, text) in enumerate(self.tabs):
            x0 = gap + i * (w - gap) // 3
            x1 = (i + 1) * (w - gap) // 3
            c.coords(box, x0, gap, x1, gap + tab_h)
            c.coords(line, x0, gap + tab_h - 3, x1, gap + tab_h)
            c.coords(text, (x0 + x1) // 2, gap + tab_h // 2 - 1)
            c.itemconfigure(text, font=(family, -max(10, int(tab_h * 0.4))))
            self.spots.append((x0, 0, x1, gap + tab_h, lambda name=PAGES[i]: self.show_page(name)))

        top = tab_h + 2 * gap
        fullscreen = self.knobs_hidden() and not self.conn
        for i, item in enumerate(self.values):
            c.coords(item, gap + i * w // 4, top + gap + int(h * 0.04))
            c.itemconfigure(item, font=(family, small), state='normal' if fullscreen else 'hidden')
        if fullscreen:
            top += gap + int(h * 0.09)

        # Keyboard: 52 white keys across the width
        key_w = (w - 2 * gap) / 52
        key_h = int(h * (0.11 if self.conn else 0.205))
        key_y = h - gap - key_h
        line = 1 if key_w >= 4 else 0
        felt_h = max(3, h // 72)
        base = key_y - felt_h - 1
        c.coords(self.felt, gap, base, w - gap, base + felt_h)
        longest = base - top - gap
        white = 0
        for k in range(88):
            if self.black[k]:
                x = gap + white * key_w
                half = key_w * 0.33
                c.coords(self.keys[k], round(x - half), key_y, round(x + half), key_y + int(key_h * 0.63))
            else:
                x = gap + (white + 0.5) * key_w
                c.coords(self.keys[k], round(gap + white * key_w), key_y,
                         round(gap + (white + 1) * key_w) - line, h - gap)
                white += 1
            # Strings get shorter towards the treble, like in a grand
            y = base - int(longest * (0.16 + 0.84 * (1 - k / 87) ** 1.55))
            x = round(x)
            thick = 2 if k < WOUND or key_w > 11 else 1
            c.coords(self.strings[k], x - thick // 2, y, x - thick // 2 + thick, base)
            c.coords(self.glows[k], x - thick // 2 - 2, y, x - thick // 2 + thick + 2, base)

        # Pedals, in the free corner above the short strings
        box_w, step = max(8, int(h * 0.065)), int(max(h * 0.165, w * 0.09))
        self.pedal_top, self.pedal_h = top + 2 * gap, int(h * 0.13)
        self.pedal_x = []
        for i in range(3):
            x = w - gap - step * (3 - i) + step // 2
            self.pedal_x.append((x - box_w // 2, x + box_w // 2))
            c.coords(self.pedal_boxes[i], x - box_w // 2, self.pedal_top, x + box_w // 2, self.pedal_top + self.pedal_h)
            c.coords(self.pedal_names[i], x, self.pedal_top + self.pedal_h + gap)
            c.itemconfigure(self.pedal_names[i], font=(family, small))
        if self.conn:
            self.layout_conn(top, key_y - gap, gap)
        self.forget()

    def layout_conn(self, top, bottom, gap):
        """Stop tabs in two arcs, with rows of buttons below"""
        c, w = self.widget_canvas, self.width
        row_h = int((bottom - top) * 0.112)
        arcs_h = bottom - top - len(ROWS) * (row_h + gap)
        bend = arcs_h * 0.17  # how much lower the ends of an arc are
        tab_h = (arcs_h - bend) / 2 - gap
        half = w / 2 - gap
        radius = (half * half + bend * bend) / (2 * bend)
        widest = math.asin(half / radius)
        font = (SMALL_FONT, -max(8, int(w / 60)))
        missing = (CHIME,) if self.conn == CONN else ONLY_553
        for row, groups in enumerate(ARCS):
            groups = [[tab for tab in group if tab[0] not in missing] for group in groups]
            slots = sum(len(group) for group in groups) + 0.5 * (len(groups) - 1)
            tab_w = 2 * half / slots * 0.92
            slot = 0.5
            for group in groups:
                for cc, colour, text in group:
                    turn = (slot / slots * 2 - 1) * widest
                    x = w / 2 + radius * math.sin(turn)
                    y = top + row * (tab_h + gap) + radius * (1 - math.cos(turn))

                    def place(points):
                        return [v for a, b in points for v in (x + a * math.cos(turn) - b * math.sin(turn),
                                                               y + a * math.sin(turn) + b * math.cos(turn))]
                    r = tab_w / 2
                    curve = [(r * math.cos(a * math.pi / 8), tab_h - r + r * math.sin(a * math.pi / 8)) for a in range(9)]
                    c.create_polygon(place([(-r, 0), (r, 0)] + curve), fill=colour, tags="conn")
                    lamp = c.create_polygon(place([(-r, 0), (r, 0), (r, tab_h * 0.3), (-r, tab_h * 0.3)]), fill=colour, tags="conn")
                    ink = RED if cc in TREMOLOS else INK if colour in (CREAM, AMBER) else "#ffffff"
                    c.create_text(*place([(0, tab_h * 0.57)]), text=text, font=font, fill=ink, justify='center',
                                  angle=-math.degrees(turn), tags="conn")
                    self.lamps.setdefault(cc, []).append((lamp, None, colour, LAMP))
                    self.spots.append((x - r, y, x + r, y + tab_h, lambda cc=cc: self.press(cc, None)))
                    slot += 1
                slot += 0.5
        # The name plate, in the space under the arcs
        y = top + arcs_h - gap - bend * 0.3
        c.create_text(w / 2, y, text="C O N N", fill="#b9b3a5", font=(SMALL_FONT, -max(10, int(bend * 0.55))), tags="conn")
        self.spots.append((w / 2 - 50, y - bend / 2, w / 2 + 50, y + bend / 2, self.show_memory))
        for row, buttons in enumerate(ROWS):
            y = top + arcs_h + row * (row_h + gap)
            step = (w - gap) / len(buttons)
            for i, (cc, value, text) in enumerate(buttons):
                x0, x1 = gap + i * step, (i + 1) * step
                box = c.create_rectangle(x0, y, x1, y + row_h, width=0, fill=CREAM, tags="conn")
                c.create_text((x0 + x1) / 2, y + row_h / 2, text=text, font=font, fill=INK, justify='center', tags="conn")
                self.lamps.setdefault(cc, []).append((box, value, CREAM, LIT))
                self.spots.append((x0, y, x1, y + row_h, lambda cc=cc, value=value: self.press(cc, value)))
        for cc in self.stops:
            self.light(cc)

    def show_memory(self):
        c, w, h = self.widget_canvas, self.width, self.height
        c.create_rectangle(0, 0, w, h, width=0, fill="#14110d", tags=("conn", "memory"))
        for y, size, colour, text in ((0.34, 0.045, "#f1e6d0", "In loving memory"), (0.46, 0.075, "#ffd9a0", "Lee and June Winterringer"),
                                      (0.58, 0.045, "#f1e6d0", "From your grandson")):
            c.create_text(w / 2, h * y, text=text, fill=colour, font=("DejaVu Serif", -int(h * size)), tags=("conn", "memory"))

    def knobs_hidden(self):
        return not getattr(self.zyngui_control, "sidebar_shown", True)

    # --- Drawing --------------------------------------------------------------------

    def set_processor(self, processor):
        super().set_processor(processor)
        self.forget()

    def get_pages(self):
        pages = self.processor.get_ctrl_screens()
        return pages if isinstance(pages, dict) else {}

    def current_page(self):
        """Name of the page that the knobs drive, or None"""
        names = list(self.get_pages())
        # Older versions count headings and other processors in current_screen_index, so prefer the title
        ctrl = self.zyngui_control
        if getattr(ctrl, "screen_processor", None) is self.processor and getattr(ctrl, "screen_title", None) in names:
            return ctrl.screen_title
        index = getattr(self.processor, "current_screen_index", 0)
        return names[index] if isinstance(index, int) and 0 <= index < len(names) else None

    def port(self, symbol):
        """New value of an output port, or None if it is what is already drawn"""
        try:
            value = int(self.monitors[symbol])
        except (KeyError, TypeError, ValueError):
            return None
        if self.drawn_ports.get(symbol) == value:
            return None
        self.drawn_ports[symbol] = value
        return value

    def refresh_gui(self):
        if not self.ready or self.processor is None:
            return
        instrument = self.processor.controllers_dict.get("instrument")
        conn = int(instrument.value) if instrument is not None else None
        if conn not in CONNS:
            conn = None
        self.stops = shared_stops(self.processor)
        if conn != self.conn:
            if self.conn and self.stops[RHYTHM]:  # the plugin stops it when the instrument changes
                self.stops[RHYTHM] = 0
            self.conn = conn
            self.layout()
        if conn and not self.stops_sent:  # so the organ sounds as the tabs show
            self.stops_sent = True
            for cc in self.stops:
                self.send(cc)
        if conn and self.lit != self.stops:  # changed from the hardware
            for cc in self.stops:
                if self.lit.get(cc) != self.stops[cc]:
                    self.light(cc)
        c = self.widget_canvas
        for port, symbol in enumerate(STRINGS):
            bits = self.port(symbol)
            if bits is None:
                continue
            for k in range(port * 4, port * 4 + 4):
                value = bits & 63
                bits >>= 6
                old = self.drawn_strings[k]
                if value != old:
                    self.drawn_strings[k] = value
                    colours = COLOURS[k >= WOUND]
                    if old is None or colours[value] != colours[old]:
                        c.itemconfigure(self.strings[k], fill=colours[value])
                    if old is None or GLOW[value] != GLOW[old]:
                        c.itemconfigure(self.glows[k], fill=GLOW[value])
        for port, symbol in enumerate(KEYS):
            bits = self.port(symbol)
            if bits is None:
                continue
            for k in range(port * 22, port * 22 + 22):
                held = bits & 1
                bits >>= 1
                if held != self.drawn_keys[k]:
                    self.drawn_keys[k] = held
                    c.itemconfigure(self.keys[k], fill=PRESSED if held else BLACK_KEY if self.black[k] else WHITE_KEY)
        bits = self.port("pedals")
        if bits is not None:
            for i, shift in enumerate((14, 7, 0)):  # drawn as on a piano: soft, sostenuto, sustain
                value = bits >> shift & 127
                if value != self.drawn_pedals[i]:
                    self.drawn_pedals[i] = value
                    x0, x1 = self.pedal_x[i]
                    c.coords(self.pedal_fills[i], x0, self.pedal_top, x1, self.pedal_top + self.pedal_h * value // 127)
                    c.itemconfigure(self.pedal_fills[i], fill=ACCENT if value else PEDAL)
                    c.itemconfigure(self.pedal_names[i], fill=ACCENT if value else DIM_TEXT)
        self.refresh_page()

    def refresh_page(self):
        c = self.widget_canvas
        page = self.current_page()
        if page != self.drawn_page:
            self.drawn_page = page
            self.drawn_values = [None] * 4
            for name, (box, line, text) in zip(PAGES, self.tabs):
                on = name == page
                c.itemconfigure(box, fill=zynthian_gui_config.color_panel_bg if on else TAB)
                c.itemconfigure(line, fill=ACCENT if on else TAB)
                c.itemconfigure(text, fill=zynthian_gui_config.color_panel_tx if on else DIM_TEXT)
        if self.conn or not self.knobs_hidden():
            return
        controls = self.get_pages().get(page, [])
        for i in range(4):
            text = ""
            if i < len(controls):
                zctrl = controls[i]
                label = zctrl.get_value2label() if zctrl.labels else f"{zctrl.value:.4g}"
                text = f"{zctrl.name}\n{label}"
            if text != self.drawn_values[i]:
                self.drawn_values[i] = text
                c.itemconfigure(self.values[i], text=text)

    # --- Touch ----------------------------------------------------------------------

    def on_press(self, event):
        if self.widget_canvas.find_withtag("memory"):
            self.widget_canvas.delete("memory")
            return
        for x0, y0, x1, y1, action in self.spots:
            if x0 <= event.x < x1 and y0 <= event.y < y1:
                action()
                return

    def send(self, cc):
        lib_zyncore.ui_send_ccontrol_change(self.processor.midi_chan or 0, cc, self.stops[cc])

    def light(self, cc):
        self.lit[cc] = self.stops[cc]
        for item, value, off, on in self.lamps.get(cc, ()):
            lit = cc != TEMPO and (self.stops[cc] > 63 if value is None else self.stops[cc] == value)
            self.widget_canvas.itemconfigure(item, fill=on if lit else off)

    def press(self, cc, value):
        if cc == "registration":
            changed = REGISTERED
            self.stops.update({stop: 127 if stop in REGISTRATIONS[value] else 0 for stop in REGISTERED})
        else:
            changed = [cc]
            now = self.stops[cc]
            if cc == TEMPO:
                self.stops[cc] = max(0, min(127, now + value))
            elif value is None:
                self.stops[cc] = 0 if now else 127
            else:  # pressing the chosen one again goes back to the first
                self.stops[cc] = 0 if now == value else value
        for stop in changed:
            self.send(stop)
            self.light(stop)

    def show_page(self, name):
        """Select a control page of this processor, so the knobs drive it"""
        names = list(self.get_pages())
        if name not in names:
            return
        index = names.index(name)
        ctrl = self.zyngui_control
        for i, data in enumerate(ctrl.list_data):
            if len(data) >= 5 and data[1] is not None and data[1] >= 0 \
                    and data[3] is self.processor and data[4] == index:
                ctrl.select(i)
                return
