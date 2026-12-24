# 0.125 — Source city frontage placement

The native reference-world city expansion previously searched a similar but not identical set of obstacles, street anchors and radii. It also used native resource/rail/road clearance rules that are absent from the original R39 `city-lot` search.

## Implementation

- The original static planned/built obstacle catalogue and road anchors are exported directly from R39. Candidate tests include authored houses, farms, wells, temples, platforms, beacons, and other source obstacle types; the temporary obstacle list is filtered around the current village and uses squared distances for clearance.
- Native city extensions contribute their real source footprint radii, previous anchors, and matching district cluster positions in stable seed order. Monument and invention obstacles also participate. The new search keeps the source distance/angle candidate enumeration, strict clearance limits, flat terrain and dry-frontage checks, district costs, and single-precision distance arithmetic required for tie-sensitive selection.
- Residential projects now distinguish source cottages from homes by serial parity; civic hall dimensions and source farm radii follow the source. City workers head to the source project center rather than an invented doorway.
- The existing native construction capacity, resource payments, actor streaming and renderer stay unchanged. New search does not regenerate the railway or scan the native building/road/resource pools for each candidate.

## Differential verification

`tests/export-r39-city-lots.lisp` evaluates the executed R39 `city-lot` and `city-finish` with the source terrain, exporting the immutable obstacle/anchor data and tests.

- 108/108 first-extension searches across six cultures, six districts and three variations: found state, exact legal placement, yaw, anchor, role and radius.
- 24/24 consecutive extensions, with each completed source/native lot becoming a new obstacle and anchor for the next search.
- All 104 non-audio regression suites passed. Both PC binaries compiled.
- The Android preview was rebuilt and verified with the same package and signing certificate as 0.124; the upgrade preserves the preview app's saves. Physical-device FPS remains unverified.

## Remaining differences

The static obstacle catalogue reflects the initial authored world. Exact persistent source civic blueprint selection and later source registry allocation still need their own replay. Native project count/actor limits remain; long-running multi-system replay and expanded visual architecture still require verification.
