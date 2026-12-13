#include "ds_math.h"

#include <assert.h>
#include <stdbool.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "detscat.h"
#include "ds_base.h"



// =============================================================================
// VEC3
// =============================================================================
double ds_math_v3norm(const DsVec3 *v) {
    assert(v);

    double scale = 0.0;  // largest absolute value encountered
    double ssq = 1.0;    // sum of squares

    double comps[3] = {fabs(v->x), fabs(v->y), fabs(v->z)};

    for (int i = 0; i < 3; i++) {
        double c = comps[i];
        if (c != 0.0) {
            if (scale < c) {
                double t = scale / c;
                ssq = 1.0 + ssq * t * t;  // rescaling with respect to new scale
                scale = c;
            } else {
                double t = c / scale;
                ssq += t * t;
            }
        }
    }
    return scale * sqrt(ssq);
}

double ds_math_v3dot(const DsVec3 *v1, const DsVec3 *v2) {
    assert(v1 && v2);

    return v1->x * v2->x + v1->y * v2->y + v1->z * v2->z;
}

void ds_math_v3cross(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->y * v2->z - v2->y * v1->z;
    out->y = v1->z * v2->x - v1->x * v2->z;
    out->z = v1->x * v2->y - v1->y * v2->x;
}

void ds_math_v3add(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x + v2->x;
    out->y = v1->y + v2->y;
    out->z = v1->z + v2->z;
}

void ds_math_v3sub(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x - v2->x;
    out->y = v1->y - v2->y;
    out->z = v1->z - v2->z;
}

void ds_math_v3mul_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x * v2->x;
    out->y = v1->y * v2->y;
    out->z = v1->z * v2->x;
}

void ds_math_v3div_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2) {
    assert(out && v1 && v2);
    assert(fabs(v2->x) > 1e-12 && fabs(v2->y) > 1e-12 && fabs(v2->z) > 1e-12);

    out->x = v1->x / v2->x;
    out->y = v1->y / v2->y;
    out->z = v1->z / v2->z;
}

void ds_math_v3scale(DsVec3 *out, const DsVec3 *v, double s) {
    assert(out && v);

    out->x = v->x * s;
    out->y = v->y * s;
    out->z = v->z * s;
}

void ds_math_v3normalize(DsVec3 *out, const DsVec3 *v) {
    assert(out && v);

    double len = ds_math_v3norm(v);
    assert(len > 1e-12);

    out->x = v->x / len;
    out->y = v->y / len;
    out->z = v->z / len;
}

void ds_math_v3centroid(DsVec3 *out, const void *varr, size_t n, size_t stride,
                        size_t pos_offset) {
    assert(out && varr);
    assert(n > 0);

    *out = (DsVec3){0};

    const unsigned char *ptr = (const unsigned char*)varr;
    for (size_t i = 0; i < n; ++i) {
        const DsVec3 *pos = (const DsVec3 *)(ptr + pos_offset);
        out->x += pos->x;
        out->y += pos->y;
        out->z += pos->z;
        ptr += stride;
    }

    double inv_n = 1.0 / (double)n;
    out->x *= inv_n;
    out->y *= inv_n;
    out->z *= inv_n;
}

void ds_math_v3perp_ref(DsVec3 *out, const DsVec3 *dir) {
    assert(out && dir);

    DsVec3 n;
    ds_math_v3normalize(&n, dir);

    DsVec3 ref; 
    if (fabs(n.x) <= fabs(n.y) && fabs(n.x) <= fabs(n.z)) {
        ref = (DsVec3){1.0, 0, 0};
    } else if (fabs(n.y) <= fabs(n.z)) {
        ref = (DsVec3){0, 1.0, 0};
    } else {
        ref = (DsVec3){0, 0, 1.0};
    }

    DsVec3 proj;
    ds_math_v3scale(&proj, &n, ds_math_v3dot(&ref, &n));
    ds_math_v3sub(&ref, &ref, &proj);

    ds_math_v3normalize(out, &ref);
}

