#ifndef DS_NPY_H
#define DS_NPY_H

#include "detscat.h"

#include <stdbool.h>
#include <stddef.h>

/** Element types that ds_npy_write can store. */
typedef enum {
    DS_NPY_F64,  /**< double                  (NumPy float64)    */
    DS_NPY_C128, /**< double complex (C99)    (NumPy complex128) */
} DsNpyType;

/**
 * Write a C-ordered (row-major) array to a NumPy .npy file (format version 1.0).
 *
 * @param path   Output file path; an existing file is overwritten.
 * @param type   Element type of @p data.
 * @param ndim   Number of dimensions, 1 to 8.
 * @param shape  Extent of each dimension, slowest-varying first (C order).
 * @param data   Contiguous elements, prod(shape) of them.
 * @param err    Set on failure (DS_ERR_INVALID_ARG, DS_ERR_IO).
 * @return true on success. The byte order in the header is the host's.
 */
bool ds_npy_write(const char *path, DsNpyType type, size_t ndim,
                  const size_t *shape, const void *data, DsError *err);

#endif  // DS_NPY_H
