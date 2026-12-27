#include "ds_math.h"

#include <assert.h>
#include <stdbool.h>
#include <math.h>
#include <stddef.h>
#include <string.h>
#include <stdint.h>

#include "ds_base.h"



// =============================================================================
// VEC3
// =============================================================================
double ds_vec3_norm(const DsVec3 *v) {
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

double ds_vec3_dot(const DsVec3 *v1, const DsVec3 *v2) {
    assert(v1 && v2);

    return v1->x * v2->x + v1->y * v2->y + v1->z * v2->z;
}

void ds_vec3_cross(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->y * v2->z - v2->y * v1->z;
    out->y = v1->z * v2->x - v1->x * v2->z;
    out->z = v1->x * v2->y - v1->y * v2->x;
}

void ds_vec3_add(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x + v2->x;
    out->y = v1->y + v2->y;
    out->z = v1->z + v2->z;
}

void ds_vec3_sub(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x - v2->x;
    out->y = v1->y - v2->y;
    out->z = v1->z - v2->z;
}

void ds_vec3_mul_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2) {
    assert(out && v1 && v2);

    out->x = v1->x * v2->x;
    out->y = v1->y * v2->y;
    out->z = v1->z * v2->z;
}

void ds_vec3_div_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2) {
    assert(out && v1 && v2);
    assert(fabs(v2->x) > 1e-12 && fabs(v2->y) > 1e-12 && fabs(v2->z) > 1e-12);

    out->x = v1->x / v2->x;
    out->y = v1->y / v2->y;
    out->z = v1->z / v2->z;
}

void ds_vec3_scale(DsVec3 *out, const DsVec3 *v, double s) {
    assert(out && v);

    out->x = v->x * s;
    out->y = v->y * s;
    out->z = v->z * s;
}

void ds_vec3_normalize(DsVec3 *out, const DsVec3 *v) {
    assert(out && v);

    double len = ds_vec3_norm(v);
    assert(len > 0.0);

    out->x = v->x / len;
    out->y = v->y / len;
    out->z = v->z / len;
}