void ds_math_v3basis_from_dir(DsVec3 *out_x, DsVec3 *out_y, DsVec3 *out_z,
                              const DsVec3 *dir, const DsVec3 *ref_vec,
                              DsAxis primary_axis) {
    assert(dir && out_x && out_y && out_z);

    DsVec3 primary;
    ds_math_v3normalize(&primary, dir);

    DsVec3 secondary;
    if (ref_vec) {
        secondary = *ref_vec;

        DsVec3 proj;
        double dot = ds_math_v3dot(&secondary, &primary);
        ds_math_v3scale(&proj, &primary, dot);
        ds_math_v3sub(&secondary, &secondary, &proj);

        double sec_mag = ds_math_v3norm(&secondary);
        if (sec_mag < 1e-12) {
            ds_math_v3perp_ref(&secondary, &primary);
        } else {
            ds_math_v3normalize(&secondary, &secondary);
        }
    } else {
        ds_math_v3perp_ref(&secondary, &primary);
    }

    DsVec3 tertiary;
    ds_math_v3cross(&tertiary, &primary, &secondary);
    assert(ds_math_v3norm(&tertiary) > 1e-12);
    ds_math_v3normalize(&tertiary, &tertiary);

    switch(primary_axis) {
        case DS_AXIS_X:
            *out_x = primary;
            *out_y = secondary;
            *out_z = tertiary;
            break;

        case DS_AXIS_Y:
            *out_x = tertiary;
            *out_y = primary;
            *out_z = secondary;
            break;

        case DS_AXIS_Z:
            *out_x = secondary;
            *out_y = tertiary;
            *out_z = primary;
            break;

        case DS_AXIS_CAMERA:
            *out_x = tertiary;
            ds_math_v3scale(out_x, out_x, -1.0);
            *out_y = secondary;
            *out_z = primary;
            break;

        default:
            assert(0 && "Invalid primary_axis");
    }
}

// =============================================================================
// COMPLEX VEC3
// =============================================================================
double ds_cvec3_norm(const DsCVec3 *v) {
    assert(v);

    double scale = 0.0;  // largest absolute value encountered
    double ssq = 1.0;    // sum of squares

    double components[6] = {fabs(creal(v->x)), fabs(cimag(v->x)),
                            fabs(creal(v->y)), fabs(cimag(v->y)),
                            fabs(creal(v->z)), fabs(cimag(v->z))};

    for (int i = 0; i < 6; i++) {
        double cc = components[i];
        if (cc != 0.0) {
            if (scale < cc) {
                double t = scale / cc;
                ssq = 1.0 + ssq * t * t;  // rescaling with respect to new scale
                scale = cc;
            } else {
                double t = cc / scale;
                ssq += t * t;
            }
        }
    }
    return scale * sqrt(ssq);
}

double complex ds_cvec3_vdot(const DsCVec3 *a, const DsCVec3 *b) {
    assert(a && b);

    return conj(a->x) * b->x + conj(a->y) * b->y + conj(a->z) * b->z;
}

void ds_cvec3_cross(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b) {
    assert(out && a && b);

    *out = (DsCVec3){a->y * b->z - a->z * b->y,
                     a->z * b->x - a->x * b->z,
                     a->x * b->y - a->y * b->x};
}

void ds_cvec3_add(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b) {
    assert(out && a && b);

    *out = (DsCVec3){a->x + b->x, a->y + b->y, a->z + b->z};
}

void ds_cvec3_sub(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b) {
    assert(out && a && b);

    *out = (DsCVec3){a->x - b->x, a->y - b->y, a->z - b->z};
}

void ds_cvec3_conj(DsCVec3 *out, const DsCVec3 *v) {
    assert(out && v);

    *out = (DsCVec3){conj(v->x), conj(v->y), conj(v->z)};
}

void ds_cvec3_normalize(DsCVec3 *out, const DsCVec3 *v) {
    assert(out && v);

    double norm = ds_cvec3_norm(v);
    assert(norm > 0.0);

    *out = (DsCVec3){v->x / norm, v->y / norm, v->z / norm};
}

/* Only used by known issue 1 (notes, Appendix B): adds a translation to a
 * field. Removed in Phase 1, step 3. Do not use. */
void ds_cvec3_add_vec3(DsCVec3 *out, const DsCVec3 *a, const DsVec3 *b) {
    assert(out && a && b);

    *out = (DsCVec3){a->x + b->x, a->y + b->y, a->z + b->z};
}

