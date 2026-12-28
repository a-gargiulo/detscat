#!/usr/bin/env python3
"""Compare detscat's aperture field with an independent evaluation of Eq. (11).

    eq11_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder>

Runs the scene and recomputes the scattered field on the aperture from scene.cfg, particles.dat
and the .fml table with NumPy only: every particle with its own distance and direction. Run it
from the repository root (ctest does). To stay simple it accepts only scenes with the laser
along +x, the camera looking along -z, and one particle type whose table has one case (sphere).

Tolerance: max|new - ref| <= 1e-7 * max|ref|. The phase k*rho is ~1e7 rad, so double precision
leaves ~1e-8.
"""
import argparse
import pathlib
import subprocess
import sys

import numpy as np

RTOL = 1e-7
C0, EPS0 = 299792458.0, 8.8541878128e-12


def read_cfg(path):
    cfg = {}
    for line in path.read_text().splitlines():
        line = line.split("#")[0]
        if "=" in line:
            key, value = (s.strip() for s in line.split("=", 1))
            cfg[key] = [float(v) for v in value[1:-1].split(",")] if value[0] == "[" else value
    return cfg


def read_particles(path):
    """Data folder of the only particle type, and the positions in m."""
    rows = [ln.split() for ln in path.read_text().splitlines()
            if ln.strip() and ln[0] not in "#$"]
    assert rows[0] == ["1"], "one particle type only"
    positions = np.array([[float(v) for v in row[-3:]] for row in rows[3:]]) * 1e-6
    assert len(positions) == int(rows[2][0])
    return pathlib.Path(rows[1][1]), positions


def read_fml(folder):
    """phi and theta grids in degrees and f[phi, theta, m, l]."""
    files = sorted(folder.glob("*.fml"))
    assert len(files) == 1, "one DDSCAT case only"
    lines = files[0].read_text().splitlines()
    start = next(i for i, ln in enumerate(lines) if "Re(f_11)" in ln) + 1
    d = np.array([[float(v) for v in ln.split()] for ln in lines[start:]])
    theta, phi = np.unique(d[:, 0]), np.unique(d[:, 1])
    d = d[np.lexsort((d[:, 0], d[:, 1]))].reshape(len(phi), len(theta), 10)
    f = np.empty((len(phi), len(theta), 2, 2), complex)
    f[..., 0, 0] = d[..., 2] + 1j * d[..., 3]
    f[..., 1, 0] = d[..., 4] + 1j * d[..., 5]
    f[..., 0, 1] = d[..., 6] + 1j * d[..., 7]
    f[..., 1, 1] = d[..., 8] + 1j * d[..., 9]
    return phi, theta, f


def bilinear(phi_grid, theta_grid, f, phi, theta):
    i = np.clip(np.searchsorted(phi_grid, phi) - 1, 0, len(phi_grid) - 2)
    j = np.clip(np.searchsorted(theta_grid, theta) - 1, 0, len(theta_grid) - 2)
    u = ((phi - phi_grid[i]) / (phi_grid[i + 1] - phi_grid[i]))[:, None, None]
    v = ((theta - theta_grid[j]) / (theta_grid[j + 1] - theta_grid[j]))[:, None, None]
    return ((1 - u) * ((1 - v) * f[i, j] + v * f[i, j + 1])
            + u * ((1 - v) * f[i + 1, j] + v * f[i + 1, j + 1]))


def aperture_field(cfg):
    """Eq. (11) on the aperture grid, in camera axes: array (3, M, M) as written by detscat."""
    assert cfg["light_source_direction"] == [1.0, 0.0, 0.0]
    assert cfg["camera_direction"] == [0.0, 0.0, -1.0]
    x_cam, y_cam, z_cam = np.array([[1.0, 0, 0], [0, -1.0, 0], [0, 0, -1.0]])

    k = 2 * np.pi / (float(cfg["wavelength_nm"]) * 1e-9)
    area = np.pi / 4 * (float(cfg["beam_diameter_mm"]) * 1e-3) ** 2
    power = float(cfg["pulse_energy_mj"]) * 1e-3 / (float(cfg["pulse_width_ns"]) * 1e-9)
    E0 = np.sqrt(2 * power / (area * C0 * EPS0))
    p = np.array([complex(*cfg["e01_coefficient"]), complex(*cfg["e02_coefficient"])])
    p /= np.linalg.norm(p)

    folder, positions = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    table = read_fml(folder)
    origin = positions.mean(axis=0)  # detscat's phase reference: the centroid

    D = float(cfg["focal_length_mm"]) * 1e-3 / float(cfg["f_number"])
    M = int(cfg["aperture_grid_size"])
    axis = np.linspace(-D / 2, D / 2, M)
    eta, xi = (a.ravel() for a in np.meshgrid(axis, axis, indexing="ij"))
    r_a = np.array(cfg["camera_center_position_m"]) + xi[:, None] * x_cam + eta[:, None] * y_cam

    E = np.zeros((M * M, 3), complex)
    for r_j in positions:
        d = r_a - r_j
        rho = np.sqrt((d ** 2).sum(axis=1))
        n = d / rho[:, None]
        theta, phi = np.arccos(n[:, 0]), np.arctan2(n[:, 2], n[:, 1])
        f = bilinear(*table, np.degrees(phi) % 360, np.degrees(theta))
        # phi_hat perpendicular to laser and n; theta_hat completes the right-handed set
        phi_hat = np.cross([1.0, 0, 0], n)
        phi_hat /= np.linalg.norm(phi_hat, axis=1)[:, None]
        theta_hat = np.cross(phi_hat, n)
        a = f @ p
        wave = E0 * np.exp(1j * k * ((r_j - origin)[0] + rho)) / (k * rho)
        E += wave[:, None] * (a[:, :1] * theta_hat + a[:, 1:] * phi_hat)

    E[xi ** 2 + eta ** 2 > (D / 2) ** 2] = 0
    return (E @ np.array([x_cam, y_cam, z_cam]).T).T.reshape(3, M, M)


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
    if run.returncode != 0:
        print(f"detscat failed (exit {run.returncode})")
        print((run.stdout + run.stderr)[-2000:])
        return 1

    new, ref = np.load(args.out / "aperture_field.npy"), aperture_field(read_cfg(scene_cfg))
    # Grid points on the pupil edge: inside or outside depends on round-off
    edge = (np.abs(new).max(axis=0) == 0) != (np.abs(ref).max(axis=0) == 0)
    rel = np.abs(new - ref)[:, ~edge].max() / np.abs(ref).max()
    ok = rel <= RTOL and edge.sum() <= 8  # False for NaN
    print(f"{'PASS' if ok else 'FAIL'} aperture field vs Eq. (11): max|diff|/max|ref| = "
          f"{rel:.3e} (tol {RTOL:g}), {edge.sum()} edge points skipped")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
