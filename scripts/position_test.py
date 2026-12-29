#!/usr/bin/env python3
"""Check that particles appear at the right place in the image.

    position_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

Runs the scene, finds one bright spot per particle in intensity.npy and converts its position to
m with the image spacing dx that detscat logs. Each spot must be where a pinhole at the lens
center puts the particle: x_image = -z * X / Z (upside down), with X and Z the particle's position
in camera axes and z the image distance. The scene needs separate, focused spots inside the
field of view. Run it from the repository root (ctest does).

Tolerance: 0.4 um. The spots are found to ~0.2 um (pixels of 3.3 um); a spacing wrong by
N/(N - 1) moves a spot at 0.3 mm by 1.1 um for N = 256.
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import camera_axes, read_cfg, read_particles  # noqa: E402

TOL = 0.4e-6
HALF_WINDOW = 6  # pixels around a peak; the first dark ring is at ~3


def expected_positions(cfg):
    """Pinhole image positions (x, y) in m, one row per particle."""
    f, s = float(cfg["focal_length_mm"]) * 1e-3, float(cfg["focus_distance_m"])
    z = f * s / (s - f)
    _, _, r = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    X = (r - np.array(cfg["camera_center_position_m"])) @ camera_axes(cfg).T
    return -z * X[:, :2] / X[:, 2:]


def find_spots(intensity, dx, dy, n_spots):
    """Centroids (x, y) in m of the brightest spots. x = 0 is at index N // 2 (fftshift)."""
    I, spots = intensity.copy(), []
    for _ in range(n_spots):
        j, i = np.unravel_index(I.argmax(), I.shape)
        win = (slice(max(j - HALF_WINDOW, 0), j + HALF_WINDOW + 1),
               slice(max(i - HALF_WINDOW, 0), i + HALF_WINDOW + 1))
        jj, ii = np.mgrid[win]
        w = I[win] / I[win].sum()
        spots.append([((ii * w).sum() - I.shape[1] // 2) * dx,
                      ((jj * w).sum() - I.shape[0] // 2) * dy])
        I[win] = 0
    return np.array(spots)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--detscat", required=True, type=pathlib.Path)
    ap.add_argument("--scene", required=True, type=pathlib.Path)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    args = ap.parse_args()

    args.out.mkdir(parents=True, exist_ok=True)
    scene_cfg = args.scene / "scene.cfg"
    run = subprocess.run([str(args.detscat), "-o", str(args.out), str(scene_cfg)],
                         capture_output=True, text=True)
    log = run.stdout + run.stderr
    spacing = re.search(r"Image spacing: dx = (\S+) m, dy = (\S+) m", log)
    if run.returncode != 0 or not spacing:
        print(f"detscat failed (exit {run.returncode}) or logged no image spacing")
        print(log[-2000:])
        return 1

    expected = expected_positions(read_cfg(scene_cfg))
    spots = find_spots(np.load(args.out / "intensity.npy"), *map(float, spacing.groups()),
                       len(expected))
    ok = True
    for x in expected:
        nearest = spots[np.linalg.norm(spots - x, axis=1).argmin()]
        error = np.linalg.norm(nearest - x)
        good = error <= TOL  # False for NaN
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} expected ({x[0] * 1e6:8.2f}, {x[1] * 1e6:8.2f}) um, "
              f"found ({nearest[0] * 1e6:8.2f}, {nearest[1] * 1e6:8.2f}) um, "
              f"off by {error * 1e6:.2f} um")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
