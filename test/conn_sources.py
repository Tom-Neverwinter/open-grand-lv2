"""Repeats the sums in docs/conn-sources.md and compares them with src/organ.h: python test/conn_sources.py"""
import math
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
code = (root / "src/organ.h").read_text(encoding="utf-8")
page = (root / "docs/conn-sources.md").read_text(encoding="utf-8")


def constant(pattern):
    found = re.findall(pattern, code)
    assert len(found) == 1, (pattern, found)
    return float(found[0])


def beside(a, b):
    return a * b / (a + b)


def near(name, manual, ours, within=.02):
    assert abs(ours / manual - 1) <= within, (name, manual, ours)
    print(f"ok  {name}: manual {manual:.4g}, code {ours:.4g}")


# Time constants, R x C in seconds. Fig. 7 p. 8, parts list p. 61
near("tibia attack", 18e3 * .68e-6, constant(r"\bopen = follow\(([\d.]+)f\)"))
near("tibia release", 100e3 * .68e-6, constant(r"\bclose = follow\(([\d.]+)f\)"))
near("tibia sustain", 2.23e6 * .68e-6, constant(r"linger = follow\(([\d.]+)f\)"))
near("pedal attack", 47e3 * .56e-6, constant(r"footOpen = follow\(([\d.]+)f\)"))

# Decay resistances in megohms, p. 16
long = beside(9.1, 1.5 + .036)
near("piano", long, constant(r"on\[PIANO_TAB\] \? ([\d.]+)f"))
near("guitar", beside(long, 1.5 + .51), constant(r"on\[HARPSICHORD_TAB\] \? ([\d.]+)f"))
near("harp", beside(long, beside(.75, 1.5) + .51), constant(r"on\[HARPSICHORD_TAB\] \? [\d.]+f : ([\d.]+)f"))
near("tremolo", 6.4, constant(r"light && heavy \? ([\d.]+)f : 5\.2f"), 0)

# Relative Voice Level Chart, p. 23B, typed from the page and not from the code
chart = {
    "trumpet": [-9, -8, -5, -3, -1, 0, 0, -1, -4, -5], "horn diapason": [2, 0, 1, -1, -2, -6, -8, -11, -15, -17],
    "viole": [-7, -8, -6, -7, -6, -8, -8, -10, -12, -12], "soft string": [-11, -13, -11, -12, -11, -13, -13, -15, -17, -18],
    "vox": [-22, -20, -17, -16, -11, -13, -10, -12, -18, -13],
    "tuba": [-2, -1, .5, 2, 3, 1, 0, -4], "diapason": [2, -1, 1, -1, -2, -5, -7, -11],
    "cello": [-10, -12, -10, -11, -11, -13, -14, -17], "french horn": [-10, -6, -4, -2, -3, -11, -16, -22],
    "banjo": [-17, -14, -11, -10, -8, -6, -4], "mandolin": [1, -.5, -2, -4, -8, -10], "piano": [11, 10, 11, 10, 9, 7, 5],
    "guitar": [-5, -3, 1, 3, 5, 7, 9], "harpsichord": [8, 7, 7, 5, 3, 2, 2], "string harp": [4, 3, 3, 2, 1, 1],
    "tibia, still": [0, 2, 5, 0, -3, -9, -16, -23, -29], "tibia, leslie": [-17, -8, 0, 2, 4, 3, 1, 0, -.1, -3, -2, -10],
}
table = code.split("levels[VOICES + 2][12] = {")[1].split("};")[0]
rows = [[float(v.strip().rstrip("f")) for v in row.split(",") if v.strip() not in ("", "X")] for row in re.findall(r"\{([^{}]*)\}", table)]
order = ["pedal tuba", "pedal diapason", "string bass", "trumpet", "clarinet", "horn diapason", "viole", "soft string", "vox", "vox high", "kinura",
         "tuba", "diapason", "cello", "french horn", "banjo", "mandolin", "piano", "guitar", "harpsichord", "string harp", "tibia, still", "tibia, leslie"]
assert len(rows) == len(order), len(rows)
ours = dict(zip(order, rows))
for name, manual in chart.items():
    skip = 2 if order.index(name) in range(15, 21) else 0  # percussion starts at F3
    got = ours[name][skip:skip + len(manual)]
    assert len(got) == len(manual) and all(abs(a - b) <= .11 for a, b in zip(got, manual)), (name, got, manual)
print(f"ok  {len(chart)} rows of the level chart, {sum(map(len, chart.values()))} readings")
assert ours["pedal tuba"] == [2, 5, 9]
assert ours["pedal diapason"] == [round(10 * math.log10(10 ** (a / 10) + 10 ** (b / 10))) for a, b in ((11, 8), (13, 10), (14, 10))]
print("ok  pedal levels")

# Every page that the code cites is on the sources page
for cited in sorted(set(re.findall(r"\[p\. (\d[^\]]*)\]", code))):
    first = re.split("[-,]", cited)[0]
    assert re.search(rf"pp?\. (\d+[AB]?[–,] ?)?{first}\b", page), f"p. {cited} is not in docs/conn-sources.md"
assert not re.search(r"\[[ABC]\d\d", code)
print("ok  all cited pages are listed")
