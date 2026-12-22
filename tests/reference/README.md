# Reference outputs

`<set>/<scene>/aperture_field.npy` (complex128, shape (3, M, M)) and `intensity.npy` (float64,
shape (N, N)) for the scenes in `tests/scenes/`, compared by `scripts/scene_test.py` with
max|new − ref| ≤ 1e-10 · max|ref|. Results are bit-identical for any `OMP_NUM_THREADS` and for
Debug and Release builds on one machine.

- `before_fixes/`: the behaviour of the code before the Phase 1 fixes (known issues in
  Appendix B of the notes are still present). They only guard against unintended changes in
  refactoring and cleanup steps. They do **not** mean "correct"; Phase 1 step 10 replaces them
  with corrected references, and `DS_SCENE_REFERENCE_SET` in `tests/CMakeLists.txt` switches to
  the new set.

Regenerate a set (only when a change is meant to alter the results; say so in the commit):

    python3 scripts/scene_test.py --detscat build/detscat --scene tests/scenes/<name> \
        --ref tests/reference/<set>/<name> --out build/tests/scenes/<name> --update

The full-size baseline of `examples/basic` (501/2001 grids, `data/spheres`, 44 MB) is kept
outside the repository in `~/Development/detscat-baseline/`; it was the check for Phase 0
steps that had to leave `examples/basic` byte-identical.
