#!/usr/bin/env python3
"""Package an existing Tanuki mod folder for Android or desktop transport."""
import argparse
import pathlib
import re
import struct
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("folder", type=pathlib.Path)
p.add_argument("-o", "--output", type=pathlib.Path)
a = p.parse_args()
folder = a.folder.resolve()
ident = folder.name
if not re.fullmatch(r"[a-z0-9_-]{1,64}", ident):
    p.error("mod folder name must use lowercase ASCII letters, digits, - or _")
files = sorted(x for x in folder.rglob("*") if x.is_file() and
               (x.suffix == ".lisp" or x.relative_to(folder).as_posix() in {"manifest.sexp", "LICENSE", "README.md"}))
if not 1 <= len(files) <= 35 or not {"mod.lisp", "manifest.sexp"} & {x.relative_to(folder).as_posix() for x in files}:
    p.error("mod requires mod.lisp or manifest.sexp, and at most 35 package entries")
if sum(x.suffix == ".lisp" for x in files) > 32:
    p.error("at most 32 Lisp source files may be declared")
if sum(x.suffix == ".lisp" for x in files) > 1 and not (folder / "manifest.sexp").is_file():
    p.error("multi-file mods must declare their file order in manifest.sexp")
if any(x.is_symlink() or any(q.is_symlink() for q in x.parents if q != folder and folder in q.parents) or not re.fullmatch(r"(?:[a-z0-9_-]{1,64}/){0,7}[a-z0-9_-]{1,64}\.lisp|manifest\.sexp|LICENSE|README\.md", x.relative_to(folder).as_posix())
       for x in files):
    p.error("source files must be ordinary relative .lisp files or root manifest.sexp")
def field(data):
    return struct.pack("<I", len(data)) + data
data = b"TMOD1" + field(ident.encode("ascii")) + struct.pack("<I", len(files))
for file in files:
    content = file.read_bytes()
    content.decode("utf-8")  # same source encoding as the ordinary loader
    data += field(file.relative_to(folder).as_posix().encode("ascii")) + field(content)
if len(data) > 4 * 1024 * 1024:
    p.error("package exceeds 4 MiB")
path = a.output or folder.with_suffix(".tanukimod")
with path.open("xb") as out:
    out.write(data)
print(path)
