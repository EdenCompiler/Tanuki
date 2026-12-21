# R24: compact scene support, retained props and launcher artwork

R22 is the latest tested physical phone build: the world was explorable,
and the phone showed approximately 16–20 FPS. The 30 FPS target remains open.

- Store hot support-plane mesh positions in bounded, per-worker compact XYZ
  arrays. The 393-mesh comparison reproduced all 1,614,765 coordinates;
  294 support samples matched exactly.
- Pack model parts directly into instance streams instead of allocating an
  intermediate instance list. 49-part workloads changed from 17.62 to 16.85 ms;
  245-part workloads from 74.61 to 48.84 ms (250 repeats, identical output).
- Retain settled stock lantern, stone and sprout geometry, while preserving
  original glow cadence and material order. 208 stock model comparisons and
  64 packed batches matched at the sampled times.
- Add an original editable Poko vector icon, derived PNG/ICO/RGBA assets,
  Android adaptive and density-specific resources, and the optional GLFW
  desktop window icon. The Android resource table was linked by aapt2 and
  the signed APK declares the adaptive launcher icon. Desktop execution
  with the icon is not yet verified.

## Measurement and limitations

Constrained native ECL host, two CPU cores and 3 GiB address space.
CPU-only route median interval 11.21 vs 12.17 ms (R23); median simulation
6.85 vs 7.75 ms, view 11.17 vs 11.64 ms. Entity preparation mean fell
from 5.057 to 3.265 ms. The short full GLES route was slower in this run
(78.58 ms median and 108.49 ms p90 versus 71.81 and 100.36 ms);
cross-compilation overlapped the run. Frames 25, 60 and 120 are
pixel-identical to R23. Host software rendering is not ARM phone FPS.

Experiments not enabled: shared support planes, hash model part grouping,
incremental atlas construction and per-frame animated prop glows. Their
isolated or end-to-end results did not justify enabling them by default.

## Rebuild the icon resources

Run `python tools/generate-icon.py` from the project root (requires Inkscape
and Pillow). Compile the Android resources with `aapt2 compile --dir
mobile/res -o resources.zip` and link using the Android SDK platform jar,
`aapt2 link -I android.jar --manifest mobile/AndroidManifest.xml
--auto-add-overlay -R resources.zip -o resources.apk`. Supply
`--resource-apk resources.apk` to mobile/repack-r9.py, align the APK and
sign with the existing release key. Never include private signing keys.

The full 900-frame stress route completed at 60.32 ms median presentation
interval versus R23's 63.79 ms, p90 96.62 versus 97.78 ms. Same 77.44717 m
movement, same 54 packet opens and 775 visible-set hits. Both injected slow
autosaves completed, validated readable atomic save (559700 bytes), and
the worker drained cleanly. Peak host RSS 365800 KiB. Signed ARM64 package
verified v2/v3, ZIP integrity and alignment, Android manifest version 24,
and all 18 mobile patch entries match the source.
