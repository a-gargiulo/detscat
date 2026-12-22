# Third-party code

Small, source-only libraries are vendored here, unmodified, each in its own directory with its
licence, a `README.md` recording the exact upstream version, and a `CMakeLists.txt` that exposes
a namespaced target (`<lib>::<component>`).

Large system libraries (OpenMP, FFTW, later HDF5) are not vendored: they are installed on the
system and found by CMake. No prebuilt binaries are stored in this repository.

None at the moment (stb_image_write was removed together with `output.png`). Add a row per
library: directory, library, upstream version, licence, CMake target.

Use from the top-level `CMakeLists.txt`:

```cmake
add_subdirectory(third_party/<lib>)
target_link_libraries(<target> PRIVATE <lib>::<component>)
```
