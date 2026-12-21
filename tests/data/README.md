# Test data: small DDSCAT tables

Small DDSCAT runs for `ctest`, so the tests do not need the large tables in `data/` (git-ignored).
Each folder has its own `README.md` with the target, grids, orientations, checks and provenance.

| Folder | Target | Directions | Orientations | Used for |
|---|---|---|---|---|
| `test_sphere` | sphere, a_eff 0.25 µm, x = 2.95 | θ 2°, φ 0–360° in 4° | 1 | test scenes (0.3), optical theorem (1.5), translation, FOV, defocus (1.7–1.8) |
| `test_sphere_phi90` | same as `test_sphere` | θ 2°, φ 0–88° in 4° | 1 | table-adequacy check must reject it (2.2) |
| `test_spheroid_nth3` | oblate spheroid 30:20:30 dipoles, a_eff 0.25 µm | θ 10°, φ 0–360° in 10° | 18 (β 0/60/120, Θ 0/60/90, Φ 0/90) | rotations (1.2), orientations with odd NTHETA (1.6) |
| `test_spheroid_nth2` | same spheroid | θ 10°, φ 0–360° in 10° | 12 (β 0/60/120, Θ 41.41/75.52, Φ 0/90) | orientations with even NTHETA (1.6) |

Common to all: λ = 0.532 µm, m = 1.33 + 0.01i, ambient n = 1, `CMDFRM = 'LFRAME'`,
ê01 = (0, 1, 0), IORTH = 2, |m|kd ≈ 0.30–0.33. Step numbers refer to `docs/notes/C_CODE_PLAN.md`.

Each folder holds `ddscat.par`, the refractive-index file, the `.fml` (amplitude matrices) and
`.sca` (efficiencies, Q_ext per polarization) files. Logs, `target.out` and `.avg` files stay
with the original runs in `~/Development/ddscat/cases/<name>/`.

Rules:
- Do not edit these files. To change a table, edit `ddscat.par` in the original case, rerun
  DDSCAT there, and copy the results here again.
- Paths in `ddscat.par` (the refractive-index file) are relative to the run folder.
