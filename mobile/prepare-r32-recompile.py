#!/usr/bin/env python3
"""Prepare the exact portable source list from the changes to R28.

Run after extracting the R28 compiled bundle, from any working directory.
A source addition to the ASDF load graph requires full precompile instead.
"""
import pathlib
import re
import subprocess
root = pathlib.Path(__file__).resolve().parent.parent
mapfile = root / 'mobile/r32-module-map.sexp'
mapping = dict((src, module) for module, src in re.findall(r'\("(module-\d+\.fasc)"\s*\.\s*"([^"]+\.lisp)"\)', mapfile.read_text()))
baseline = '8da8e700f7de314a999e86e18633b2a7e9b1e51e'
changed = subprocess.check_output(['git','diff','--name-only',baseline], cwd=root, text=True).splitlines()
untracked = subprocess.check_output(['git','ls-files','--others','--exclude-standard'], cwd=root, text=True).splitlines()
paths = sorted(set(changed+untracked))
sources = []
for path in paths:
    if path.endswith('.asd'):
        raise SystemExit(f'ASDF module order changed: {path}; use full precompile')
    if path in mapping:
        sources.append(path)
    elif path.startswith(('leaf/', 'leaf-gl/', 'leaf-audio/', 'leaf-mobile/', 'tanuki/')) and path.endswith('.lisp'):
        if path not in ('tanuki/modding/portable.lisp', 'tanuki/play.lisp'):
            raise SystemExit(f'Unmapped portable source: {path}; use full precompile')
if not sources:
    raise SystemExit('No changed portable source files.')
out = root/'dist/android/recompile-paths.sexp'
out.parent.mkdir(exist_ok=True, parents=True)
out.write_text('(\n'+''.join(f'  "{path}"\n' for path in sources)+')\n')
print(f'{len(sources)} portable sources selected.')
