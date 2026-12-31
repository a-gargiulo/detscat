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
otherwise the run stops with an error that gives the angles needed.

## Running

Paths in `detscat.cfg` and `particles.dat` are currently resolved relative to
the working directory, not to the files themselves, so run from `build/`:

```bash
cmake -S . -B build && cmake --build build -j
cd build && ./detscat ../examples/basic/detscat.cfg
```

Three images are written to `build/`, all oriented like a photo taken by the camera:

- `image.pgm`: the camera image, with the pixels of the sensor (1280 x 800 pixels of
  28 um, 35.8 mm x 22.4 mm). It shows five small spots close to a horizontal line
  through the center, only a few pixels wide: zoom in. The gray values are proportional
  to the light, like the raw image of a scientific camera.
- `image_sqrt.pgm`: the same with the square root of the light, which shows faint parts.
- `intensity.pgm`: the light on the sensor before it is divided into pixels, on the
  finer grid of the calculation (2000 x 2000 points of 2.1 um, the central 4.3 mm),
  also with the square root.
