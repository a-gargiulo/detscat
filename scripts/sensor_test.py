#!/usr/bin/env python3
"""Check the camera image: the energy on every sensor pixel.

    sensor_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

Runs the scene and checks that
- image.npy is what an independent calculation gives from intensity.npy: the light of every FFT
  point is divided among the pixels by the area they share, times 1/2 c eps0 and the pulse length,
  and the image is turned by 180 degrees,
- its sum is the energy of the light that falls on the sensor,
- image.pgm (linear) and image_sqrt.pgm (square root) show image.npy, brightest pixel 255,
- the log warns if, and only if, the FFT points are larger than the pixels,
- if the scene has one particle, the brightest pixel is where a real photo would show it. This
  does not use intensity.npy, so it also checks which way the image is turned.
Run it from the repository root (ctest does).

Tolerance: 1e-12 of the brightest pixel, and 1e-12 of the energy (rounding only).
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import read_cfg, read_particles  # noqa: E402
from preview_test import image_offset, read_pgm  # noqa: E402

TOL = 1e-12
C, EPS0 = 299792458.0, 8.8541878188e-12


def shared_length(n_pixels, size, n_points, d):
    """Matrix (n_pixels, n_points): length in m shared by each pixel and each FFT point."""
    edges = np.linspace(-size / 2, size / 2, n_pixels + 1)[:, None]
    center = (np.arange(n_points) - n_points // 2) * d
    return np.clip(np.minimum(edges[1:], center + d / 2) - np.maximum(edges[:-1], center - d / 2),
                   0.0, None)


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
    if run.returncode != 0:
        print(f"FAIL detscat stopped (exit {run.returncode})")
        print(log[-2000:])
        return 1

    cfg = read_cfg(scene_cfg)
    f, s = float(cfg["focal_length_mm"]) * 1e-3, float(cfg["focus_distance_m"])
    size_x, size_y = (float(cfg[f"sensor_{k}_mm"]) * 1e-3 for k in ("width", "height"))
    n_u, n_v = (int(cfg[f"sensor_resolution_{k}_px"]) for k in "xy")
    n, m = int(cfg["fft_grid_size"]), int(cfg["aperture_grid_size"])
    # Goodman, Eq. (5-27); not from the log, which has only 6 digits
    d = (float(cfg["wavelength_nm"]) * 1e-9 * f * s / (s - f)
         / (n * f / float(cfg["f_number"]) / (m - 1)))

    ok = True

    def check(good, text):
        nonlocal ok
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} {text}")

    intensity, image = np.load(args.out / "intensity.npy"), np.load(args.out / "image.npy")
    check(image.shape == (n_v, n_u), f"shape {image.shape}, expected {(n_v, n_u)}")
    if not ok:
        return 1

    to_joule = 0.5 * C * EPS0 * float(cfg["pulse_width_ns"]) * 1e-9
    shared_x, shared_y = shared_length(n_u, size_x, n, d), shared_length(n_v, size_y, n, d)
    expected = (to_joule * shared_y @ intensity @ shared_x.T)[::-1, ::-1]
    diff = np.abs(image - expected).max()
    check(diff <= TOL * expected.max(), f"pixels: max|diff| = {diff:.1e} J, brightest "
                                        f"{expected.max():.3e} J (tol {TOL:g})")
    on_sensor = to_joule * shared_y.sum(axis=0) @ intensity @ shared_x.sum(axis=0)
    check(abs(image.sum() - on_sensor) <= TOL * on_sensor,
          f"energy: {image.sum():.6e} J, on the sensor {on_sensor:.6e} J")

    share = image / image.max() if image.max() > 0 else image
    for name, values in (("image.pgm", share), ("image_sqrt.pgm", np.sqrt(share))):
        gray = (255.0 * values).astype(np.uint8)
        try:
            check(np.array_equal(read_pgm(args.out / name), gray), f"{name} shows image.npy")
        except ValueError as e:
            check(False, e)

    p_x, p_y = size_x / n_u, size_y / n_v
    coarse = max(d / p_x, d / p_y)
    warning = re.search(r"FFT points are larger than the sensor pixels.*fft_grid_size >= (\d+)", log)
    if coarse > 1:
        needed = int(np.ceil(coarse * n))
        check(warning and int(warning[1]) == needed, f"warning: fft_grid_size >= {needed} needed")
    else:
        check(not warning, "no warning, FFT points are smaller than the pixels")

    _, _, r = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    if len(r) == 1:
        to_right, to_top = image_offset(cfg)
        # Pixel v, u covers v ... v + 1 and u ... u + 1 pixels from the top left corner
        where = (int(n_v / 2 - to_top / p_y), int(n_u / 2 + to_right / p_x))
        found = tuple(int(k) for k in np.unravel_index(image.argmax(), image.shape))
        check(found == where, f"brightest pixel (row, column) {found}, expected {where}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
