#include "ds_transform.h"

#include "ds_math.h"
#include "ds_prt.h"

#include <assert.h>
#include <stddef.h>

void ds_transform_point(DsVec3 *out, const DsTransform *T, const DsVec3 *p) {
    assert(out && T && p);
    ds_mat3_mul_vec3(out, &T->rotation, p);
    ds_vec3_add(out, out, &T->translation);
}

void ds_transform_point_inv(DsVec3 *out, const DsTransform *T, const DsVec3 *p) {
    assert(out && T && p);
    DsMat3 rotmat_transpose;
    ds_vec3_sub(out, p, &T->translation);
    ds_mat3_transpose(&rotmat_transpose, &T->rotation);
    ds_mat3_mul_vec3(out, &rotmat_transpose, out);
}

void ds_transform_vec(DsVec3 *out, const DsTransform *T, const DsVec3 *v) {
    assert(out && T && v);
    ds_mat3_mul_vec3(out, &T->rotation, v);
}

void ds_transform_cvec(DsCVec3 *out, const DsTransform *T, const DsCVec3 *v) {
    assert(out && T && v);
    ds_mat3_mul_cvec3(out, &T->rotation, v);
}

void ds_transform_from_origin(DsTransform *out, const DsMat3 *R, const DsVec3 *origin) {
    assert(out && R && origin);

    out->rotation = *R;
    ds_mat3_mul_vec3(&out->translation, &out->rotation, origin);
    ds_vec3_scale(&out->translation, &out->translation, -1);
}

void ds_prt_transform(DsPrtParticle *particles, size_t n, const DsTransform *T)
{
    assert(particles && T);

    for (size_t i = 0; i < n; ++i) {
        // Transform positions
        ds_transform_point(&particles[i].position, T, &particles[i].position);

        // Transform orientation
        ds_transform_vec(&particles[i].orientation.a1, T, &particles[i].orientation.a1);
        ds_vec3_normalize(&particles[i].orientation.a1, &particles[i].orientation.a1);

        ds_transform_vec(&particles[i].orientation.a2, T, &particles[i].orientation.a2);
        ds_vec3_normalize(&particles[i].orientation.a2, &particles[i].orientation.a2);

        // Angles
        ds_vec3_orientation_to_angles(
            &particles[i].orientation.a1,
            &particles[i].orientation.a2,
            &particles[i].orientation.theta,
            &particles[i].orientation.beta,
            &particles[i].orientation.phi);
    }
}
