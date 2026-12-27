#!/usr/bin/env python3
"""Build demo/open-grand.html: the plugin as WebAssembly in one page that opens from disk.

Needs "pip install ziglang" for the compiler, and the LV2 headers:
    python web/build.py /path/to/lv2/include
"""
import base64
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
if len(sys.argv) != 2:
    sys.exit(__doc__)
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run([sys.executable, "-B", str(root / "tools/gen.py"), f"{tmp}/Lune.inc"], check=True)
    subprocess.run([sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor",
                    "-mcpu=generic+simd128", "-O3", "-std=c++20", "-fignore-exceptions", "-s",
                    f"-I{root / 'src'}", f"-I{tmp}", f"-I{sys.argv[1]}",
                    str(root / "web/wasm.cpp"), "-o", f"{tmp}/plugin.wasm"], check=True)
    wasm = Path(tmp, "plugin.wasm").read_bytes()
page = (root / "web/index.html").read_text(encoding="utf-8")
for name, data in (("WASM", wasm), ("PARAMS", (root / "vendor/open_grand/src/audio/lune.bin").read_bytes())):
    assert page.count(f"%{name}%") == 1
    page = page.replace(f"%{name}%", base64.b64encode(data).decode())
out = root / "demo/open-grand.html"
out.parent.mkdir(exist_ok=True)
out.write_text(page, encoding="utf-8")
print(f"{out} ({out.stat().st_size / 1e6:.1f} MB)")
