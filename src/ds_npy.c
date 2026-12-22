#include "ds_npy.h"

#include "detscat.h"

#include "ds_error.h"

#include <complex.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Format: https://numpy.org/doc/stable/reference/generated/numpy.lib.format.html
 * Magic "\x93NUMPY", version 1.0, little-endian uint16 header length, then an ASCII dict
 * padded with spaces and ended by '\n' so that the data starts at a multiple of 64 bytes. */
#define DS_NPY_MAX_NDIM 8
#define DS_NPY_ALIGN 64
#define DS_NPY_PREAMBLE 10 /* magic (6) + version (2) + header length (2) */

static bool host_is_little_endian(void) {
    const uint16_t probe = 1;
    unsigned char first;
    memcpy(&first, &probe, 1);
    return first == 1;
}

bool ds_npy_write(const char *path, DsNpyType type, size_t ndim,
                  const size_t *shape, const void *data, DsError *err) {
    if (!path || !*path || !shape || !data || ndim < 1 || ndim > DS_NPY_MAX_NDIM) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG, "Invalid arguments for .npy file '%s'",
                     path ? path : "(null)");
        return false;
    }

    const char order = host_is_little_endian() ? '<' : '>';
    const char *kind = (type == DS_NPY_C128) ? "c16" : "f8";
    const size_t elem_size = (type == DS_NPY_C128) ? sizeof(double complex) : sizeof(double);

    /* Header dict, e.g. {'descr': '<c16', 'fortran_order': False, 'shape': (3, 101, 101), } */
    char header[256];
    int len = snprintf(header, sizeof header,
                       "{'descr': '%c%s', 'fortran_order': False, 'shape': (", order, kind);
    size_t n_elems = 1;
    for (size_t d = 0; d < ndim; ++d) {
        if (shape[d] != 0 && n_elems > SIZE_MAX / shape[d]) {
            DS_SET_ERROR(err, DS_ERR_OVERFLOW, "Array too large for .npy file '%s'", path);
            return false;
        }
        n_elems *= shape[d];
        len += snprintf(header + len, sizeof header - (size_t)len, "%zu%s", shape[d],
                        (ndim == 1 || d + 1 < ndim) ? ", " : "");
    }
    len += snprintf(header + len, sizeof header - (size_t)len, "), }");

    /* Pad with spaces; the final byte is '\n'. */
    size_t total = DS_NPY_PREAMBLE + (size_t)len + 1;
    size_t padded = (total + DS_NPY_ALIGN - 1) / DS_NPY_ALIGN * DS_NPY_ALIGN;
    size_t header_len = padded - DS_NPY_PREAMBLE;
    if (header_len >= sizeof header) {
        DS_SET_ERROR(err, DS_ERR_OVERFLOW, "Header too long for .npy file '%s'", path);
        return false;
    }
    memset(header + len, ' ', header_len - (size_t)len - 1);
    header[header_len - 1] = '\n';

    const unsigned char preamble[DS_NPY_PREAMBLE] = {
        0x93, 'N', 'U', 'M', 'P', 'Y', 1, 0,
        (unsigned char)(header_len & 0xff), (unsigned char)(header_len >> 8)};

    FILE *f = fopen(path, "wb");
    if (!f) {
        DS_SET_ERROR(err, DS_ERR_IO, "Could not open '%s' for writing", path);
        return false;
    }
    bool ok = fwrite(preamble, 1, sizeof preamble, f) == sizeof preamble &&
              fwrite(header, 1, header_len, f) == header_len &&
              fwrite(data, elem_size, n_elems, f) == n_elems;
    ok = (fclose(f) == 0) && ok;
    if (!ok) {
        DS_SET_ERROR(err, DS_ERR_IO, "Could not write '%s'", path);
        return false;
    }
    return true;
}
