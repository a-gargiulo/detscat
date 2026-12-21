# `test_spheroid_nth2`: Small oblate spheroid, even NTHETA (2)

Orientation tests (plan step 1.6), even NTHETA: Θ at the midpoints in cos Θ. Copied to `detscat/tests/data/test_spheroid_nth2/`.

## Target and material

- Shape: oblate spheroid (`ELLIPSOID`, axes 30 : 20 : 30 dipoles along target x, y, z = a1, a2, a3); symmetry axis along a2, aspect ratio 1.5.
- a_eff = 0.25 µm (equal-volume radius); 9368 dipoles; d/a_eff = 0.076468, d = 19.12 nm.
- x = k a_eff = 2.95262; |m|kd = 0.3003 (< 0.5).
- Refractive index m = 1.33 + 0.01i (file `m1.33_0.01`), ambient n = 1.

## Illumination and frame

- λ = 0.532 µm, incidence along x of the DDSCAT lab frame.
- ê01 = (0, 1, 0) = y, IORTH = 2 (second polarization ê02 = z).
- `CMDFRM = 'LFRAME'`: scattering angles in the lab frame, θ from +x, φ = atan2(k_z, k_y).

## Scattering directions

- θ = 0–180° in 10° steps (19 values).
- φ planes: 0–360° in 10° steps (NPLANES = 37, last plane duplicates φ = 0).
- 703 directions per orientation.

## Orientations

`ddscat.par`: β `-30.    150.0   3`, Θ `0.     90.0   2`, Φ `-45.     135.0   2` (DDSCAT `orient.f90`: β and Φ at interval midpoints; Θ uniform in cos Θ, endpoints included for odd NTHETA, midpoints for even). Values from the `.fml` headers:

| file | β (°) | Θ (°) | Φ (°) |
|---|---|---|---|
| `w000r000k000` | 0 | 41.41 | 0 |
| `w000r000k001` | 0 | 41.41 | 90 |
| `w000r000k002` | 60 | 41.41 | 0 |
| `w000r000k003` | 60 | 41.41 | 90 |
| `w000r000k004` | 120 | 41.41 | 0 |
| `w000r000k005` | 120 | 41.41 | 90 |
| `w000r000k006` | 0 | 75.522 | 0 |
| `w000r000k007` | 0 | 75.522 | 90 |
| `w000r000k008` | 60 | 75.522 | 0 |
| `w000r000k009` | 60 | 75.522 | 90 |
| `w000r000k010` | 120 | 75.522 | 0 |
| `w000r000k011` | 120 | 75.522 | 90 |

## Solver

`PBCGS2`, `GPFAFT`, `GKDLDR`, TOL = 1.00e-5, no near field, no torques.

## Checks (2026-12-21)

- Header angles as planned: Θ = acos(0.75) = 41.41°, acos(0.25) = 75.52° (table below).
- Optical theorem for every orientation and both polarizations (worst 1.4e-4, print precision).
- Φ 0 ↔ 90 swaps JO1 and JO2; β 60 and 120 give equal Q_ext.
- Same harmless gfortran underflow note as `test_spheroid_nth3`; no NaN, Inf or denormal values.

## Provenance

- DDSCAT 7.3.4 [25.05.05], built in `~/Development/ddscat/src` with mpif90 (gfortran 16.2.1), `-O2 -fopenmp`, double precision.
- **Modified:** `MXSCA = 50000` in `src/DDSCAT.f90:791` (stock 10000). This run (703 directions) would also fit the stock limit.
- With `-fopenmp` the fixed-size arrays of `SUBROUTINE DDSCAT` are on the stack, so the binary segfaults at start without `ulimit -s unlimited`. Run with `~/Development/ddscat/run_ddscat.sh` (sets the stack, `OMP_STACKSIZE`, writes `run_info.txt` and `ddscat.out`).
- Run settings (`run_info.txt`):

```
start    2026-12-21T17:41:17-05:00
host     arch
binary   /home/aldo-gargiulo/Development/ddscat/src/ddscat
MXSCA    MXSCA=50000
NP       1
threads  8 (OMP_STACKSIZE=512M)
end      2026-12-21T17:41:26-05:00  (9 s, exit 0)
```

- Original: `~/Development/ddscat/cases/test_spheroid_nth2/`. Do not edit the DDSCAT files; rerun instead.

## Files

- `ddscat.par`: input. `m1.33_0.01`: refractive index table.
- `w000r000k*.fml` (12): amplitude matrices f_ml(θ, φ), the table detscat reads.
- `w000r000k*.sca` (12): efficiencies (Q_ext per polarization, used by the optical-theorem test) and Mueller elements.
- In `cases/` only: `ddscat.log_000`, `ddscat.out`, `run_info.txt`, `qtable`, `qtable2`, `mtable`, `target.out`, `w000r000.avg`.
