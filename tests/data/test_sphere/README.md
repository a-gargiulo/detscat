# `test_sphere`: Small sphere for the test suite

Default scattering table for the test scenes (plan step 0.3) and for the optical-theorem (1.5), translation, field-of-view and defocus tests (1.7–1.8). Copied to `detscat/tests/data/test_sphere/`.

## Target and material

- Shape: sphere (`ELLIPSOID` with equal axes), 24 dipoles across.
- a_eff = 0.25 µm (equal-volume radius); 7208 dipoles; d/a_eff = 0.083450, d = 20.86 nm.
- x = k a_eff = 2.95262; |m|kd = 0.3277 (< 0.5).
- Refractive index m = 1.33 + 0.01i (file `m1.33_0.01`), ambient n = 1.

## Illumination and frame

- λ = 0.532 µm, incidence along x of the DDSCAT lab frame.
- ê01 = (0, 1, 0) = y, IORTH = 2 (second polarization ê02 = z).
- `CMDFRM = 'LFRAME'`: scattering angles in the lab frame, θ from +x, φ = atan2(k_z, k_y).

## Scattering directions

- θ = 0–180° in 2° steps (91 values).
- φ planes: 0–360° in 4° steps (NPLANES = 91, last plane duplicates φ = 0).
- 8281 directions per orientation.

## Orientations

`ddscat.par`: β `0.    0.   1`, Θ `0.    0.   1`, Φ `0.    0.   1` (DDSCAT `orient.f90`: β and Φ at interval midpoints; Θ uniform in cos Θ, endpoints included for odd NTHETA, midpoints for even). Values from the `.fml` headers:

| file | β (°) | Θ (°) | Φ (°) |
|---|---|---|---|
| `w000r000k000` | 0 | 0 | 0 |

## Solver

`PBCGS2`, `GPFAFT`, `GKDLDR`, TOL = 1.00e-5, no near field, no torques.

## Checks (2026-12-21)

- φ = 0° and φ = 360° planes identical (max |Δf| = 1.5e-15).
- Optical theorem at φ = 0: 4 Im f11(0)/x² = 4 Im f22(0)/x² = 1.7192 = Q_ext (.sca).
- Sphere φ structure: residual 0.16 % of max|f11|.
- Against Mie (numpy BHMIE, x = 2.95262): Q_ext 1.7192 vs 1.7237; amplitudes within 0.5 % of max|S|.
- Verified mapping (LFRAME, ê01 = y): f11 = iS₂ cos φ, f12 = iS₂ sin φ, f22 = iS₁ cos φ, f21 = −iS₁ sin φ.

## Provenance

- DDSCAT 7.3.4 [25.05.05], built in `~/Development/ddscat/src` with mpif90 (gfortran 16.2.1), `-O2 -fopenmp`, double precision.
- **Modified:** `MXSCA = 50000` in `src/DDSCAT.f90:791` (stock 10000). This run (8281 directions) would also fit the stock limit.
- With `-fopenmp` the fixed-size arrays of `SUBROUTINE DDSCAT` are on the stack, so the binary segfaults at start without `ulimit -s unlimited`. Run with `~/Development/ddscat/run_ddscat.sh` (sets the stack, `OMP_STACKSIZE`, writes `run_info.txt` and `ddscat.out`).
- Run settings (`run_info.txt`):

```
start    2026-12-21T10:30:01-05:00
host     arch
binary   /home/aldo-gargiulo/Development/ddscat/src/ddscat
MXSCA    MXSCA=50000
NP       1
threads  8 (OMP_STACKSIZE=512M)
end      2026-12-21T10:30:06-05:00  (5 s, exit 0)
```

- Original: `~/Development/ddscat/cases/test_sphere/`. Do not edit the DDSCAT files; rerun instead.

## Files

- `ddscat.par`: input. `m1.33_0.01`: refractive index table.
- `w000r000k*.fml` (1): amplitude matrices f_ml(θ, φ), the table detscat reads.
- `w000r000k*.sca` (1): efficiencies (Q_ext per polarization, used by the optical-theorem test) and Mueller elements.
- In `cases/` only: `ddscat.log_000`, `ddscat.out`, `run_info.txt`, `qtable`, `qtable2`, `mtable`, `target.out`, `w000r000.avg`.
