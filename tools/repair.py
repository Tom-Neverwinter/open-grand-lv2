#!/usr/bin/env python3
"""Repair single uneven keys: vendor/.../lune.bin -> src/lune.bin, and their rows in src/envelope.h.

In the fitted piano a few keys do not match their neighbours. On some, the vibrations
that make up the fundamental cancel at the strike, so the note swells instead of being
struck. DONOR replaces those with a healthy neighbour, moved to the right pitch. Then
overtone balance and ringing time of every key in KEYS are brought to what the keys
around it have. All other keys stay byte for byte the same, and loudness is kept.

Needs numpy. Run it again after changing KEYS or DONOR.
"""
import re
from multiprocessing import get_context
from pathlib import Path
import numpy as np

root = Path(__file__).resolve().parents[1]
KEYS = (49, 54, 57, 61, 62, 63, 77, 78, 79)
DONOR = {49: 50, 54: 55, 57: 56, 61: 60, 63: 65, 78: 79}

raw = np.fromfile(root / "vendor/open_grand/src/audio/lune.bin", "f4")
HEAD = 88 * 128
curve = raw[:HEAD].reshape(88, 128)
index = raw.view("i4")[HEAD:HEAD + 2200].reshape(5, 88, 5)
modes = raw[HEAD + 2200:].reshape(-1, 6)  # frequency, decay rate, left x y, right x y
WINDOWS = ((.03, .35), (.5, .9), (1.2, 1.8))  # seconds


def db(x):
    return 10 * np.log10(np.maximum(x, 1e-20))


def strike(k, j):
    first, n = index[j, k - 21, :2]
    return modes[first:first + n].astype(float).copy()


def partials(m, k):
    """Which partial each mode belongs to, and the power of each partial in each window."""
    f0 = curve[k - 21, 0]
    n = np.arange(1, 41)
    B = np.exp(.0926 * (k - 20) - 13.64) + np.exp(-.0847 * (k - 20) - 5.82)
    r = n * np.sqrt((1 + B * n * n) / (1 + B)) * f0
    g = np.abs(m[:, 0][:, None] - r[None]).argmin(1)
    g[np.abs(m[:, 0] - r[g]) > .5 * f0] = -1
    P = np.zeros((3, 40))
    for j in set(g) - {-1}:
        s = g == j
        for i, (a, b) in enumerate(WINDOWS):
            t = np.arange(a, b, .004)
            z = np.exp(np.outer(-m[s, 1] + 2j * np.pi * (m[s, 0] - r[j]), t))
            P[i, j] = sum((np.abs((m[s, c] - 1j * m[s, c + 1]) @ z) ** 2).mean() / 2 for c in (2, 4))
    return g, P


def loudness(m):
    """K-weighted energy from 12 to 280 ms."""
    f = m[:, 0]
    w = (f / 38) ** 4 / (1 + (f / 38) ** 4) * 10 ** (.4 * (f / 1500) ** 2 / (1 + (f / 1500) ** 2))
    b = (f / 40).astype(int)
    t = np.arange(.012, .28, .004)
    e = 0
    for u in np.unique(b):
        s = b == u
        z = np.exp(np.outer(-m[s, 1] + 2j * np.pi * (f[s] - f[s].mean()), t))
        e += w[s].mean() * sum((np.abs((m[s, c] - 1j * m[s, c + 1]) @ z) ** 2).mean() / 2 for c in (2, 4))
    return e


def repaired(k, j):
    m = strike(k, j)
    n, level = len(m), loudness(m)
    if k in DONOR:
        d = DONOR[k]
        ratio = curve[k - 21, 0] / curve[d - 21, 0]
        m = strike(d, j)
        s = m[:, 0] > .6 * curve[d - 21, 0]
        m[s, 0] *= ratio
        m[s, 1] *= ratio ** .5
        if len(m) > n:
            m = m[np.argsort(-(m[:, 2:] ** 2).sum(1) * (1 / (m[:, 1] + 1) + .02))[:n]]
        m[:, 2:] *= np.sqrt(level / loudness(m))
    near = sorted((x for x in range(k - 5, k + 6) if x not in KEYS and 21 <= x <= 108), key=lambda x: abs(x - k))[:6]
    wanted = [db(partials(strike(x, j), x)[1]) for x in near]
    wanted = np.median([q - db((10 ** (q[0] / 10)).sum()) for q in wanted], 0)
    for turn in range(5):
        g, P = partials(m, k)
        now = db(P) - db(P[0].sum())
        for p in range(20):
            s = g == p
            if not s.any() or wanted[0, p] < -55 or now[0, p] < -90:
                continue
            ring = s & (m[:, 1] < 25)
            if turn < 3 and ring.any() and p < 6:
                x = np.mean([np.clip(((now[0, p] - now[i, p]) - (wanted[0, p] - wanted[i, p])) / (8.686 * dt), -5, 5)
                             for i, dt in ((1, .51), (2, 1.31)) if wanted[i, p] > -75] or [0])
                if abs(x) > .5:
                    m[ring, 1] = np.clip(m[ring, 1] - .7 * x, np.maximum(.3 * m[ring, 1], .25), m[ring, 1] + 5)
            step = wanted[0, p] - now[0, p]
            step = np.sign(step) * max(abs(step) - 1.5, 0)
            m[s, 2:] *= 10 ** (np.clip(step, -6, 6) * .6 / 20)
    m[:, 2:] *= np.sqrt(level / loudness(m))
    m = m[np.argsort(m[:, 1], kind="stable")]
    if len(m) < n:
        m = np.concatenate([m, np.tile([1000, 900, 0, 0, 0, 0], (n - len(m), 1))])
        m = m[np.argsort(m[:, 1], kind="stable")]
    assert len(m) == n and np.isfinite(m).all()
    return m


def patch(text, name, shape, digits, rows, spectrum):
    """Replace the rows of some keys in one table of envelope.h."""
    start = text.index("=", text.index(name)) + 1
    end = text.index(";", start)
    table = np.array([float(x[:-1]) for x in re.findall(r"-?\d+\.\d+f", text[start:end])]).reshape(shape)
    for at, row in rows:
        table[at] = row
    return text[:start] + spectrum.c_array(table, digits) + text[end:]


if __name__ == "__main__":
    out = raw.copy()
    for k in KEYS:
        for j in range(5):
            first, n = index[j, k - 21, :2]
            out[HEAD + 2200:].reshape(-1, 6)[first:first + n] = repaired(k, j)
    out.tofile(root / "src/lune.bin")

    import spectrum  # reads the file just written
    with get_context("fork").Pool(4) as pool:
        results = pool.map(spectrum.key, [(k - 21, limit) for limit in (144, 256, 512) for k in KEYS], 1)
    header = root / "src/envelope.h"
    text = header.read_text()
    shares = [((tier, k - 21), results[tier * len(KEYS) + i][0]) for tier in range(3) for i, k in enumerate(KEYS)]
    phases = [(k - 21, results[2 * len(KEYS) + i][1]) for i, k in enumerate(KEYS)]
    text = patch(text, "envelope[3]", (3, 88, 5, spectrum.BANDS), 1, shares, spectrum)
    text = patch(text, "agreement[88]", (88, 4, spectrum.BANDS), 2, phases, spectrum)
    header.write_text(text)
