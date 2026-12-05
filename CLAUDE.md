# detscat — project guide for Claude Code

## What this is
`detscat` simulates camera images of laser light scattered by particle clouds (liquid-fuel
droplets in multiphase detonations). Given one frozen snapshot of particle positions, shapes and
orientations, it computes the coherent single-scattering field from precomputed DDSCAT amplitude
matrices, then propagates it through a thin lens to a sensor (Fresnel, FFTW).

- Language: C11, OpenMP, FFTW. Active branch: `wip`.
- Planned later (not now): a C++/Kokkos port and Foldy–Lax multiple scattering. The C code will
  remain as an independent reference implementation, so it must stay correct, simple and tested.

## Reference document
`docs/foldy_lax_notes.tex` (and `.pdf`) is the formal specification.
- **Section 3** defines every convention the code must follow (equation numbers are cited below).
- **Appendix B** lists known discrepancies between the code and Section 3.
- When code and notes disagree, stop and report it. Do not silently pick one.
- Cite equation numbers in comments next to the physics, e.g. `/* Eq. (11) */`.

## Conventions (must hold everywhere)
- Time dependence `e^{-iωt}`; outgoing waves `e^{+ikr}`.
- SI units internally. Convert on input only: wavelength nm→m, positions µm→m.
- **Calculation frame = DDSCAT lab frame:** laser along +x. Built from `light_source_direction`
  with reference vector (0,1,0). Positions and orientation vectors a1, a2 are rotated into it.
- **DDSCAT amplitudes:** scattered components along (θ̂_s, φ̂_s) = `e^{ikr}/(kr)` · f_ml ·
  (components of the incident field on ê01*, ê02*). f_ml is dimensionless. θ measured from +x,
  φ = atan2(k_z, k_y). See Eq. (5).
- `ddscat.par` must use `CMDFRM = 'LFRAME'`; the code assumes DDSCAT's ê01 equals the
  calculation-frame axis implied by the reference vector. Both must be checked, not assumed.
- **Points vs directions:** points are rotated and translated; directions and field vectors are
  only rotated. Never add a translation to a direction or a field.
- **Single-scattering sum (Eq. 11):** each particle contributes with its own distance
  ρ_j = |r_a − r_j|, its own direction (r_a − r_j)/ρ_j for the table lookup, amplitude 1/(kρ_j)
  and phase k_i·r_j + kρ_j. Do not use the whole-cloud far-field approximation (route (c), §3.6).
- Interpolate complex values by real and imaginary parts. Never extrapolate outside the tabulated
  θ/φ range: wrap φ into the table's range, and fail with a clear error if still outside.
- Rotation matrices built from basis vectors store the basis vectors as **rows** (document any
  function that differs).

## Known issues to fix first (Appendix B of the notes)
Verify each against the actual code before changing anything; they were found from partial reads.
1. Camera extrinsic translation added to the complex field (`detscat_simulation_run`,
   `detscat_math_cplx_vec3_add_real`).
2. Image distance from `zcam = |camera_center_position_m|` (lab origin, not the focus plane);
   shipped config gives zcam < f → negative image distance. Focus distance must be an explicit,
   validated input.
3. Aperture field uses the whole-cloud Fraunhofer shortcut instead of Eq. (11).
4. Aperture sampling (501 over D_a = f/N) limits the object-side field of view to ≈ λ z0/Δξ ≈ 2 mm;
   zero-padding does not enlarge it. No resampling to sensor pixels yet.
5. `detscat_math_bracket_value` extrapolates (comment says "clamp"); no φ wraparound.
6. CMDFRM not read; ê01 from `ddscat.par` printed but not used.
7. Debug leftovers: `test.pgm`, `basis.txt` appended on every camera init, hard-coded grid sizes.

## How to work
- **One logical change per commit.** Never mix a physics change with a refactor or a format change.
- **Every physics fix comes with a test** that would have caught the bug.
- Before changing physics, save reference outputs for small test scenes in `tests/reference/`;
  after a pure refactor, outputs must match them.
- Keep the OpenMP loop thread-safe: per-thread accumulators, no shared or static scratch buffers,
  FFTW plans created outside parallel regions.
- Do not add dependencies without asking. Already planned and approved later: a TOML library
  (tomlc99 or successor) and HDF5, but not in the current phase.
- Do not modify DDSCAT data files or the DDSCAT runs' outputs.
- Ask before large restructures (splitting `detscat_core.c`, rewriting the parser).
- Use Doxygen-style comments (`/** ... */`) on public functions: inputs, outputs, units, frame,
  behaviour out of range.

## Tests
Tests live in `tests/`. A plain C test runner is enough; Python (NumPy) reference scripts go in
`scripts/` and must not be required to build the C code.
Planned tests:
- One sphere at focus vs Mie theory (independent Python reference, Bohren–Huffman conventions).
- Translation: shifting the whole scene by d changes far-field phase only by e^{ik(n0−n)·d}.
- A row of particles through depth: defocus grows correctly away from the focal plane.
- A grid of particles across the object plane: correct image positions, no aliasing.
- Unit tests: bracket/interpolation (exact at nodes, no extrapolation), φ wrap, rotations
  (length-preserving, R·Rᵀ = I), point vs direction transforms.

## Build and run
<!-- Claude Code: verify these commands in the first session and correct this section. -->
- Configure and build: `cmake -S . -B build && cmake --build build -j`
- Run: `./build/detscat <config file>` (verify the actual invocation)
- Tests: (to be added)

## Roadmap (do not jump ahead)
1. **Now:** verify and fix the known issues; add the tests above; produce one realistic beam
   snapshot image (log-normal droplets filling a 1 mm beam cylinder, plane-wave illumination for
   now; a Gaussian beam profile comes with the illumination interface later) at a couple of
   camera angles.
2. Cleanup: validated config struct, debug flags, split `detscat_core.c` into pipeline stages,
   separate readers from physics, TOML config, then HDF5 for particles and images.
3. Performance: uniform resampled amplitude tables (direct indexing, f·p̂ premultiplied),
   particle data as separate x/y/z arrays, vectorizable inner loop.
4. Later, separately: C++/Kokkos port, then Foldy–Lax (see the notes, Sections 4–7).
