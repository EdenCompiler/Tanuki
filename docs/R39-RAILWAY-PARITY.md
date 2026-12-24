# 0.140 — R39 railways

Reference: the supplied `Tanuki-Lisp(2).zip`, commit b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6. Its 460 file contents match the earlier supplied archive.

- The reference world now has its original permanent two-route industrial railway, not road-upgrade or military-border-gated infrastructure.
- Source 1025-point arc-length tables follow the visual ground, with original single-precision arithmetic, 22 m/s nominal timetable, seven-second dwell, reversals, and the correct 4.8/8.8m carriage spacing. Source terrain remains the physics authority; the C-only elevated deck mode is retained for non-reference worlds.
- Station clearance and 5m interaction centered on the actual platform; blocked during sealed combat. Tickets use the source trust/suspicion and destination civic closure rules, including free creative travel. Arrival is on the original ground position, clears kinetic effects, and advances 24 or 48 seconds. Camera focus resets on arrival.
- Railway track sampling at source equal-distance intervals (approximately 1.55m), midpoint sleepers and pier cadence, plus source-proportioned station buildings. No extra simulated smoke on the reference trains.
- Oracle from the actual source: 168 train poses on two terrains including boundary instants; 84 actual ticket outcomes across origin/destination, mode, trust, suspicion, closure and costs. Position and route lengths match at printed precision, yaw maximum difference 0.000013 radians. Native meshes/shading remain an approximation.

Regenerate using the original archive with `sbcl --script tests/export-r39-railway.lisp /path/to/Tanuki-main/ tests/fixtures/r39_railway.h`.