// =============================================================================
// COMPLEX VEC2
// =============================================================================
double ds_cvec2_norm(const DsCVec2 *v) {
    assert(v);

    double scale = 0.0;  // largest absolute value encountered
    double ssq = 1.0;    // sum of squares

    double components[4] = {fabs(creal(v->x)), fabs(cimag(v->x)),
                            fabs(creal(v->y)), fabs(cimag(v->y))};

    for (int i = 0; i < 4; i++) {
        double cc = components[i];
        if (cc != 0.0) {
            if (scale < cc) {
                double t = scale / cc;
                ssq = 1.0 + ssq * t * t;  // rescaling with respect to new scale
                scale = cc;
            } else {
                double t = cc / scale;
                ssq += t * t;
            }
        }
    }
    return scale * sqrt(ssq);
}


void ds_cvec2_normalize(DsCVec2 *out, const DsCVec2 *v) {
    assert(out && v);

    double norm = ds_cvec2_norm(v);
    assert(norm > 0.0);

    *out = (DsCVec2){v->x / norm, v->y / norm};
}


void ds_cvec2_scale(DsCVec2 *out, const DsCVec2 *v, double complex s) {
    assert(out && v);

    *out = (DsCVec2){s * v->x, s * v->y};
}


void ds_cvec2_add(DsCVec2 *out, const DsCVec2 *a, const DsCVec2 *b) {
    assert(out && a && b);

    *out = (DsCVec2){a->x + b->x, a->y + b->y};
}

void ds_cvec2_sub(DsCVec2 *out, const DsCVec2 *a, const DsCVec2 *b) {
    assert(out && a && b);

    *out = (DsCVec2){a->x - b->x, a->y - b->y};
}


void ds_cmat2_mul_cvec2(DsCVec2 *out, const DsCMat2 *m, const DsCVec2 *v) {
    assert(out && m && v);

    *out = (DsCVec2){m->f11 * v->x + m->f12 * v->y,
                     m->f21 * v->x + m->f22 * v->y};
}












void ds_math_vec3_orientation_to_angles(const DsVec3 *v1, const DsVec3 *v2,
                                             double *theta, double *beta,
                                             double *phi) {
    assert(v1 && v2 && theta && beta && phi);
    
    DsVec3 x_ref = {1, 0, 0};

    *theta = acos(v1->x) * 180.0 / DS_PI;
    *phi = atan2(v1->z, v1->y) * 180.0 / DS_PI;

    // v2_ref
    DsVec3 v2_ref;
    if (*theta == 0 && *phi == 0) {
        v2_ref = (DsVec3){0.0, 1.0, 0.0};
    } else {
        DsVec3 tmp;
        ds_math_v3scale(&tmp, v1, ds_math_v3dot(v1, &x_ref));
        ds_math_v3sub(&v2_ref, &tmp, &x_ref);
        ds_math_v3normalize(&v2_ref, &v2_ref);
    }

    // v3_ref
    DsVec3 v3_ref;
    ds_math_v3cross(&v3_ref, v1, &v2_ref);
    ds_math_v3normalize(&v3_ref, &v3_ref);

    *beta = atan2(
        ds_math_v3dot(v2, &v3_ref),
        ds_math_v3dot(v2, &v2_ref)) * 180.0 / DS_PI;
}

void ds_math_vec3_angles_to_orientation(double theta, double beta,
                                             double phi, DsVec3 *v1, DsVec3 *v2) {

    double ct = cos(theta * DS_PI / 180.0), st = sin(theta * DS_PI / 180.0); 
    double cp = cos(phi * DS_PI / 180.0), sp = sin(phi * DS_PI / 180.0); 
    double cb = cos(beta * DS_PI / 180.0), sb = sin(beta * DS_PI / 180.0); 

    v1->x = ct;
    v1->y = st * cp;
    v1->z = st * sp;

    v2->x = - st * cb;
    v2->y = ct * cb * cp - sb * sp;
    v2->z = ct * cb * sp + sb * cp;
}


double ds_math_vec3_diff(const DsVec3* v1, const DsVec3* v2) {
    double dx = v1->x - v2->x;
    double dy = v1->y - v2->y;
    double dz = v1->z - v2->z;
    return sqrt(dx*dx + dy*dy + dz*dz);
}








void ds_math_mat3_transpose(DsMat3 *transpose, const DsMat3 *m) {
    assert(transpose && m);

    transpose->m11 = m->m11;
    transpose->m12 = m->m21;
    transpose->m13 = m->m31;

    transpose->m21 = m->m12;
    transpose->m22 = m->m22;
    transpose->m23 = m->m32;

    transpose->m31 = m->m13;
    transpose->m32 = m->m23;
    transpose->m33 = m->m33;
}

