#!/usr/bin/env python3
"""Check that the preview intensity.pgm looks like a real photo: upright and not mirrored.

    preview_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

The scene has one particle in focus, away from the camera axis. Its spot must be in the right
direction from the center of intensity.pgm, at the distance given by the magnification z/s.
"Up" and "right" are worked out here from the world axes, not with the camera axes of the code:
up is camera_up (default: world y), right is what somebody behind the camera sees on their right. The image on the
sensor (intensity.npy) is rotated by 180 degrees. Run it from the repository root (ctest does).

Tolerance: 1 pixel in each direction.
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from eq11_test import read_cfg, read_particles  # noqa: E402

TOL = 1.0  # pixels


def read_pgm(path):
    """8-bit binary PGM as written by detscat (no comments); row 0 is the top."""
    magic, size, max_value, pixels = path.read_bytes().split(b"\n", 3)
    n_x, n_y = map(int, size.split())
    if (magic, max_value) != (b"P5", b"255") or len(pixels) != n_x * n_y:
        raise ValueError(f"{path}: {len(pixels)} bytes of pixels for {n_x} x {n_y}")
    return np.frombuffer(pixels, np.uint8).reshape(n_y, n_x)


def image_offset(cfg):
    """Where the only particle of the scene appears in a real photo: distance to the right of and
    above the center, in m on the sensor."""
    f, s = float(cfg["focal_length_mm"]) * 1e-3, float(cfg["focus_distance_m"])
    z = f * s / (s - f)
    forward = np.array(cfg["camera_direction"]) / np.linalg.norm(cfg["camera_direction"])
    right = np.cross(forward, cfg.get("camera_up", [0.0, 1.0, 0.0]))
    right /= np.linalg.norm(right)
    up = np.cross(right, forward)

    _, _, r = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    assert len(r) == 1, "one particle only"
    p = r[0] - np.array(cfg["camera_center_position_m"])
    return tuple(z * (p @ e) / (p @ forward) for e in (right, up))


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
    dx, dy = map(float, spacing.groups())

    to_right, to_top = image_offset(read_cfg(scene_cfg))
    assert min(abs(to_right / dx), abs(to_top / dy)) > 10, "particle too close to an axis"

    try:
        image = read_pgm(args.out / "intensity.pgm")
    except ValueError as e:
        print(f"FAIL {e}")
        return 1
    n_y, n_x = image.shape
    # Reversing the raw image moves the axis from index N // 2 to N - 1 - N // 2.
    expected = (n_y - 1 - n_y // 2 - to_top / dy, n_x - 1 - n_x // 2 + to_right / dx)
    found = np.argwhere(image == image.max()).mean(axis=0)
    good = bool(np.all(np.abs(found - expected) <= TOL))
    print(f"{'PASS' if good else 'FAIL'} spot in row {found[0]:.1f}, column {found[1]:.1f} of "
          f"{n_y} x {n_x}; expected row {expected[0]:.1f}, column {expected[1]:.1f} (+- {TOL:g})")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
