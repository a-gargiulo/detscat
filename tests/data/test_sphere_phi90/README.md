# `test_sphere_phi90`: Small sphere, φ planes 0–88° only

Same target and solve as `test_sphere`, but only φ = 0–88°, like the old `data/spheres`. The table-adequacy check (plan step 2.2) must reject it for a camera that needs directions outside that range. Copied to `detscat/tests/data/test_sphere_phi90/`.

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
- φ planes: 0–88° in 4° steps (NPLANES = 23).
- 2093 directions per orientation.

## Orientations

`ddscat.par`: β `0.    0.   1`, Θ `0.    0.   1`, Φ `0.    0.   1` (DDSCAT `orient.f90`: β and Φ at interval midpoints; Θ uniform in cos Θ, endpoints included for odd NTHETA, midpoints for even). Values from the `.fml` headers:

| file | β (°) | Θ (°) | Φ (°) |
|---|---|---|---|
| `w000r000k000` | 0 | 0 | 0 |

## Solver

`PBCGS2`, `GPFAFT`, `GKDLDR`, TOL = 1.00e-5, no near field, no torques.

## Checks (2026-12-21)

- Identical to `test_sphere` on all 2093 shared directions (max |Δf| = 2.7e-17).
- Optical theorem: Q_ext = 1.7192, both polarizations.

## Provenance

- DDSCAT 7.3.4 [25.05.05], built in `~/Development/ddscat/src` with mpif90 (gfortran 16.2.1), `-O2 -fopenmp`, double precision.
- **Modified:** `MXSCA = 50000` in `src/DDSCAT.f90:791` (stock 10000). This run (2093 directions) would also fit the stock limit.
- With `-fopenmp` the fixed-size arrays of `SUBROUTINE DDSCAT` are on the stack, so the binary segfaults at start without `ulimit -s unlimited`. Run with `~/Development/ddscat/run_ddscat.sh` (sets the stack, `OMP_STACKSIZE`, writes `run_info.txt` and `ddscat.out`).
- Run settings (`run_info.txt`):

```
start    2026-12-21T10:35:31-05:00
host     arch
binary   /home/aldo-gargiulo/Development/ddscat/src/ddscat
MXSCA    MXSCA=50000
NP       1
threads  8 (OMP_STACKSIZE=512M)
end      2026-12-21T10:35:35-05:00  (4 s, exit 0)
```

- Original: `~/Development/ddscat/cases/test_sphere_phi90/`. Do not edit the DDSCAT files; rerun instead.

## Files

- `ddscat.par`: input. `m1.33_0.01`: refractive index table.
- `w000r000k*.fml` (1): amplitude matrices f_ml(θ, φ), the table detscat reads.
- `w000r000k*.sca` (1): efficiencies (Q_ext per polarization, used by the optical-theorem test) and Mueller elements.
- In `cases/` only: `ddscat.log_000`, `ddscat.out`, `run_info.txt`, `qtable`, `qtable2`, `mtable`, `target.out`, `w000r000.avg`.
