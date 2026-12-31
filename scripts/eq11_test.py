#!/usr/bin/env python3
"""Compare detscat's aperture field with an independent evaluation of Eq. (11).

    eq11_test.py --detscat build/detscat --scene tests/scenes/<name> --out <folder> [--mie]

Runs the scene and recomputes the scattered field on the aperture from scene.cfg, particles.dat
and the .fml table with NumPy only: every particle with its own distance and direction. Run it
from the repository root (ctest does). To stay simple it accepts only scenes with one particle
type whose table has one case (sphere).

With --mie the table is not used at all: the scattering of each sphere comes from Mie theory
(Bohren & Huffman 1983, ch. 4). This also checks the DDSCAT data and how the code interprets
them: sign and phase of f_ml, polarization axes, directions, time convention.

Tolerance on max|new - ref| / max|ref|: 1e-7 for the table (the phase k*rho is ~1e7 rad, so
double precision leaves ~1e-8), and 3e-2 for Mie. That is the error of the DDSCAT table itself:
compared directly with Mie, without detscat, the test_sphere table (24 dipoles across) is off by
2.7 % at theta = 90 deg and 1.2 % at 50 deg (0.5 % of the forward amplitude).
"""
import argparse
import pathlib
import subprocess
import sys

import numpy as np

RTOL_TABLE = 1e-7
RTOL_MIE = 3e-2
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
    """Data folder of the only particle type, radii and positions in m."""
    rows = [ln.split() for ln in path.read_text().splitlines()
            if ln.strip() and ln[0] not in "#$"]
    assert rows[0] == ["1"], "one particle type only"
    radii = np.array([float(row[2]) for row in rows[3:]]) * 1e-6
    positions = np.array([[float(v) for v in row[-3:]] for row in rows[3:]]) * 1e-6
    assert len(positions) == int(rows[2][0])
    return pathlib.Path(rows[1][1]), radii, positions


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


def table_amplitude(table, n, p):
    """k * rho * e^{-ik rho} * E_s / E0 for directions n, from f_ml (DDSCAT guide, Eq. 70)."""
    theta, phi = np.arccos(n[:, 0]), np.arctan2(n[:, 2], n[:, 1])
    a = bilinear(*table, np.degrees(phi) % 360, np.degrees(theta)) @ p
    # phi_hat perpendicular to laser and n; theta_hat completes the right-handed set
    phi_hat = np.cross([1.0, 0, 0], n)
    phi_hat /= np.linalg.norm(phi_hat, axis=1)[:, None]
    theta_hat = np.cross(phi_hat, n)
    return a[:, :1] * theta_hat + a[:, 1:] * phi_hat


def mie_s1_s2(x, m, mu):
    """Bohren & Huffman S1, S2 at mu = cos(theta), for size parameter x, relative index m."""
    n_max = int(x + 4 * x ** (1 / 3) + 2)
    # Logarithmic derivative D_n(mx) by downward recurrence (Eq. 4.89)
    n_start = int(max(n_max, abs(m * x))) + 16
    D = np.zeros(n_start + 1, complex)
    for n in range(n_start, 0, -1):
        D[n - 1] = n / (m * x) - 1 / (D[n] + n / (m * x))
    psi_prev, psi = np.cos(x), np.sin(x)      # psi_{-1}, psi_0
    chi_prev, chi = -np.sin(x), np.cos(x)     # xi = psi - i chi
    pi_prev, pi = np.zeros_like(mu), np.ones_like(mu)
    S1, S2 = np.zeros_like(mu, complex), np.zeros_like(mu, complex)
    for n in range(1, n_max + 1):
        psi_prev, psi = psi, (2 * n - 1) / x * psi - psi_prev
        chi_prev, chi = chi, (2 * n - 1) / x * chi - chi_prev
        xi_prev, xi = psi_prev - 1j * chi_prev, psi - 1j * chi
        da, db = D[n] / m + n / x, D[n] * m + n / x
        a = (da * psi - psi_prev) / (da * xi - xi_prev)   # Eq. 4.88
        b = (db * psi - psi_prev) / (db * xi - xi_prev)
        tau = n * mu * pi - (n + 1) * pi_prev
        c = (2 * n + 1) / (n * (n + 1))
        S1 += c * (a * pi + b * tau)                      # Eq. 4.74
        S2 += c * (a * tau + b * pi)
        pi_prev, pi = pi, ((2 * n + 1) * mu * pi - (n + 1) * pi_prev) / n
    return S1, S2


def mie_amplitude(k, radius, m, n, p):
    """Same quantity as table_amplitude, from Mie theory (B&H Eq. 3.12: e^{ikr} / (-ikr))."""
    E_i = p[0] * np.array([0, 1.0, 0]) + p[1] * np.array([0, 0, 1.0])
    par_i = n * [0, 1, 1]                                 # in the scattering plane, _|_ laser
    par_i /= np.linalg.norm(par_i, axis=1)[:, None]
    perp = np.cross(par_i, [1.0, 0, 0])                   # same for both waves
    par_s = np.cross(n, perp)                             # perp = par_s x n
    S1, S2 = mie_s1_s2(k * radius, m, n[:, 0])
    return 1j * ((S2 * (par_i @ E_i))[:, None] * par_s + (S1 * (perp @ E_i))[:, None] * perp)


