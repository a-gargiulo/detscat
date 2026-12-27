# Test scenes

Small scenes run by `ctest` (`scene_<name>` tests, via `scripts/scene_test.py`). Each folder has
`scene.cfg` and `particles.dat`; paths inside are relative to the repository root.

Common setup: laser along +x (lab frame), camera 0.6 m from the origin on +z looking along −z
(90° scattering at φ = 90°, inside the `test_sphere` table), f = 300 mm, f/8, aperture grid
M = 101, FFT grid N = 256, `write_fields = true`. Particles: `tests/data/test_sphere`
(a_eff 0.25 µm, 532 nm).

| Scene | Particles (µm, lab frame) |
|---|---|
| `single_on_axis` | one at the origin |
| `three_depths` | (0, 0, −500), (100, 50, 0), (−100, −50, 500): near the axis, at three depths |
| `off_axis` | (300, 0, 0), (0, 300, 0), (−200, −200, 0), (250, −150, 0): one object plane |

`no_light` is `three_depths` with zero pulse energy (only a `scene.cfg`). It has no references: the
aperture field and the intensity must be exactly zero.

`out_of_table` is not compared with references: it uses `tests/data/test_sphere_phi90` (φ = 0°–88°)
with the same camera, so part of the pupil (φ up to ≈ 92°) is outside the table, and the ctest test
`scene_out_of_table_error` passes only if detscat stops with the range error.

`laser_parallel_ref` (laser along world y: ê01 undefined) and `camera_parallel_up` (camera looking
along −y, parallel to the up vector: roll undefined) have only a `scene.cfg` and use the particles of
`single_on_axis`. Their tests `scene_<name>_error` pass only if detscat stops with an error naming
the config key.

The image distance in the current code comes from |camera position| (known issue 2), so the
lab origin acts as the focus and the camera must be farther than f from it.

Run one by hand from the repository root:

    build/detscat -o /tmp/out tests/scenes/three_depths/scene.cfg
