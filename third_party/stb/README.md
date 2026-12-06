# stb_image_write (vendored)

| | |
|---|---|
| Upstream | https://github.com/nothings/stb |
| Files | `stb_image_write.h`, `LICENSE` |
| Version | v1.16 |
| Upstream commit | `1ee679ca2ef753a528db5ba6801e1067b40481b8` (2021-07-11) |
| Imported | 2026-12-06 |
| Licence | Public domain or MIT, at the user's choice (`LICENSE`); used here under MIT |
| Local changes | None. Both files are byte-identical to the upstream commit above |
| Local additions | `stb_image_write.c` (implementation unit), `CMakeLists.txt` (target `stb::image_write`), this file |
| Used by | `src/ds_core.c` (PNG preview output) |

## Verify

```bash
git clone --filter=blob:none --no-checkout https://github.com/nothings/stb.git /tmp/stb
git -C /tmp/stb show 1ee679ca2ef7:stb_image_write.h | cmp - stb_image_write.h
git -C /tmp/stb show 1ee679ca2ef7:LICENSE           | cmp - LICENSE
```

Git blob hashes (`git hash-object <file>`): `stb_image_write.h` e4b32ed1bc32ef9c962acbf47a9d10af01939e08,
`LICENSE` a77ae91f3ec0abb0028c9d9bd8d34d880b454d38.

## Update

1. Pick an upstream commit; copy `stb_image_write.h` and `LICENSE` from it, unmodified.
2. Update the version, commit, date and hashes in this file.
3. Rebuild and run the regression tests; commit the update on its own ("Update stb_image_write to vX.Y").

Upstream is at v1.19 (2026-11) with fixes in PNG allocation failure handling and JPEG writing;
not imported, because the baseline was produced with v1.16.
