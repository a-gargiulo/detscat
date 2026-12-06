#include "ds_math.h"
#include "ds_prt.h"


void ds_prt_transform(DsPrtParticle *particles, size_t n,
                           const DsVec3 *origin, const DsMat3 *rotmat)
{
    assert(particles && origin && rotmat);

    for (size_t i = 0; i < n; ++i) {
        // Transform positions 
        DsVec3 tmp;
        ds_math_mat3_vec3_mult(&tmp, rotmat, &particles[i].position);
        ds_math_v3add(&particles[i].position, &tmp, origin);

        // Transform orientation 
        ds_math_mat3_vec3_mult(&particles[i].orientation.a1, rotmat, &particles[i].orientation.a1);
        ds_math_v3normalize(&particles[i].orientation.a1, &particles[i].orientation.a1);

        ds_math_mat3_vec3_mult(&particles[i].orientation.a2, rotmat, &particles[i].orientation.a2);
        ds_math_v3normalize(&particles[i].orientation.a2, &particles[i].orientation.a2);

        // Angles
        ds_math_vec3_orientation_to_angles(
            &particles[i].orientation.a1,
            &particles[i].orientation.a2,
            &particles[i].orientation.theta,
            &particles[i].orientation.beta,
            &particles[i].orientation.phi);
    }
}
