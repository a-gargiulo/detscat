#!/usr/bin/env python3
"""Check that particles out of focus are blurred by the right amount.

    defocus_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

Runs the scene and measures the diameter of each particle's image in intensity.npy.
- Out of focus: a disc of diameter D_a * z * |1/Z - 1/s| (geometrical optics), with the aperture
  diameter D_a, the image distance z, the particle's distance Z along the camera axis and the focus
  distance s.
- In focus: the diffraction spot of the round aperture (Airy pattern).
Measured with the radius that contains half of the light: it is R / sqrt(2) for an evenly lit disc
of radius R and 0.535 lambda z / D_a for the Airy pattern. The images must not overlap. Run it from
the repository root (ctest does).

Tolerance: 3 % for the discs (diffraction at the edge), 1 um for the radius of the sharp spot.
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import camera_axes, read_cfg, read_particles  # noqa: E402

TOL_DISC = 0.03
TOL_SPOT = 1e-6
MARGIN = 200e-6  # light is collected up to this distance outside the expected disc, in m


def half_light_radius(intensity, x, y, center, r_max):
    """Radius in m around center that contains half of the light within r_max."""
    r = np.hypot(x - center[0], y - center[1])
    inside = r <= r_max
    order = np.argsort(r[inside])
    light = np.cumsum(intensity[inside][order])
    return np.interp(0.5 * light[-1], light, r[inside][order])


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

    cfg = read_cfg(scene_cfg)
    lam = float(cfg["wavelength_nm"]) * 1e-9
    f, s = float(cfg["focal_length_mm"]) * 1e-3, float(cfg["focus_distance_m"])
    D_a, z = f / float(cfg["f_number"]), f * s / (s - f)
    _, _, r = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    P = (r - np.array(cfg["camera_center_position_m"])) @ camera_axes(cfg).T

    intensity = np.load(args.out / "intensity.npy")
    n_y, n_x = intensity.shape
    dx, dy = map(float, spacing.groups())
    x, y = np.meshgrid((np.arange(n_x) - n_x // 2) * dx, (np.arange(n_y) - n_y // 2) * dy)

    ok = True
    for j, (X, Y, Z) in enumerate(P, 1):
        center = (-z * X / Z, -z * Y / Z)
        R = 0.5 * D_a * z * abs(1 / Z - 1 / s)
        r_half = half_light_radius(intensity, x, y, center, R + MARGIN)
        if R > 0.0:
            found, expected, tol = 2 * np.sqrt(2) * r_half, 2 * R, TOL_DISC * 2 * R
            what = "diameter of the disc"
        else:
            found, expected, tol = r_half, 0.535 * lam * z / D_a, TOL_SPOT
            what = "half-light radius of the sharp spot"
        good = abs(found - expected) <= tol  # False for NaN
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} particle {j} at Z = {Z * 1e3:.1f} mm: {what} "
              f"{found * 1e6:.1f} um, expected {expected * 1e6:.1f} um (+- {tol * 1e6:.1f})")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
