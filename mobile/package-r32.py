#!/usr/bin/env python3
"""Assemble verified R28 runtime/assets with recompiled R32 bytecode and ARM64 AOT libraries."""
import argparse, pathlib, struct, zipfile
p=argparse.ArgumentParser()
p.add_argument('base_apk',type=pathlib.Path)
p.add_argument('resource_apk',type=pathlib.Path)
p.add_argument('output_apk',type=pathlib.Path)
a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent.parent
pre=root/'dist/android/precompiled'
native=root/'dist/android/lib/arm64-v8a'
patches=['low-memory.lisp','performance-r14.lisp','performance-r15.lisp','performance-r16.lisp','streaming.lisp','fast-shaders.lisp','geometry-budget.lisp','simulation-budget.lisp','frame-meter.lisp','parallel-runtime.lisp','responsive-loop.lisp','ui-cache.lisp','packed-submit.lisp','passive-render.lisp','renderer-budget.lisp','performance-r13.lisp','load-native-r12.lisp','native-r12-symbols.sexp','mod-import.lisp','mods-ui.lisp','title-preview.lisp']
def pack_bundle(original):
    magic,n=struct.unpack_from('<II',original);assert magic==0x3142464c;off=8;entries={}
    for _ in range(n):
        namelen,size=struct.unpack_from('<II',original,off);off+=8
        name=original[off:off+namelen].decode('ascii');off+=namelen
        entries[name]=original[off:off+size];off+=size
    assert off==len(original)
    # Only modules explicitly verified by the portable compiler are replaced.
    modules=(root/'dist/android/recompiled-modules.txt').read_text().splitlines()
    assert modules and len(modules)==len(set(modules))
    for name in modules:
        assert name in entries and name.startswith('module-') and name.endswith('.fasc')
        entries[name]=(pre/name).read_bytes()
    for name in patches:
        entries[name]=(root/'mobile'/name).read_bytes()
    entries['portable-mods.lisp']=(root/'tanuki/modding/portable.lisp').read_bytes()
    entries['title-preview.rgba']=(root/'assets/title-preview.rgba').read_bytes()
    out=bytearray(struct.pack('<II',magic,len(entries)))
    for name,data in entries.items():
        b=name.encode('ascii');out+=struct.pack('<II',len(b),len(data))+b+data
    return out
with zipfile.ZipFile(a.base_apk) as base, zipfile.ZipFile(a.resource_apk) as res, zipfile.ZipFile(a.output_apk,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as out:
    for item in base.infolist():
        name=item.filename
        if name.startswith(('META-INF/','res/')) or name in ('AndroidManifest.xml','resources.arsc'):continue
        data=base.read(item)
        if name=='assets/compiled.bundle':data=pack_bundle(data)
        elif name=='assets/startup.lisp':data=(root/'mobile/fast-start.lisp').read_bytes()
        elif name in ('lib/arm64-v8a/libleaf_hot.so','lib/arm64-v8a/libleaf_r12.so'):
            new=(native/pathlib.Path(name).name).read_bytes();assert new!=data;data=new
        out.writestr(name,data)
    for item in res.infolist():
        if item.filename in ('AndroidManifest.xml','resources.arsc') or item.filename.startswith('res/'):
            out.writestr(item,res.read(item))
print(a.output_apk)
