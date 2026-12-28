"""Put the plugin, the app, the web page and their source in one zip for the family.

Run plugin/build.cmd and web/build.py first. Writes demo/Open Grand Family.zip.
"""
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
built = root / "build-plugin/OpenGrandFamily_artefacts/Release"
out = root / "demo/Open Grand Family.zip"
source = out.with_name("source.zip")

with zipfile.ZipFile(source, "w", zipfile.ZIP_DEFLATED) as z:
    for name in ("README.md", "LICENSE", "CMakeLists.txt", "plugin", "src", "test", "tools", "vendor", "web"):
        path = root / name
        for file in sorted(path.rglob("*")) if path.is_dir() else [path]:
            if file.is_file() and "__pycache__" not in file.parts:
                z.write(file, file.relative_to(root))
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for file, name in ((root / "plugin/READ ME FIRST.txt", "READ ME FIRST.txt"),
                       (root / "demo/open-grand.html", "Open Grand.html"),
                       (built / "Standalone/Open Grand Family.exe", "Open Grand Family.exe"),
                       # The file inside the VST3 folder also works by itself, and is easier to install.
                       (built / "VST3/Open Grand Family.vst3/Contents/x86_64-win/Open Grand Family.vst3", "Open Grand Family.vst3"),
                       (root / "LICENSE", "LICENSE.txt"), (root / "vendor/open_grand/NOTICE.txt", "NOTICE.txt"),
                       (root / "plugin/AGPL-3.0.txt", "AGPL-3.0.txt"), (source, "source.zip")):
        z.write(file, f"Open Grand Family/{name}")
source.unlink()
print(f"{out} ({out.stat().st_size / 1e6:.1f} MB)")
