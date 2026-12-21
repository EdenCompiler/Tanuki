#!/usr/bin/env python3
"""Reuse the stock, verified R9 native runtime and compiled game data.

Rebuilds a standalone unsigned APK with the R21 Lisp policy. Sign and verify
the result with Android apksigner before installing. The game remains Lisp.
"""
from pathlib import Path
import struct
import sys
import zipfile

root = Path(__file__).resolve().parent.parent
src, dst = map(Path, sys.argv[1:3])

def manifest_r21(data):
    for old, new in [
        ("org.leaf.tanuki.compat", "org.leaf.tanuki.r13app"),
        ("Tanuki - Compatibility", "Tanuki - Mobile Engine"),
        ("0.9-mobile-alpha", "2.1-mobile-alpha"),
    ]:
        old, new = old.encode("utf-16le"), new.encode("utf-16le")
        assert len(old) == len(new) and data.count(old) == 1
        data = data.replace(old, new)
    # Update typed Android versionCode, keeping the string pool unchanged.
    data = bytearray(data)
    pos, resource_ids, replaced = 8, (), False
    while pos + 8 <= len(data):
        kind, header, size = struct.unpack_from("<HHI", data, pos)
        assert size >= header >= 8
        if kind == 0x180:
            resource_ids = struct.unpack_from("<" + "I" * ((size - 8) // 4), data, pos + 8)
        elif kind == 0x102:
            start, stride, count = struct.unpack_from("<HHH", data, pos + 24)
            for n in range(count):
                at = pos + 16 + start + n * stride
                _, name, _, _, _, form, old = struct.unpack_from("<IIIHBBI", data, at)
                if name < len(resource_ids) and resource_ids[name] == 0x0101021B:
                    assert form == 0x10 and old == 9
                    struct.pack_into("<I", data, at + 16, 21)
                    replaced = True
        pos += size
    assert replaced
    return data

with zipfile.ZipFile(src) as old, zipfile.ZipFile(dst, "w") as new:
    for item in old.infolist():
        if item.filename.startswith("META-INF/"):
            continue
        data = old.read(item)
        if item.filename == "assets/startup.lisp":
            data = (root / "mobile/fast-start.lisp").read_bytes()
        elif item.filename == "assets/compiled.bundle":
            names = ("low-memory.lisp", "performance-r14.lisp", "performance-r15.lisp", "performance-r16.lisp", "streaming.lisp", "fast-shaders.lisp",
                     "geometry-budget.lisp", "simulation-budget.lisp", "frame-meter.lisp", "parallel-runtime.lisp",
                     "responsive-loop.lisp", "ui-cache.lisp", "packed-submit.lisp", "passive-render.lisp", "renderer-budget.lisp", "performance-r13.lisp", "load-native-r12.lisp", "native-r12-symbols.sexp")
            magic, count = struct.unpack_from("<II", data)
            assert magic == 0x3142464C
            extra = bytearray()
            for filename in names:
                patch = (root / "mobile" / filename).read_bytes()
                name = filename.encode("ascii")
                extra += struct.pack("<II", len(name), len(patch)) + name + patch
            data = struct.pack("<II", magic, count + len(names)) + data[8:] + extra
        elif item.filename == "AndroidManifest.xml":
            data = manifest_r21(data)
        new.writestr(item, data)
    library = root / "dist/android/lib/arm64-v8a/libleaf_r12.so"
    assert library.is_file(), "Build the R12 ARM64 AOT library first"
    new.write(library, "lib/arm64-v8a/libleaf_r12.so", compress_type=zipfile.ZIP_DEFLATED)
