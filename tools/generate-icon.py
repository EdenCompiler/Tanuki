#!/usr/bin/env python3
"""Regenerate Tanuki's launcher icons from the editable, code-authored SVG."""
from pathlib import Path
import subprocess
from PIL import Image

root = Path(__file__).resolve().parent.parent
svg = root / "assets/tanuki-icon.svg"
png = root / "assets/tanuki-icon.png"
subprocess.run(["inkscape", str(svg), "--export-type=png", f"--export-filename={png}",
                "--export-width=512", "--export-height=512"], check=True)
im = Image.open(png).convert("RGBA")
(root / "assets/tanuki-icon.rgba").write_bytes(im.resize((64,64), Image.Resampling.LANCZOS).tobytes())
im.save(root / "assets/tanuki-icon.ico",
        sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
for density, size in [("mdpi",48),("hdpi",72),("xhdpi",96),("xxhdpi",144),("xxxhdpi",192)]:
    out = root / "mobile/res" / f"mipmap-{density}"
    out.mkdir(parents=True, exist_ok=True)
    im.resize((size, size), Image.Resampling.LANCZOS).save(out / "tanuki_icon.png")
# Keep the face inside the adaptive mask's protected central area.
foreground = Image.new("RGBA", (432,432), (0,0,0,0))
foreground.alpha_composite(im.resize((296,296), Image.Resampling.LANCZOS), (68,68))
foreground.save(root / "mobile/res/drawable-nodpi/tanuki_icon_foreground.png")
