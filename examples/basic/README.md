# Basic example

Five spheres (radius 0.5 µm, wavelength 532 nm) within 1.3 mm of the lab origin,
illuminated by a plane wave along lab direction (1, 0, -1) and imaged by a
camera at (-0.4243, 0, -0.4243) m looking along (1, 0, 1), focused at 0.6 m (the
lab origin), with f = 300 mm and f/8. All settings and the lab-frame conventions are described in the comments
of `detscat.cfg`.

## Files

- `detscat.cfg`: simulation settings (laser, camera, particle file).
- `particles.dat`: particle types (DDSCAT data directory per type) and the
  particle list (type, wavelength, radius, orientation vectors a1 and a2,
  position in µm).

## DDSCAT data

The amplitude tables are not part of the repository. `particles.dat` expects
the DDSCAT output for the sphere type in `data/sphere_a0.50_532nm/` at the
project root (`ddscat.par`, `*.fml`, ...): a sphere of radius 0.5 µm at 532 nm.
The `ddscat.par` must use `CMDFRM = 'LFRAME'`, `IORTH = 2` and `NAMBIENT = 1`, and
its scattering planes must cover the camera direction, here φ ≈ −90° (= 270°);
otherwise the run stops with "outside its DDSCAT table".

## Running

Paths in `detscat.cfg` and `particles.dat` are currently resolved relative to
the working directory, not to the files themselves, so run from `build/`:

```bash
cmake -S . -B build && cmake --build build -j
cd build && ./detscat ../examples/basic/detscat.cfg
```

The image is written to `build/intensity.pgm`, oriented like a photo taken by the
camera. It shows five sharp spots close to a horizontal line through the center.