void ds_vec3_centroid(DsVec3 *out, const void *varr, size_t n, size_t stride,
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

bool ds_vec3_iszero(const DsVec3 *v) {
    assert(v);
    return v->x == 0.0 && v->y == 0.0 && v->z == 0.0;
}

bool ds_vec3_isfinite(const DsVec3 *v) {
    assert(v);
    return isfinite(v->x) && isfinite(v->y) && isfinite(v->z);
}

/* sin of the smallest allowed angle between ref and ±dir (~0.06 deg) */
#define DS_BASIS_MIN_SIN 1e-3

static bool ds_vec3_basis_inputs_valid(const DsVec3 *dir, const DsVec3 *ref) {
    if (!ds_vec3_isfinite(dir) || !ds_vec3_isfinite(ref)) return false;
    if (ds_vec3_iszero(dir) || ds_vec3_iszero(ref)) return false;

    DsVec3 d, r, c;
    ds_vec3_normalize(&d, dir);
    ds_vec3_normalize(&r, ref);
    ds_vec3_cross(&c, &d, &r);

    /* |d x r| = sin(angle) for unit vectors */
    return ds_vec3_norm(&c) > DS_BASIS_MIN_SIN;
}

bool ds_vec3_basis_from_dir(DsVec3 *out_x, DsVec3 *out_y, DsVec3 *out_z,
                            const DsVec3 *dir, const DsVec3 *ref,
                            DsAxis dir_axis, DsAxis ref_axis) {
    assert(dir && ref && out_x && out_y && out_z);
    assert((unsigned int)dir_axis < DS_AXIS_COUNT);
    assert((unsigned int)ref_axis < DS_AXIS_COUNT);
    assert(dir_axis != ref_axis);

    if (!ds_vec3_basis_inputs_valid(dir, ref)) return false;

    DsVec3 *output_map[] = {out_x, out_y, out_z};

    DsVec3 primary;
    ds_vec3_normalize(&primary, dir);

    DsVec3 secondary = *ref;

    DsVec3 proj;
    double dot = ds_vec3_dot(&secondary, &primary);
    ds_vec3_scale(&proj, &primary, dot);
    ds_vec3_sub(&secondary, &secondary, &proj);

    ds_vec3_normalize(&secondary, &secondary);

    *output_map[dir_axis] = primary;
    *output_map[ref_axis] = secondary;

    DsVec3 tertiary;
    DsAxis remaining_axis;
    if ((dir_axis + 1) % DS_AXIS_COUNT == ref_axis) {
        ds_vec3_cross(&tertiary, &primary, &secondary);
        remaining_axis = (ref_axis + 1) % DS_AXIS_COUNT;
    } else {
        ds_vec3_cross(&tertiary, &secondary, &primary);
        remaining_axis = (dir_axis + 1) % DS_AXIS_COUNT;
    }
    ds_vec3_normalize(&tertiary, &tertiary);
    *output_map[remaining_axis] = tertiary;

    return true;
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












void ds_vec3_orientation_to_angles(const DsVec3 *v1, const DsVec3 *v2,
                                             double *theta, double *beta,
                                             double *phi) {
    assert(v1 && v2 && theta && beta && phi);

    /* atan2 instead of acos(v1->x): no NaN from round-off, accurate near the poles */
    double theta_rad = atan2(hypot(v1->y, v1->z), v1->x);
    double phi_rad = atan2(v1->z, v1->y);

    /* v2 at beta = 0 and beta = 90 deg (see ds_vec3_angles_to_orientation).
     * Unit vectors also for v1 = +/-x, where phi is whatever atan2 returns and
     * beta takes the rest of the rotation. */
    DsVec3 v2_ref = {-sin(theta_rad), cos(theta_rad) * cos(phi_rad),
                     cos(theta_rad) * sin(phi_rad)};
    DsVec3 v3_ref = {0.0, -sin(phi_rad), cos(phi_rad)};
    double beta_rad = atan2(ds_vec3_dot(v2, &v3_ref), ds_vec3_dot(v2, &v2_ref));

    *theta = theta_rad * 180.0 / DS_PI;
    *beta = beta_rad * 180.0 / DS_PI;
    *phi = phi_rad * 180.0 / DS_PI;
}

void ds_vec3_angles_to_orientation(double theta, double beta,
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


double ds_vec3_diff(const DsVec3* v1, const DsVec3* v2) {
    double dx = v1->x - v2->x;
    double dy = v1->y - v2->y;
    double dz = v1->z - v2->z;
    return sqrt(dx*dx + dy*dy + dz*dz);
}








void ds_mat3_transpose(DsMat3 *transpose, const DsMat3 *m) {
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

void ds_mat3_mul_vec3(DsVec3 *vout, const DsMat3 *m, const DsVec3 *v) {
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

void ds_mat3_mul(DsMat3 *mout, const DsMat3 *m1, const DsMat3 *m2) {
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


void ds_mat3_from_rows(DsMat3 *mout, const DsVec3 *x, const DsVec3 *y, const DsVec3 *z) {
    assert(mout && x && y && z);

    *mout = (DsMat3){x->x, x->y, x->z, 
             y->x, y->y, y->z,
             z->x, z->y, z->z};
}


bool ds_math_bracket_value(const void *arr, size_t n, size_t stride, size_t var_offset, double target, size_t *idx_low, size_t *idx_high)
{
    assert(arr && idx_low && idx_high);
    assert(n >= 2);
    assert(isfinite(target));

    const unsigned char *data = (const unsigned char *)arr;

    if ((target < *(const double *)(data + var_offset)) ||
        (target > *(const double *)(data + (n-1) * stride + var_offset))) {
        *idx_low = *idx_high = SIZE_MAX;
        return false;
    } 

    // Binary search
    size_t low = 0;
    size_t high = n - 1;
    while (high - low > 1) {
        size_t mid = (low + high) / 2;
        if (target < *(const double *)(data + mid * stride + var_offset))
            high = mid;
        else
            low = mid;
    }

    *idx_low = low;
    *idx_high = high;

    return true;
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
