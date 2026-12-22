#!/usr/bin/env python3
"""Run one detscat test scene and compare its field outputs with stored references.

    scene_test.py --detscat build/detscat --scene tests/scenes/<name> \
                  --ref tests/reference/<set>/<name> --out <folder> [--update]

The scene folder holds scene.cfg (with write_fields = true); paths inside it are relative to
the repository root, so run this from there (ctest does). Outputs go to --out. Without
--update, aperture_field.npy and intensity.npy are compared with the references; with
--update, the references are (re)written from this run.

Tolerance: max|new - ref| <= RTOL * max|ref| per array. Same build and machine give
bit-identical results (also for any OMP_NUM_THREADS); RTOL only absorbs round-off from a
different compiler, flags or FFTW build. Any physics or indexing change is many orders of
magnitude larger.
"""
import argparse
import pathlib
import shutil
import subprocess
import sys

import numpy as np

RTOL = 1e-10
FIELDS = ("aperture_field.npy", "intensity.npy")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--detscat", required=True, type=pathlib.Path)
    ap.add_argument("--scene", required=True, type=pathlib.Path)
    ap.add_argument("--ref", required=True, type=pathlib.Path)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    ap.add_argument("--update", action="store_true", help="rewrite the references")
    args = ap.parse_args()

    args.out.mkdir(parents=True, exist_ok=True)
    run = subprocess.run(
        [str(args.detscat), "-o", str(args.out), str(args.scene / "scene.cfg")],
        capture_output=True, text=True)
    (args.out / "run.log").write_text(run.stdout + run.stderr)
    if run.returncode != 0:
        print(f"detscat failed (exit {run.returncode}); log: {args.out / 'run.log'}")
        print((run.stdout + run.stderr)[-2000:])
        return 1

    if args.update:
        args.ref.mkdir(parents=True, exist_ok=True)
        for name in FIELDS:
            shutil.copyfile(args.out / name, args.ref / name)
        print(f"updated {args.ref}")
        return 0

    ok = True
    for name in FIELDS:
        new, ref = np.load(args.out / name), np.load(args.ref / name)
        if new.shape != ref.shape or new.dtype != ref.dtype:
            print(f"FAIL {name}: {new.dtype}{new.shape} vs reference {ref.dtype}{ref.shape}")
            ok = False
            continue
        scale = np.abs(ref).max()
        err = np.abs(new - ref).max()
        rel = err / scale if scale > 0 else err
        status = "PASS" if rel <= RTOL else "FAIL"
        ok &= status == "PASS"
        print(f"{status} {name}: max|diff|/max|ref| = {rel:.3e} (tol {RTOL:g})")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
