# R22: simulation stalls and asynchronous autosaves

Phone screenshots in R20 and R21 showed **scene 238 / sim 238 / input
241**, and later **scene 107 / sim 107 / input 110**. The scene was ready,
but the simulation did not finish another step. The original host travel
fixture had only called game-step, not the actual mobile request handler.
Replaying with perform-requests found an autosave at frame 240 (8.033 seconds);
synchronous serialization, file replacement and slot scanning took 204.81 ms
on the constrained host, 379.68 ms when two save requests coincided.

## Changes

- The mobile engine now queues autosaves to a single background writer with
  immutable snapshots. At most one unreplaced pending save and one active
  save exist. The latest pending snapshot replaces stale work. Gameplay
  never waits for disk I/O; no save-success message is displayed until the
  atomic file replacement succeeds. Loading an in-flight autosave is deferred
  instead of silently opening an older snapshot. Normal manual saves keep
  their existing path; shutdown gives the writer a bounded drain window.
- Native compile the existing Lisp save codec. Do not re-read every slot
  after each autosave. Preserve the same save format and atomic replacement.
- Report the subphase of a stalled simulation on the last visible gameplay
  frame rather than hiding the location behind a loading screen.
- Replace weak worker-local query tables with explicitly bounded strong
  caches. This avoids repeated GC-lock/weak-probe behavior on Android;
  canonical world data remains immutable. Cap immutable snapshot lineage
  traversal at 512 changes and rebuild canonically if necessary.
- An experimental cycle-detection encoder stalled during host snapshot
  creation and was **not** included. The original codec is retained.

## Verification

A 400-frame preparation-only test, including an injected 1.2-second disk
delay and two coincident autosave requests, completed all frames, produced
a readable 559,700-byte save, and drained/shut down the writer. Median
preparation interval on the initial route: 10.78 ms vs R21 12.29 ms.

The actual 900-frame host GLES fixture calls perform-requests, injects a
1.2-second write delay at the two reported freeze regions (3.6 and 8 seconds),
and checks the final autosave. Run `mobile/benchmark-low-end.py --persistence
--frames 900 ...` with prepared host ECL, native module, and stock assets.

Technical design reference: Bethesda's Creation Kit exterior cell model
(https://starfield.creationkit.bethesda.net/Exterior_cells), Todd Howard's
discussion of simulation and LOD streaming (https://lexfridman.com/todd-howard/),
and Bethesda's iterative Skyrim/Fallout level design presentation
(https://gdcvault.com/play/1020171/Level-Design-in-a-Day). These support
decoupling cell residency, local simulation and persistent world state;
we do not claim Skyrim's proprietary implementation is identical to Leaf.

The above tests are native ECL on constrained x86 Mesa software GLES,
not actual ARM phone FPS. The reported device freeze is not independently
confirmed resolved and sustained 30 FPS remains unverified.
