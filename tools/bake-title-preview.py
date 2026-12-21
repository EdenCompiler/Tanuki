#!/usr/bin/env python3
"""Convert the actual 720px game-rendered title image to GLES RGBA rows."""
from pathlib import Path
from PIL import Image
root = Path(__file__).resolve().parent.parent
im = Image.open(root / "assets/title-preview.png").convert("RGBA")
if im.size != (720, 720):
    raise SystemExit("Title preview must be 720x720.")
(root / "assets/title-preview.rgba").write_bytes(
    im.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes())
