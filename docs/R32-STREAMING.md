# R32: exact render-chunk streaming and procedural asset caches

This extends Leaf's R28 asynchronous mobile simulation/view pipeline and packet
reader. It does not alter the simulation, terrain sampling, seed formulas,
height field, triangle topology, texture resolution, scenery placement, draw
radius, or saved state.

## Pipeline

- The generated stock world now keeps its complete collision-authoritative
  terrain mesh, plus compact 32-cell tile descriptors. It no longer copies
  the whole land's render vertices and indices into separate render meshes at
  world creation. Equal-sized tiles share one immutable index template; every
  generated visible tile copies exact position/normal/UV/colour bytes from the
  same full grid.
- Exact visible tiles are materialized and cached on demand, with bounded
  per-terrain retention (96 desktop, 48 mobile). Their ordering and keys match
  the original eager generation. An explicit all-terrain request (stock packet
  exporter or opening cinematic) remains available, and ordinary visibility
  streaming releases that transient all-terrain cache.
- A single optional SBCL/ECL worker (CPU, no graphics context) prepares
  speculative tiles up to a 64-metre horizon beyond the existing visible
  radius. On a small movement-cell crossing, seeded scenery can also prepare
  up to six neighboring batches using the existing LOD and height-projection
  algorithms. Existing packed-valley Android builds can prefetch nearby
  scenery/LOD records through independent file handles without touching the
  view lane's mutable mesh, array, age or batch tables.
- The worker queue is strictly bounded: pending + active + completed jobs
  <= 8. The owner takes an exact completed payload or computes synchronously
  on a miss. Teleports and changes to seeded meshes cannot reuse the wrong
  data; keys include exact terrain/packet and batch identity. Stale pending
  requests are cancelled on foreground demand, and the worker cannot publish
  a cancelled payload. There are no placeholders, reduced-detail frames,
  GPU readbacks, or main-thread waits for the speculative worker. A worker
  error leaves the original synchronous calculation available.
- Desktop and Android entry points stop the worker when exiting the game.
  `LEAF_DISABLE_STREAM_PREFETCH=1` disables the speculative lane; synchronous
  generation and the compact layout remain available. Builds without thread
  support automatically retain the same synchronous output.

## Procedural assets

The stock desktop geometry recipes use a bounded 64-MiB CPU payload cache, keyed
by compiled recipe callsite identity rather than a potentially colliding asset
name. Runtime mods retain their own generation path. Android's existing baked
stock geometry packet remains authoritative; there is no extra copy of the
prebaked assets. The renderer also retains bounded texture pixel payloads
(16 MiB desktop, 4 MiB Android) by exact texture-spec object identity, allowing
reuse when a graphics context is recreated. The public pure texture renderer
still returns a fresh writable vector. Uploading a cached texture is identical
to uploading fresh pixels. Shader source remains compiled by Leaf's existing
GLSL DSL at Lisp compile time; no runtime shader source generation was added.
`LEAF_DISABLE_ASSET_CACHE=1` bypasses the new CPU memoization paths.

## Verification (host measurements, not device framerate)

Run `sbcl --script bin/r32-streaming-check.lisp` with project dependencies.
It compares against an independent copy of the R28 tile extraction algorithm,
checks shared indices, deterministic stock and seeded travel, the bounded
worker queue, actual gameplay frame construction, and cache identity/parity.

- 434 exact stock/seeded tile comparisons; 10 background results consumed,
  zero worker errors.
- Flooding the queue with 100 jobs retained at most eight jobs in total.
- Actual `game-frame` traversal performed 318 exact tile comparisons and
  consumed seven prefetched payloads, zero worker errors.
- Actual 720-cell desktop terrain: R28 eager **tile payload** extraction was
  44 ms and 37.14 MiB of buffers. R32's compact layout construction was below
  the host timer's resolution and initially held 0.053 MiB of shared index
  buffers (plus small descriptors). The full collision mesh, and the visible
  tile vertex payloads generated on demand, still occupy memory. This is
  a tile-extraction microbenchmark, not a total startup or frame-rate claim.
- Stock unit-mesh recipe generation took 32 ms cold; a subsequent cache hit
  was below timer resolution, retaining 2.39 MB of immutable vertex/index
  arrays. Texture byte equality and separate same-name recipes verified.

Run `mobile/test-r32-streaming-ecl.lisp` with the R32 precompiled modules
under `dist/android/precompiled`, and the extracted R28-compatible stock
packet and sculpts under the Android build HOME. Host ECL verified an actual
packet mesh, instance array, and terrain tile produced by the background
process, then 62 exact seeded packet-travel tiles. Nine background results
were consumed, no worker errors occurred. This executes the portable
ECL modules and mobile overrides, not physical phone hardware.

Raw evidence: `docs/r32-evidence/r32-streaming.txt` and
`docs/r32-evidence/r32-streaming-ecl.txt`.

## Android packaging dependencies

The current module order is preserved (no new system component files);
recompile leaf/mobile-cache.lisp, leaf/texture.lisp, tanuki/terrain.lisp,
tanuki/world-generator.lisp, tanuki/view.lisp, and leaf-gl/renderer.lisp.
Rebuild the native hot/runtime libraries from matching sources and include
mobile/streaming.lisp and mobile/fast-start.lisp as the current source patches.
The terrain record's existing render-tiles slot holds descriptors for new
generated worlds; packed legacy terrain still uses the indexed packet path.
The grid/collision mesh layout and saved-state schema are unchanged.
