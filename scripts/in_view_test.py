#!/usr/bin/env python3
"""Check that particles outside the camera's view are left out, and only those.

    in_view_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder> \\
                    --left-out 2 3 5

Runs the scene and checks that
- the log names exactly the particles given with --left-out (numbers as in particles.dat),
- the image is the same as in a second run without these particles in particles.dat, or black if
  all particles are left out.
The scene comment says why each particle is in or out of view. Run it from the repository root
(ctest does).

Tolerance: max|difference| <= 1e-9 max|image|. Only the phase reference (centroid of all particles)
differs between the two runs.
"""
import argparse
import pathlib
import re
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ in scripts/
import numpy as np  # noqa: E402
from preview_test import read_pgm  # noqa: E402

RTOL = 1e-9


def run(detscat, cfg, out):
    """Image, numbers of the particles left out, and the log. Exits if detscat fails."""
    out.mkdir(parents=True, exist_ok=True)
    p = subprocess.run([str(detscat), "-o", str(out), str(cfg)], capture_output=True, text=True)
    log = p.stdout + p.stderr
    if p.returncode != 0:
        print(f"FAIL detscat stopped (exit {p.returncode})")
        print(log[-2000:])
        sys.exit(1)
    left_out = [int(n) for n in re.findall(r"Particle (\d+) is outside the camera's view", log)]
    return np.load(out / "intensity.npy"), left_out, log


def without(particles, left_out):
    """Text of particles.dat without the given particles (counted from 1)."""
    lines, rows = particles.splitlines(), []
    for i, line in enumerate(lines):
        if line.strip() and line[0] not in "#$":
            rows.append(i)
    # Rows: number of types, one type, number of particles, particles
    count, first = rows[2], rows[3:]
    lines[count] = str(int(lines[count]) - len(left_out))
    drop = {first[n - 1] for n in left_out}
    return "\n".join(line for i, line in enumerate(lines) if i not in drop) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--detscat", required=True, type=pathlib.Path)
    ap.add_argument("--scene", required=True, type=pathlib.Path)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    ap.add_argument("--left-out", required=True, type=int, nargs="+")
    args = ap.parse_args()

    cfg = (args.scene / "scene.cfg").read_text()
    key = r"(particles_definition_file\s*=\s*)(\S+)"
    particles = pathlib.Path(re.search(key, cfg)[2]).read_text()
    n_particles = len(re.findall(r"^sphere .*\d$", particles, re.M))
    image, found, log = run(args.detscat, args.scene / "scene.cfg", args.out)

    ok = found == args.left_out
    print(f"{'PASS' if ok else 'FAIL'} left out: {found}, expected {args.left_out}")

    if len(args.left_out) == n_particles:
        good = image.max() == 0 and "All particles are outside the camera's view" in log
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} black image and a warning")
        good = read_pgm(args.out / "intensity.pgm").max() == 0
        ok &= bool(good)
        print(f"{'PASS' if good else 'FAIL'} intensity.pgm is black")
        return 0 if ok else 1

    summary = f"{len(args.left_out)} of {n_particles} particles are outside the camera's view"
    good = summary in log
    ok &= good
    print(f"{'PASS' if good else 'FAIL'} log: '{summary}'")

    second = args.out / "without"
    second.mkdir(parents=True, exist_ok=True)
    (second / "particles.dat").write_text(without(particles, args.left_out))
    (second / "scene.cfg").write_text(
        re.sub(key, lambda m: m[1] + str(second / "particles.dat"), cfg))
    expected, found, log = run(args.detscat, second / "scene.cfg", second)

    good = not found and "outside the camera's view" not in log
    ok &= good
    print(f"{'PASS' if good else 'FAIL'} second run: no particle left out")
    rel = np.abs(image - expected).max() / expected.max()
    good = rel <= RTOL  # False for NaN
    ok &= bool(good)
    print(f"{'PASS' if good else 'FAIL'} image as without these particles: "
          f"max|diff|/max = {rel:.1e} (tol {RTOL:g})")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
