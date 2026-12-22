# Basic example

Five spheres (radius 0.5 µm, wavelength 532 nm) a few millimetres apart,
illuminated by a plane wave along lab direction (1, 0, -1) and imaged by a
camera at (-0.212, 0, -0.212) m looking along (1, 0, 1), with f = 300 mm and
f/8. All settings and the lab-frame conventions are described in the comments
of `detscat.cfg`.

## Files

- `detscat.cfg`: simulation settings (laser, camera, particle file).
- `particles.dat`: particle types (DDSCAT data directory per type) and the
  particle list (type, wavelength, radius, orientation vectors a1 and a2,
  position in µm).

## DDSCAT data

The amplitude tables are not part of the repository. `particles.dat` expects
the DDSCAT output for the sphere type in `data/spheres/` at the project root
(`ddscat.par`, `*.fml`, ...). The `ddscat.par` must use `CMDFRM = 'LFRAME'`.

## Running

Paths in `detscat.cfg` and `particles.dat` are currently resolved relative to
the working directory, not to the files themselves, so run from `build/`:

```bash
cmake -S . -B build && cmake --build build -j
cd build && ./detscat ../examples/basic/detscat.cfg
```

The image is written to `build/test.pgm`.

## Current status: stops with a range error

Since lookups outside the DDSCAT tables became errors (Phase 1), this example
stops with "outside its DDSCAT table": the camera sees the cloud at
φ ≈ −86° (= 274°), while `data/spheres` covers only φ = 0°–90°. Before, the
amplitudes there were extrapolated from the φ = 0° and 2° planes. The image was
not meaningful anyway: the image distance comes from |camera position| < f
(−481 m, known issue 2). Phase 1 steps 1.4 (explicit focus distance) and
1.5/2.2 (DDSCAT data covering the camera direction) give the example valid
inputs again.
