# Third-party code

Small, source-only libraries are vendored here, unmodified, each in its own directory with its
licence, a `README.md` recording the exact upstream version, and a `CMakeLists.txt` that exposes
a namespaced target (`<lib>::<component>`).

Large system libraries (OpenMP, FFTW, later HDF5) are not vendored: they are installed on the
system and found by CMake. No prebuilt binaries are stored in this repository.

| Directory | Library | Version | Licence | Target |
|---|---|---|---|---|
| `stb/` | stb_image_write | v1.16 (`1ee679ca`) | Public domain / MIT | `stb::image_write` |

Use from the top-level `CMakeLists.txt`:

```cmake
add_subdirectory(third_party/stb)
target_link_libraries(<target> PRIVATE stb::image_write)
```