void ds_math_mat3_vec3_mult(DsVec3 *vout, const DsMat3 *m, const DsVec3 *v) {
    assert(vout && m && v);

    double t1, t2, t3;

    t1 = m->m11 * v->x + m->m12 * v->y + m->m13 * v->z;
    t2 = m->m21 * v->x + m->m22 * v->y + m->m23 * v->z;
    t3 = m->m31 * v->x + m->m32 * v->y + m->m33 * v->z;

    *vout = (DsVec3){t1, t2, t3};
}

void ds_mat3_mul_cvec3(DsCVec3 *out, const DsMat3 *m, const DsCVec3 *v) {
    assert(out && m && v);

    *out = (DsCVec3){m->m11 * v->x + m->m12 * v->y + m->m13 * v->z,
                     m->m21 * v->x + m->m22 * v->y + m->m23 * v->z,
                     m->m31 * v->x + m->m32 * v->y + m->m33 * v->z};
}

void ds_math_mat3_mat3_mult(DsMat3 *mout, const DsMat3 *m1, const DsMat3 *m2) {
    assert(mout && m1 && m2);

    double t1, t2, t3, t4, t5, t6, t7, t8, t9;

    t1 = m1->m11 * m2->m11 + m1->m12 * m2->m21 + m1->m13 * m2->m31;
    t2 = m1->m11 * m2->m12 + m1->m12 * m2->m22 + m1->m13 * m2->m32;
    t3 = m1->m11 * m2->m13 + m1->m12 * m2->m23 + m1->m13 * m2->m33;
    t4 = m1->m21 * m2->m11 + m1->m22 * m2->m21 + m1->m23 * m2->m31;
    t5 = m1->m21 * m2->m12 + m1->m22 * m2->m22 + m1->m23 * m2->m32;
    t6 = m1->m21 * m2->m13 + m1->m22 * m2->m23 + m1->m23 * m2->m33;
    t7 = m1->m31 * m2->m11 + m1->m32 * m2->m21 + m1->m33 * m2->m31;
    t8 = m1->m31 * m2->m12 + m1->m32 * m2->m22 + m1->m33 * m2->m32;
    t9 = m1->m31 * m2->m13 + m1->m32 * m2->m23 + m1->m33 * m2->m33;

    *mout = (DsMat3){t1, t2, t3, t4, t5, t6, t7, t8, t9};
}


void ds_math_mat3_basis_to_rotmat(DsMat3 *mout, const DsVec3 *x, const DsVec3 *y, const DsVec3 *z) {
    assert(mout && x && y && z);

    *mout = (DsMat3){x->x, x->y, x->z, 
             y->x, y->y, y->z,
             z->x, z->y, z->z};
}


void ds_math_bracket_value(const void *arr, size_t n, size_t stride, size_t var_offset, double target, size_t *idx_low, size_t *idx_high)
{
    assert(arr && idx_low && idx_high);


    unsigned char *data = (unsigned char *)arr;


    if (n < 2) {
        // Not enough points to bracket
        *idx_low = *idx_high = 0;
        return;
    }

    // Clamp target to the array bounds
    // if (target <= arr[0]) {
    if (target <= *(double *)(data + 0 * stride + var_offset)) {
        *idx_low = 0;
        *idx_high = 1;
        return;
    }
    // if (target >= arr[n-1]) {
    if (target >= *(double *)(data + (n-1) * stride + var_offset)) {
        *idx_low = n-2;
        *idx_high = n-1;
        return;
    }

    // Binary search
    size_t low = 0;
    size_t high = n - 1;
    while (high - low > 1) {
        size_t mid = (low + high) / 2;
        // if (target < arr[mid])
        if (target < *(double *)(data + mid * stride + var_offset))
            high = mid;
        else
            low = mid;
    }

    *idx_low = low;
    *idx_high = high;
}


double ds_math_linterp(double x, double f0, double f1, double x0, double x1) {
    if (x0 == x1) return f0; 
    return f0 + (x - x0) * (f1 - f0) / (x1 - x0);
}

double complex ds_math_clinterp(double x, double complex f0, double complex f1,
                                double x0, double x1) {
    if (x0 == x1) return f0;
    return f0 + (x - x0) * (f1 - f0) / (x1 - x0);
}
