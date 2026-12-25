#ifndef DS_MATH_H
#define DS_MATH_H

#include <complex.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    double x;
    double y;
    double z;
} DsVec3;

typedef struct {
    double m11;
    double m12;
    double m13;
    double m21;
    double m22;
    double m23;
    double m31;
    double m32;
    double m33;
} DsMat3;  // row-major, m11,m12,m13 is first row

typedef struct {
    double complex x;
    double complex y;
} DsCVec2;

typedef struct {
    double complex f11;
    double complex f12;
    double complex f21;
    double complex f22;
} DsCMat2;

typedef struct {
    double complex x;
    double complex y;
    double complex z;
} DsCVec3;

typedef enum {
    DS_AXIS_X = 0,
    DS_AXIS_Y = 1,
    DS_AXIS_Z = 2,
    DS_AXIS_COUNT = 3,
} DsAxis;

// DsVec3
double ds_vec3_norm(const DsVec3 *v);
double ds_vec3_dot(const DsVec3 *v1, const DsVec3 *v2);
void ds_vec3_cross(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_vec3_add(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_vec3_sub(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_vec3_mul_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2);
void ds_vec3_div_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2);
void ds_vec3_scale(DsVec3 *out, const DsVec3 *v, double s); 
void ds_vec3_normalize(DsVec3 *out, const DsVec3 *v);
void ds_vec3_centroid(DsVec3 *out, const void *varr, size_t n, size_t stride,
                        size_t pos_offset);
bool ds_vec3_basis_from_dir(DsVec3 *x_out, DsVec3 *y_out, DsVec3 *z_out,
                            const DsVec3 *dir, const DsVec3 *ref,
                            DsAxis dir_axis, DsAxis ref_axis);
bool ds_vec3_iszero(const DsVec3 *v);
bool ds_vec3_isfinite(const DsVec3 *v);

// ---
// TODO: to be refactored
void ds_vec3_orientation_to_angles(const DsVec3 *v1, const DsVec3 *v2, double *theta, double *beta, double *phi);
void ds_vec3_angles_to_orientation(double theta, double beta, double phi, DsVec3 *v1, DsVec3 *v2);
double ds_vec3_diff(const DsVec3 *v1, const DsVec3 *v2);
// ---

// DsCVec2
double ds_cvec2_norm(const DsCVec2 *v);
void ds_cvec2_normalize(DsCVec2 *out, const DsCVec2 *v);
void ds_cvec2_scale(DsCVec2 *out, const DsCVec2 *v, double complex s);
void ds_cvec2_add(DsCVec2 *out, const DsCVec2 *a, const DsCVec2 *b);
void ds_cvec2_sub(DsCVec2 *out, const DsCVec2 *a, const DsCVec2 *b);

// DsCMat2
void ds_cmat2_mul_cvec2(DsCVec2 *out, const DsCMat2 *m, const DsCVec2 *v);

// DsCVec3
double ds_cvec3_norm(const DsCVec3 *v);
double complex ds_cvec3_vdot(const DsCVec3 *a, const DsCVec3 *b);
void ds_cvec3_cross(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b);
void ds_cvec3_add(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b);
void ds_cvec3_sub(DsCVec3 *out, const DsCVec3 *a, const DsCVec3 *b);
void ds_cvec3_conj(DsCVec3 *out, const DsCVec3 *v);
void ds_cvec3_normalize(DsCVec3 *out, const DsCVec3 *v);
void ds_cvec3_add_vec3(DsCVec3 *out, const DsCVec3 *a, const DsVec3 *b);

// DsMat3
void ds_mat3_transpose(DsMat3 *transpose, const DsMat3 *m);
void ds_mat3_mul_vec3(DsVec3 *vout, const DsMat3 *m, const DsVec3 *v);
void ds_mat3_mul(DsMat3 *mout, const DsMat3 *m1, const DsMat3 *m2);
void ds_mat3_from_rows(DsMat3 *mout, const DsVec3 *x, const DsVec3 *y, const DsVec3 *z);
void ds_mat3_mul_cvec3(DsCVec3 *out, const DsMat3 *m, const DsCVec3 *v);

// Utilities
/**
 * Find the interval of a sorted table that contains a value. Never extrapolates.
 *
 * The keys are doubles read from a strided array: key i is the double at byte
 * offset i*stride + var_offset from @p arr. This covers a plain double array
 * (stride = sizeof(double), var_offset = 0) and one double member of an array of
 * structs (stride = sizeof(struct), var_offset = offsetof(struct, member)).
 *
 * Preconditions (asserted where cheap, so checked in Debug builds only):
 * @p arr, @p idx_low and @p idx_high not NULL; n >= 2; @p target finite;
 * keys strictly increasing (not asserted, callers must validate their tables).
 *
 * @param arr         Start of the array holding the keys.
 * @param n           Number of keys.
 * @param stride      Distance between consecutive keys, in bytes.
 * @param var_offset  Offset of the key inside each element, in bytes.
 * @param target      Value to bracket, in the same units as the keys.
 * @param idx_low     Out: index of the lower key of the interval.
 * @param idx_high    Out: index of the upper key, idx_low + 1.
 * @return true if key[0] <= target <= key[n-1] (both endpoints included), with
 *         key[idx_low] <= target <= key[idx_high]; target == key[n-1] gives
 *         (n-2, n-1). false if target is outside the table; both indices are
 *         then set to SIZE_MAX.
 */
bool ds_math_bracket_value(const void *arr, size_t n, size_t stride, size_t var_offset, double target,
                                size_t *idx_low, size_t *idx_high);

double ds_math_linterp(double x, double f0, double f1, double x0, double x1);

double complex ds_math_clinterp(double x, double complex f0, double complex f1,
                                double x0, double x1);

#endif  // DS_MATH_H
