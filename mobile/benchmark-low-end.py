#!/usr/bin/env python3
"""Repeatable host-only mobile regression test; not a phone FPS measurement."""
import argparse, json, os, re, resource, statistics, subprocess
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--ecl", required=True, help="Host ECL executable compiled against libffi")
parser.add_argument("--base-native", required=True, help="Host reproduction of R9 native runtime")
parser.add_argument("--native", required=True, help="Host reproduction of current ARM accelerator")
parser.add_argument("--home", required=True, help="Prepared test HOME containing valley.bin/sculpts.bin")
parser.add_argument("--frames", type=int, default=180)
parser.add_argument("--cores", type=int, default=2)
parser.add_argument("--memory-mib", type=int, default=3072)
parser.add_argument("--log", default="low-end-benchmark.log")
parser.add_argument("--disable-direct", action="store_true")
parser.add_argument("--pipeline", action="store_true", help="Exercise the R17 simulation/view/render lanes")
parser.add_argument("--packed", action="store_true", help="Exercise the R19 native dispatch and retained scenery")
parser.add_argument("--travel", action="store_true", help="Exercise the R20 extended touch route (use --frames 900)")
parser.add_argument("--persistence", action="store_true", help="Exercise the R22 real request/async save route (use --frames 900)")
parser.add_argument("--cpu-only", action="store_true", help="Isolate frame preparation; not a presentation FPS test")
parser.add_argument("--require-30", action="store_true", help="Fail the surrogate gate if p90 exceeds 33.3 ms")
args = parser.parse_args()
env = os.environ.copy()
env.update(HOME=str(Path(args.home).resolve()), EGL_PLATFORM="surfaceless", XDG_CACHE_HOME=str(Path(args.home).resolve()),
           R9_NATIVE=str(Path(args.base_native).resolve()), R12="1", R12_NATIVE=str(Path(args.native).resolve()),
           LP_NUM_THREADS=str(args.cores), GALLIUM_DRIVER="llvmpipe", LEAF_DIRECT_TEST="1",
           LEAF_BENCH_FRAMES=str(args.frames))
if args.disable_direct:
    env["LEAF_DISABLE_DIRECT"] = "1"
if args.cpu_only:
    env["LEAF_BENCH_CPU_ONLY"] = "1"
if args.packed or args.travel or args.persistence:
    env["LEAF_BENCH_PASSIVE"] = "1"
if args.persistence:
    env["LEAF_FORCE_SAVE"] = "1"
    env["LEAF_SLOW_SAVE"] = "1"
cpus = sorted(os.sched_getaffinity(0))
def limit():
    os.sched_setaffinity(0, set(cpus[:args.cores]))
    cap = args.memory_mib * 1024 * 1024
    resource.setrlimit(resource.RLIMIT_AS, (cap, cap))
cmd = [str(Path(args.ecl).resolve()), "-norc", "-shell", "mobile/test-r22-requests-ecl.lisp" if args.persistence else "mobile/test-r20-travel-ecl.lisp" if args.travel else "mobile/test-r19-submit-ecl.lisp" if args.packed else ("mobile/test-r17-pipeline-ecl.lisp" if args.pipeline else "mobile/test-r16-ecl.lisp")]
with open(args.log, "w") as log:
    result = subprocess.run(cmd, env=env, preexec_fn=limit, stdout=log, stderr=subprocess.STDOUT)
text = Path(args.log).read_text(errors="replace")
rows = [[float(x) for x in r] for r in re.findall(
    r"(?:ECL|R17) FRAME \d+ STEP ([\d.]+) VIEW ([\d.]+) DRAW ([\d.]+) (?:TOTAL|INTERVAL) ([\d.]+)", text)][5:]
if result.returncode or not rows or "PASS ACTUAL ECL GLES movement" not in text:
    raise SystemExit(f"Functional regression failed; see {args.log}")
totals = [x[-1] for x in rows]
p90 = statistics.quantiles(totals, n=10)[-1] if len(totals) >= 10 else max(totals)
submits = [float(x) for x in re.findall(r":CPU-SUBMIT-MS ([\d.]+)", text)][5:]
summary = {
    "measurement": "x86 host ECL preparation only" if args.cpu_only else "x86 host ECL + Mesa software rasterizer; not real-device FPS",
    "parallel_pipeline": args.pipeline or args.packed or args.travel or args.persistence,
    "packed_submission": args.packed or args.travel or args.persistence,
    "extended_travel": args.travel or args.persistence,
    "persistence_test": args.persistence,
    "cores": args.cores, "address_space_mib": args.memory_mib, "resolution": [1600, 720],
    "frames": len(rows), "median_step_ms": statistics.median(x[0] for x in rows),
    "median_view_ms": statistics.median(x[1] for x in rows),
    "median_draw_ms": statistics.median(x[2] for x in rows),
    "median_frame_ms": statistics.median(totals), "p90_frame_ms": p90,
    "median_submit_ms": statistics.median(submits) if submits else None,
    "direct_frames": len(re.findall(r"^DIRECT T$", text, re.M)),
    "peak_rss_mib": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss / 1024,
    "surrogate_30fps_gate": not args.cpu_only and p90 <= 33.3333, "physical_phone_30fps_verified": False
}
print(json.dumps(summary, indent=2))
if args.require_30 and not summary["surrogate_30fps_gate"]:
    raise SystemExit(2)
