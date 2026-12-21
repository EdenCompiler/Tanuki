#!/usr/bin/env python3
"""Reuse the stock, verified R9 native runtime and compiled game data.

Rebuilds a standalone unsigned APK with the R26 Lisp policy. Sign and verify
the result with Android apksigner before installing. The game remains Lisp.
"""
from pathlib import Path
import struct
import sys
import zipfile
import argparse

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("base_apk", type=Path)
parser.add_argument("output_apk", type=Path)
parser.add_argument("--resource-apk", type=Path, help="AAPT2-linked manifest/resource package (required when launcher icon is declared)")
args = parser.parse_args()
src, dst = args.base_apk, args.output_apk
if args.resource_apk is None and 'android:icon' in (root / "mobile/AndroidManifest.xml").read_text():
    parser.error("The manifest declares an icon. Compile/link mobile/res with AAPT2 and pass --resource-apk.")

def manifest_r26(data):
    for old, new in [
        ("org.leaf.tanuki.compat", "org.leaf.tanuki.r13app"),
        ("Tanuki - Compatibility", "Tanuki - Mobile Engine"),
        ("0.9-mobile-alpha", "2.6-mobile-alpha"),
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
                    struct.pack_into("<I", data, at + 16, 26)
                    replaced = True
        pos += size
    assert replaced
    return data

with zipfile.ZipFile(src) as old, zipfile.ZipFile(dst, "w") as new:
    for item in old.infolist():
        if item.filename.startswith("META-INF/"):
            continue
        if args.resource_apk and (item.filename in ("AndroidManifest.xml", "resources.arsc") or item.filename.startswith("res/")):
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
            names += ("portable-mods.lisp", "mod-import.lisp", "mods-ui.lisp", "title-preview.lisp", "title-preview.rgba")
            for filename in names:
                patch = (root / ("tanuki/modding/portable.lisp" if filename == "portable-mods.lisp" else "assets/title-preview.rgba" if filename == "title-preview.rgba" else "mobile/" + filename)).read_bytes()
                name = filename.encode("ascii")
                extra += struct.pack("<II", len(name), len(patch)) + name + patch
            data = struct.pack("<II", magic, count + len(names)) + data[8:] + extra
        elif item.filename == "AndroidManifest.xml":
            data = manifest_r26(data)
        new.writestr(item, data)
    if args.resource_apk:
        with zipfile.ZipFile(args.resource_apk) as resources:
            assert "AndroidManifest.xml" in resources.namelist() and "resources.arsc" in resources.namelist()
            for item in resources.infolist():
                if item.filename in ("AndroidManifest.xml", "resources.arsc") or item.filename.startswith("res/"):
                    new.writestr(item, resources.read(item))
    library = root / "dist/android/lib/arm64-v8a/libleaf_r12.so"
    assert library.is_file(), "Build the R12 ARM64 AOT library first"
    new.write(library, "lib/arm64-v8a/libleaf_r12.so", compress_type=zipfile.ZIP_DEFLATED)
