# R25: portable Mods

R25 retains the R24 native engine and icon. It adds a portable transport for
the existing Lisp mod API, not a replacement API or scripting language.

- Pack a normal mod folder as a single .tanukimod file. The versioned TMOD1
  envelope carries up to 32 declared Lisp sources, root manifest, LICENSE
  and README. Nested folders and ordered manifest loading work unchanged.
- Android Files Share/Open sends a content URI; the native Lisp CFFI/JNI
  adapter reads at most 4 MiB into private pending storage. Explicit
  on-screen import confirmation is required before extracting or loading
  any source. No broad storage permission and no Java application code.
- Extract into the existing mod-folder layout, reject malformed/truncated,
  duplicate or escaping paths, and publish by atomic rename. Do not
  overwrite an already installed mod. The old loader validates installed
  sources and dependencies. Imported files live in private persistent
  mods/, separate from the packaged stock examples.
- Android now passes installed mods to new-game and preserves their
  registry when creating a seeded world. Pure behavior/content mods can
  reuse exact packed terrain and scenery; mods which alter terrain or
  geometry use the existing full generator. Unsafe callback assumptions
  are avoided by keeping the prior sequential mod execution policy.
- Desktop retains its original mod folders; the SDK importer unpacks the
  same shareable file. See docs/MODDING-SDK.md.

## Verified on constrained native ECL host

Imported unchanged Lantern Moth API mod (HUM available); imported a nested
two-source fixture (manifest dependency order and local helpers), rejected
path traversal, duplicate installs, and invalid source paths. Actual touch
confirmation installed the nested mod and updated the Mods registry.
A seeded mobile world (12345678) built from that mod in 0.718 s with
stock terrain/scenery identity preserved; 30 simulation ticks and 236
drawable batches passed. The real three-source Moon Garden SDK example
also installed its GARDEN-GLOW spell and created the same seeded world
in 0.687 s. Lantern Moth's custom shrine/mesh generated its actual modded
world in 29.322 s, 30 ticks and 234 drawable batches, 206608 KiB peak RSS
on a two-core/3 GiB constrained host.

The ARM64 package retains the R24 native runtime, is signed v2/v3, has
versionCode 25 and Android SEND/VIEW MIME intent filters. Android's live
Files-to-Activity URI grant remains untested on a physical device. Close
Tanuki before sharing from Files. Import only mods from trusted creators:
the Lisp API whitelist is not an OS-level sandbox.

No new physical FPS result is claimed; the 30 FPS work remains ongoing.
