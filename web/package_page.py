"""Package the offline instruments from a compiled engine and local sources."""
from pathlib import Path
import base64

root = Path(__file__).resolve().parents[1]

def package(wasm):
    web = root / "web"
    page = (web / "index.html").read_text(encoding="utf-8")
    for name, data in (("WASM", wasm), ("PARAMS", (root / "vendor/open_grand/src/audio/lune.bin").read_bytes()),
                       ("DECK", (web / "Deck-the-Halls.mid").read_bytes()),
                       ("CAROL", (web / "Good-King-Wenceslas.mid").read_bytes()),
                       ("VOLTAGE", (web / "Voltage-After-Midnight.mid").read_bytes()),
                       ("JOPLIN", (web / "entertainer.mid").read_bytes())):
        assert page.count(f"%{name}%") == 1
        page = page.replace(f"%{name}%", base64.b64encode(data).decode())
    for key, file in (("MIDI_LICENSE","tonejs-midi-LICENSE.md"), ("MIDI_JS","tonejs-midi-2.0.28.js"), ("SCORE_JS","score.js")):
        assert page.count(f"%{key}%") == 1
        page = page.replace(f"%{key}%", (web / file).read_text(encoding="utf-8"))
    (root / "demo").mkdir(exist_ok=True)
    for filename in ("open-grand.html", "Conn-553.html"):
        out = root / "demo" / filename
        out.write_text(page, encoding="utf-8")
        print(f"{out} ({out.stat().st_size / 1e6:.1f} MB)")
