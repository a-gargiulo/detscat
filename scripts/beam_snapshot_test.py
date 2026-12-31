#!/usr/bin/env python3
"""Check that detscat can run what make_beam_snapshot.py writes.

    beam_snapshot_test.py --detscat build/detscat --out <folder>

Creates a cloud of 10 droplets with the small table in tests/data and checks that
- the file has 10 droplets, all inside the cylinder,
- the cameras are at the given angles to the laser (+x) and look at the middle of the cloud,
- detscat runs for both cameras without a warning, sees all droplets, and the image is not black,
- the same seed gives the same file, another seed a different one.
"""
import argparse
import pathlib
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import read_cfg, read_particles  # noqa: E402
from preview_test import read_pgm  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
N, DIAMETER, LENGTH, ANGLES = 10, 1.5, 2.0, (90, 45)  # mm, deg


def make(out, seed):
    """Run the script and return the text of particles.dat."""
    subprocess.run([sys.executable, str(ROOT / "scripts/make_beam_snapshot.py"), str(out),
                    "-n", str(N), "--diameter", str(DIAMETER), "--length", str(LENGTH),
                    "--droplet-radius", "0.25", "--table", str(ROOT / "tests/data/test_sphere"),
                    "--angles", *map(str, ANGLES), "--seed", str(seed)],
                   check=True, stdout=subprocess.DEVNULL)
    return (out / "particles.dat").read_text()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--detscat", required=True, type=pathlib.Path)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    args = ap.parse_args()
    ok = True

    def check(good, text):
        nonlocal ok
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} {text}")

    first = make(args.out / "a", 1)
    check(make(args.out / "b", 1) == first, "same seed, same cloud")
    check(make(args.out / "c", 2) != first, "other seed, other cloud")

    _, _, r = read_particles(args.out / "a/particles.dat")
    r = np.array(r) * 1e3  # mm
    check(len(r) == N, f"{len(r)} droplets, expected {N}")
    check(np.all(np.abs(r[:, 0]) <= LENGTH / 2) and
          np.all(np.hypot(r[:, 1], r[:, 2]) <= DIAMETER / 2), "all inside the cylinder")
    # A wrong unit would put them all close to the middle
    check(np.abs(r).max() > DIAMETER / 10, "cloud has the right size")

    for angle in ANGLES:
        cfg_path, out = args.out / f"a/cam_{angle}.cfg", args.out / f"a/cam_{angle}"
        cfg = read_cfg(cfg_path)
        camera = np.array(cfg["camera_center_position_m"])
        found = np.degrees(np.arccos(camera[0] / np.linalg.norm(camera)))
        back = np.dot(camera, cfg["camera_direction"]) / np.linalg.norm(camera)
        check(abs(found - angle) < 1e-6 and abs(back + 1) < 1e-9,
              f"camera at {found:.6f} deg, expected {angle}, looking at the middle")

        run = subprocess.run([str(args.detscat), "-o", str(out), str(cfg_path)],
                             capture_output=True, text=True)
        log = run.stdout + run.stderr
        clean = "WARNING" not in log and "outside the camera's view" not in log
        check(run.returncode == 0 and clean, f"detscat runs without a warning ({angle} deg)")
        if run.returncode != 0:
            print(log[-2000:])
            continue
        check(read_pgm(out / "image.pgm").max() == 255, f"image is not black ({angle} deg)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
