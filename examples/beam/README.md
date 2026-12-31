# Beam example: a droplet cloud from two camera angles

1,000 equal droplets (radius 0.5 µm), spread evenly at random in a cylinder of 2 mm x 2 mm along
the laser, seen by a camera at 90° and one at 45° to the beam. A simple test cloud, not a realistic
spray.

The input files are not stored here: `scripts/make_beam_snapshot.py` (needs Python 3 with NumPy)
always creates the same cloud from the same settings. It uses the same DDSCAT table as
`examples/basic` (see its README). From the project root:

```bash
cmake -S . -B build && cmake --build build -j
python3 scripts/make_beam_snapshot.py build/beam
build/detscat -o build/beam/cam_90 build/beam/cam_90.cfg
build/detscat -o build/beam/cam_45 build/beam/cam_45.cfg
```

Each run takes about 8 s on 12 threads; the time is proportional to the number of droplets. The
images are in `build/beam/cam_90/` and `build/beam/cam_45/`. Droplets near the plane in focus are
small spots; the others are blurred, with rings that are easiest to see in `image_sqrt.pgm`.

Number of droplets, size of the cloud, camera angles and more: `make_beam_snapshot.py --help`.
