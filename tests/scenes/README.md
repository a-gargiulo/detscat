# Test scenes

Small scenes run by `ctest` (`scene_<name>` tests, via `scripts/scene_test.py`). Each folder has
`scene.cfg` and `particles.dat`; paths inside are relative to the repository root.

Common setup: laser along +x (lab frame), camera 0.6 m from the origin on +z looking along −z
(90° scattering at φ = 90°, inside the `test_sphere` table), f = 300 mm, f/8, focus distance 0.6 m, aperture grid
M = 101, FFT grid N = 256, `write_fields = true`. Particles: `tests/data/test_sphere`
(a_eff 0.25 µm, 532 nm).

| Scene | Particles (µm, lab frame) |
|---|---|
| `single_on_axis` | one at the origin |
| `three_depths` | (0, 0, −500), (100, 50, 0), (−100, −50, 500): near the axis, at three depths |
| `off_axis` | (300, 0, 0), (0, 300, 0), (−200, −200, 0), (250, −150, 0): one object plane |

`position_off_axis` also checks where the particles of `off_axis` appear in the image
(`scripts/position_test.py`).

`sensor_preview`, `sensor_in_view` and `sensor_no_light` check the camera image (`image.npy`,
`image.pgm`, `image_sqrt.pgm`) of these scenes (`scripts/sensor_test.py`).

`no_light` is `three_depths` with zero pulse energy (only a `scene.cfg`). It has no references: the
aperture field and the intensity must be exactly zero.

`off_axis_shifted` is `off_axis` with camera and particles moved by (0.5, −0.25, 0.125) m. It is
compared with the references of `off_axis`, because nothing may depend on the world origin.

`wide_cloud` has particles up to 5 mm off axis and in depth. It has no references: `eq11_wide_cloud`
compares the aperture field with an independent evaluation of Eq. (11) (`scripts/eq11_test.py`), as
`eq11_three_depths` does for `three_depths`. `oblique_polarized` has the same particles, seen from
50° to the beam (φ = 35°) with elliptical polarization, so all four f_ml matter. `laser_along_y` has the same camera, but the laser
along world y, where the calculation frame needs another reference axis. For these three scenes,
`mie_<name>` compares amplitude and phase with Mie theory instead of the DDSCAT table.

`out_of_table` is not compared with references: it uses `tests/data/test_sphere_phi90` (φ = 0°–88°)
with the same camera, so part of the pupil (φ up to ≈ 92°) is outside the table, and the ctest test
`scene_out_of_table_error` passes only if detscat stops with the range error.

`camera_parallel_up` (camera looking along −y, parallel to the default `camera_up`: roll undefined) has
only a `scene.cfg` and uses the particles of `single_on_axis`. Its test `scene_camera_parallel_up_error`
passes only if detscat stops with an error naming the config key.

`focus_too_close` (only a `scene.cfg`) has a focus distance below the focal length, so there is no
real image: `scene_focus_too_close_error` passes only if detscat stops with an error.

`header_mismatch` uses a data folder that ctest assembles in the build tree, in which the `.fml` file
of one spheroid orientation has the name of another. `scene_header_mismatch_error` passes only if
detscat stops because the file header disagrees with `ddscat.par`. It cannot be run from the
repository root.

`single_wavelength` also uses an assembled data folder: 18 spheroid orientations at one wavelength, of
which only the `.fml` file of the right one exists. The particle's wavelength is 0.03 % off, and
`scene_single_wavelength` passes only if detscat still selects the right orientation.

Run one by hand from the repository root:

    build/detscat -o /tmp/out tests/scenes/three_depths/scene.cfg
