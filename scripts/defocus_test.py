#!/usr/bin/env python3
"""Check the camera optics: blur, position and brightness of particles in and out of focus.

    defocus_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

Runs the scene and checks every particle's image in intensity.npy:
- Size: the radius that contains half of the light, compared with the diffraction integral of an
  evenly lit round aperture out of focus (half_light_radius_theory). It covers the sharp spot (Airy
  pattern), large discs (ray optics: diameter D_a z |1/Z - 1/s|) and everything in between.
  D_a = f / f_number is the aperture diameter, z the image distance, Z the particle's distance
  along the camera axis and s the focus distance.
- Position: ray optics. Light through the aperture point xi lands at -z X/Z + xi z (1/Z - 1/s). A
  particle does not light the aperture evenly, so the center of a disc is not exactly at -z X/Z;
  xi is therefore the center of the light in the aperture, from Eq. (11) (eq11_test.py).
- Total light on the sensor: all the light in the aperture, also from Eq. (11).
The images must not overlap. Run it from the repository root (ctest does).

Tolerance: 2 % + 0.3 um for the radius, 1 um for the position, 0.1 % for the light.
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import aperture_field, camera_axes, read_cfg, read_particles  # noqa: E402

TOL_RADIUS = 0.02
TOL_RADIUS_ABS = 0.3e-6  # pixels are 1 to 2 um
TOL_POSITION = 1e-6
TOL_LIGHT = 1e-3
MARGIN = 200e-6  # light is collected up to this distance outside the expected disc, in m


def half_light_radius(intensity, x, y, center, r_max):
    """Radius in m around center that contains half of the light within r_max."""
    r = np.hypot(x - center[0], y - center[1])
    inside = r <= r_max
    order = np.argsort(r[inside])
    light = np.cumsum(intensity[inside][order])
    return np.interp(0.5 * light[-1], light, r[inside][order])


def half_light_radius_theory(lam, z, D_a, defocus, r_max):
    """The same for an evenly lit round aperture, with defocus = 1/Z - 1/s in 1/m.

    Field at distance r from the center of the image: integral of
    exp(i k a^2 defocus / 2) J0(k a r / z) a da over the aperture radius a.
    """
    k = 2 * np.pi / lam
    n = 1500
    a = (np.arange(n) + 0.5) * D_a / 2 / n
    r = (np.arange(n) + 0.5) * r_max / n
    # J0(u) = mean of cos(u cos t); as a table, because NumPy has no Bessel functions
    u = np.linspace(0, k * a[-1] * r[-1] / z, 20000)
    cos_t = np.cos((np.arange(400) + 0.5) * np.pi / 400)
    j0 = np.mean([np.cos(u * c) for c in cos_t], axis=0)
    wave = np.exp(0.5j * k * a ** 2 * defocus) * a
    field = np.array([np.interp(k * a * r_i / z, u, j0) @ wave for r_i in r])
    light = np.cumsum(np.abs(field) ** 2 * r)
    return np.interp(0.5 * light[-1], light, r + 0.5 * r_max / n)


def light_center(intensity, x, y, center, r_max):
    """Center (x, y) in m of the light within r_max of center."""
    w = np.where(np.hypot(x - center[0], y - center[1]) <= r_max, intensity, 0.0)
    return np.array([(w * x).sum(), (w * y).sum()]) / w.sum()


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

    M = int(cfg["aperture_grid_size"])
    axis = np.linspace(-D_a / 2, D_a / 2, M)
    light_a = (np.abs(aperture_field(cfg, mie=False)) ** 2).sum(axis=0)
    center_a = np.array([light_a.sum(axis=0) @ axis, light_a.sum(axis=1) @ axis]) / light_a.sum()

    ok = True

    def check(good, text):
        nonlocal ok
        ok &= bool(good)  # False for NaN
        print(f"{'PASS' if good else 'FAIL'} {text}")

    for j, (X, Y, Z) in enumerate(P, 1):
        defocus = 1 / Z - 1 / s
        center = np.array([-z * X / Z, -z * Y / Z])
        r_max = 0.5 * D_a * z * abs(defocus) + MARGIN

        found = half_light_radius(intensity, x, y, center, r_max)
        expected = half_light_radius_theory(lam, z, D_a, defocus, r_max)
        tol = TOL_RADIUS * expected + TOL_RADIUS_ABS
        check(abs(found - expected) <= tol,
              f"particle {j} at Z = {Z * 1e3:.1f} mm: half-light radius {found * 1e6:.2f} um, "
              f"expected {expected * 1e6:.2f} um (+- {tol * 1e6:.2f})")

        error = light_center(intensity, x, y, center, r_max) - center - center_a * z * defocus
        check(np.hypot(*error) <= TOL_POSITION,
              f"particle {j}: center {np.hypot(*error) * 1e6:.2f} um from the expected position "
              f"(tol {TOL_POSITION * 1e6:.1f})")

    ratio = intensity.sum() * dx * dy / (light_a.sum() * (axis[1] - axis[0]) ** 2)
    check(abs(ratio - 1) <= TOL_LIGHT,
          f"light on the sensor / light in the aperture = {ratio:.5f} (tol {TOL_LIGHT:g})")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
