"""
PlatformIO pre-build script.
Reads data/index.html, gzip-compresses it, and writes include/web_ui.h.
The header is auto-generated — do not edit it manually.
"""

Import("env")  # noqa: F821 – injected by PlatformIO

import gzip
import os
import sys

project_dir = env.subst("$PROJECT_DIR")  # noqa: F821
src = os.path.join(project_dir, "data", "index.html")
dst = os.path.join(project_dir, "include", "web_ui.h")


def generate():
    if not os.path.exists(src):
        sys.stderr.write(f"[generate_web_ui] ERROR: {src} not found\n")
        env.Exit(1)  # noqa: F821

    with open(src, "rb") as f:
        raw = f.read()

    compressed = gzip.compress(raw, compresslevel=9)

    hex_bytes = [f"0x{b:02x}" for b in compressed]
    rows = ["    " + ", ".join(hex_bytes[i : i + 16])
            for i in range(0, len(hex_bytes), 16)]

    with open(dst, "w") as f:
        f.write("// Auto-generated from data/index.html — do not edit manually.\n")
        f.write("// Re-generated on every build via tools/generate_web_ui.py\n")
        f.write("#pragma once\n\n")
        f.write("#include <Arduino.h>\n\n")
        f.write(f"// Original: {len(raw)} bytes  |  gzip: {len(compressed)} bytes\n")
        f.write("static const uint8_t INDEX_HTML_GZ[] PROGMEM = {\n")
        f.write(",\n".join(rows))
        f.write("\n};\n\n")
        f.write(f"static const size_t INDEX_HTML_GZ_LEN = {len(compressed)};\n")

    print(f"[generate_web_ui] {src} → {dst} "
          f"({len(raw)} B → {len(compressed)} B gzip)")


generate()