def read_refractive_index(folder):
    """Relative index from the .fml header line ' n= ( 1.3300 ,  0.0100),  eps.= ...'."""
    for line in next(folder.glob("*.fml")).read_text().splitlines():
        if line.strip().startswith("n= ("):
            return complex(*(float(v) for v in line.split("(")[1].split(")")[0].split(",")))
    raise ValueError("no refractive index in the .fml header")


def camera_axes(cfg):
    """Unit vectors x_cam, y_cam (down) and z_cam (viewing direction), as rows."""
    z_cam = np.array(cfg["camera_direction"]) / np.linalg.norm(cfg["camera_direction"])
    down = -np.array(cfg.get("camera_up", [0.0, 1.0, 0.0]))
    y_cam = down - (down @ z_cam) * z_cam
    y_cam /= np.linalg.norm(y_cam)
    return np.array([np.cross(y_cam, z_cam), y_cam, z_cam])


def aperture_field(cfg, mie):
    """Eq. (11) on the aperture grid, in camera axes: array (3, M, M) as written by detscat."""
    # Laser frame as rows: laser, y (or z, if the laser is along y) perpendicular to it, and their
    # cross product. With Mie, any choice perpendicular to the laser gives the same field.
    n_i = np.array(cfg["light_source_direction"]) / np.linalg.norm(cfg["light_source_direction"])
    y_l = np.array([0, 0, 1.0]) if abs(n_i[1]) > 0.9999999 else np.array([0, 1.0, 0])
    y_l -= (y_l @ n_i) * n_i
    y_l /= np.linalg.norm(y_l)
    R = np.array([n_i, y_l, np.cross(n_i, y_l)])

    x_cam, y_cam, z_cam = camera_axes(cfg)

    k = 2 * np.pi / (float(cfg["wavelength_nm"]) * 1e-9)
    area = np.pi / 4 * (float(cfg["beam_diameter_mm"]) * 1e-3) ** 2
    power = float(cfg["pulse_energy_mj"]) * 1e-3 / (float(cfg["pulse_width_ns"]) * 1e-9)
    E0 = np.sqrt(2 * power / (area * C0 * EPS0))
    pol = np.array(cfg["polarization_vector"]) + 1j * np.array(
        cfg.get("polarization_vector_imag", [0.0, 0.0, 0.0]))
    p = (R @ pol)[1:]
    p /= np.linalg.norm(p)

    folder, radii, positions = read_particles(pathlib.Path(cfg["particles_definition_file"]))
    table, m = read_fml(folder), read_refractive_index(folder)
    origin = positions.mean(axis=0)  # detscat's phase reference: the centroid

    D = float(cfg["focal_length_mm"]) * 1e-3 / float(cfg["f_number"])
    M = int(cfg["aperture_grid_size"])
    axis = np.linspace(-D / 2, D / 2, M)
    eta, xi = (a.ravel() for a in np.meshgrid(axis, axis, indexing="ij"))
    r_a = np.array(cfg["camera_center_position_m"]) + xi[:, None] * x_cam + eta[:, None] * y_cam

    E = np.zeros((M * M, 3), complex)
    for r_j, radius in zip(positions, radii):
        d = r_a - r_j
        rho = np.sqrt((d ** 2).sum(axis=1))
        n = d @ R.T / rho[:, None]  # in the laser frame, like the amplitude a
        a = mie_amplitude(k, radius, m, n, p) if mie else table_amplitude(table, n, p)
        E += (E0 * np.exp(1j * k * ((r_j - origin) @ n_i + rho)) / (k * rho))[:, None] * (a @ R)

    E[xi ** 2 + eta ** 2 > (D / 2) ** 2] = 0
    return (E @ np.array([x_cam, y_cam, z_cam]).T).T.reshape(3, M, M)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--detscat", required=True, type=pathlib.Path)
    ap.add_argument("--scene", required=True, type=pathlib.Path)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    ap.add_argument("--mie", action="store_true", help="Mie theory instead of the table")
    args = ap.parse_args()

    args.out.mkdir(parents=True, exist_ok=True)
    scene_cfg = args.scene / "scene.cfg"
    run = subprocess.run([str(args.detscat), "-o", str(args.out), str(scene_cfg)],
                         capture_output=True, text=True)
    if run.returncode != 0:
        print(f"detscat failed (exit {run.returncode})")
        print((run.stdout + run.stderr)[-2000:])
        return 1

    new = np.load(args.out / "aperture_field.npy")
    ref = aperture_field(read_cfg(scene_cfg), args.mie)
    # Grid points on the pupil edge: inside or outside depends on round-off
    edge = (np.abs(new).max(axis=0) == 0) != (np.abs(ref).max(axis=0) == 0)
    rel = np.abs(new - ref)[:, ~edge].max() / np.abs(ref).max()
    rtol = RTOL_MIE if args.mie else RTOL_TABLE
    ok = rel <= rtol and edge.sum() <= 8  # False for NaN
    # Mean factor between the two fields: 1 if amplitude and phase agree
    factor = np.vdot(ref[:, ~edge], new[:, ~edge]) / np.vdot(ref[:, ~edge], ref[:, ~edge])
    print(f"{'PASS' if ok else 'FAIL'} aperture field vs {'Mie' if args.mie else 'Eq. (11)'}: "
          f"max|diff|/max|ref| = {rel:.3e} (tol {rtol:g}), mean amplitude ratio "
          f"{abs(factor):.5f}, phase {np.angle(factor):+.5f} rad, {edge.sum()} edge points skipped")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
