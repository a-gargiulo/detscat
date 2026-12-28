#ifndef DS_TRANSFORM_H
#define DS_TRANSFORM_H

#include <stddef.h>

#include "ds_math.h"
#include "ds_prt.h"

typedef struct {
    DsVec3 translation;
    DsMat3 rotation;
} DsTransform;

/* Point: rotated and translated. */
void ds_transform_point(DsVec3 *out, const DsTransform *T, const DsVec3 *p);

/* Direction or displacement: rotated only. */
void ds_transform_vec(DsVec3 *out, const DsTransform *T, const DsVec3 *v);

/* Complex vector, e.g. the value of E at a point: rotated only. The point
 * itself is transformed separately, with ds_transform_point(_inv). */
void ds_transform_cvec(DsCVec3 *out, const DsTransform *T, const DsCVec3 *v);

/* Inverse of ds_transform_point: from the new frame back to the old one. */
void ds_transform_point_inv(DsVec3 *out, const DsTransform *T, const DsVec3 *p);

/* Builds the transform into the frame with rotation R (new axes as rows) and
 * its origin at `origin`, given in the old frame. */
void ds_transform_from_origin(DsTransform *out, const DsMat3 *R, const DsVec3 *origin);

/* Positions as points, a1 and a2 as directions; updates the angles. */
void ds_prt_transform(DsPrtParticle *particles, size_t n, const DsTransform *T);

#endif  // DS_TRANSFORM_H
