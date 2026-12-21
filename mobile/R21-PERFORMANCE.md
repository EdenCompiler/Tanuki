# R21: faster atlas and wildlife queries

This update preserves the R20 traversal/recovery fixes and native-resolution art.

* The atlas interpolates each palette channel directly instead of allocating
  intermediate color records, reads the exploration bitset once per sample, and
  uses typed mesh vertex indexing. 2,000 sampled map colors matched R20 exactly.
  Twelve moving atlas rebuilds took 191.70 ms vs 341.89 ms in the same process.
* Wildlife decision queries use a spatial grid of the original frozen candidate
  positions. They retain the original order, fetch the newest live entity,
  and do not construct candidate lists on steps where no decision is due.
  150 candidate queries and complete ecology entity/flag state matched R20.
  Five isolated ecology steps measured 81.70 ms vs 108.98 ms; the earlier
  non-lazy prototype measured 49.31 vs 112.72 ms. Extra native helpers were
  tried and not retained separately because overall results were mixed.
* The same constrained host 180-frame route measured median presentation
  interval 73.41 vs 77.99 ms, p90 103.99 vs 114.23 ms. CPU-only median
  preparation interval 12.29 vs 13.71 ms; STEP 6.96 vs 9.22 ms and
  VIEW 11.76 vs 13.50 ms. No resolution reduction.

Tests: ECL/Linux/Mesa software GLES, two CPU cores and 3 GiB address-space
limit, not actual ARM Android. The device-reported 12 FPS is not yet 30 FPS.
R21 ARM64 signed APK verified, and both R20 recovery fixtures still pass.

The extended 900-frame travel route also passed with identical final 77.44717m
displacement, 61.87s host wall time, 349 MiB peak RSS, and no GL errors. The
surrogate median remains about 61 ms on this long route; this is explicitly
not a 30 FPS physical phone result.
