#ifndef DS_TRANSFORM_H
#define DS_TRANSFORM_H

#include <stddef.h>

#include "ds_math.h"
#include "ds_prt.h"

typedef struct {
    DsVec3 translation;
    DsMat3 rotation;
} DsTransform;

void ds_prt_transform(DsPrtParticle *particles, size_t n,
                           const DsVec3 *origin, const DsMat3 *rotmat);

#endif  // DS_TRANSFORM_H
