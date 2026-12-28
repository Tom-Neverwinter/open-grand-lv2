"""Package the offline instruments from a compiled engine and local sources.

python web/package_page.py out.html writes the page for the plugin's window, which has no engine in it.
"""
from pathlib import Path
import base64
import sys

root = Path(__file__).resolve().parents[1]

def fill(wasm, params):
    web = root / "web"
    page = (web / "index.html").read_text(encoding="utf-8")
    for name, data in (("WASM", wasm), ("PARAMS", params),
                       ("DECK", (web / "Deck-the-Halls.mid").read_bytes()),
                       ("CAROL", (web / "Good-King-Wenceslas.mid").read_bytes()),
                       ("VOLTAGE", (web / "Voltage-After-Midnight.mid").read_bytes()),
                       ("JOPLIN", (web / "entertainer.mid").read_bytes()),
                       ("MOZART", (web / "mozart-k545-1.mid").read_bytes())):
        assert page.count(f"%{name}%") == 1
        page = page.replace(f"%{name}%", base64.b64encode(data).decode())
    for key, file in (("MIDI_LICENSE","tonejs-midi-LICENSE.md"), ("MIDI_JS","tonejs-midi-2.0.28.js"), ("SCORE_JS","score.js"),
                      ("FACES_CSS","faces.css"), ("PSR_JS","psr.js"), ("FACES_JS","faces.js")):
        assert page.count(f"%{key}%") == 1
        page = page.replace(f"%{key}%", (web / file).read_text(encoding="utf-8"))
    return page

def package(wasm):
    page = fill(wasm, (root / "src/lune.bin").read_bytes())
    (root / "demo").mkdir(exist_ok=True)
    for filename in ("open-grand.html", "Conn-553.html"):
        out = root / "demo" / filename
        out.write_text(page, encoding="utf-8")
        print(f"{out} ({out.stat().st_size / 1e6:.1f} MB)")

if __name__ == "__main__":
    Path(sys.argv[1]).write_text(fill(b"", b""), encoding="utf-8")
