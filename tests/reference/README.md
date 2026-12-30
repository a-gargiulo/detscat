# Reference outputs

`<set>/<scene>/aperture_field.npy` (complex128, shape (3, M, M)) and `intensity.npy` (float64,
shape (N, N)) for the scenes in `tests/scenes/`, compared by `scripts/scene_test.py` with
max|new − ref| ≤ 1e-10 · max|ref|. Results are bit-identical for any `OMP_NUM_THREADS` and for
Debug and Release builds on one machine.

- `current/` (used by the scene tests, `DS_SCENE_REFERENCE_SET` in `tests/CMakeLists.txt`):
  the behaviour of the code as of the latest physics fix. Every commit that is meant to change
  the results regenerates this set in the same commit and says why in the commit message, so
  the scene tests always pass and every change to them has a stated reason. It does **not**
  mean "verified against an independent reference" (the aperture field is checked by the `eq11_*` and `mie_*` tests).
  Generated first after the `.fml` parser fix (rows of every plane after the first were shifted
  by one per plane), which changed the field by ~73 % of its maximum. Regenerated when the
  camera translation was removed from the aperture field: a constant 0.6 (V/m) less in its
  camera-z component, nothing else. Regenerated when Eq. (11) replaced the far-field shortcut
  for the whole cloud: every particle has its own distance and direction (field up to 72 %,
  intensity up to 1 % different; `single_on_axis` only by round-off). Regenerated when the
  lens phase got the full square root on the particle side instead of Goodman's parabola (no
  spherical aberration): intensity up to 24 % of its maximum different (`three_depths`; 7 % in
  the other two), aperture field unchanged.
- `before_fixes/`: the behaviour before any Phase 1 fix, kept for comparison until the end of
  Phase 1, then deleted. Computed with the misaligned `.fml` tables, so it was never correct.

Regenerate a set (only when a change is meant to alter the results; say so in the commit):

    python3 scripts/scene_test.py --detscat build/detscat --scene tests/scenes/<name> \
        --ref tests/reference/<set>/<name> --out build/tests/scenes/<name> --update

The full-size baseline of `examples/basic` (501/2001 grids, `data/spheres`, 44 MB) is kept
outside the repository in `~/Development/detscat-baseline/`; it was the check for Phase 0
steps that had to leave `examples/basic` byte-identical. It also predates the `.fml` parser
fix, so it is out of date.
