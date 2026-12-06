#ifndef DS_MATH_H
#define DS_MATH_H

#include "ds_base.h"

#include <stdbool.h>
#include <stddef.h>


typedef struct {
    double re, im;
} Complex;

typedef struct {
    Complex x, y;
} ComplexVec2;

typedef struct {
    Complex x, y, z;
} ComplexVec3;

typedef struct {
    double x, y, z;
} DsVec3;

typedef struct {
    Complex f11, f12;
    Complex f21, f22;
} ComplexMat2;

typedef struct {
    double m11, m12, m13;
    double m21, m22, m23;
    double m31, m32, m33;
} DsMat3; // row-major, m11,m12,m13 is first row

typedef enum {
    DS_AXIS_X,
    DS_AXIS_Y,
    DS_AXIS_Z,
    DS_AXIS_CAMERA
} DsAxis;


// DsVec3
double ds_math_v3norm(const DsVec3 *v);
double ds_math_v3dot(const DsVec3 *v1, const DsVec3 *v2);
void ds_math_v3cross(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_math_v3add(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_math_v3sub(DsVec3 *out, const DsVec3 *v1, const DsVec3 *v2);
void ds_math_v3mul_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2);
void ds_math_v3div_el(DsVec3 *out, const DsVec3* v1, const DsVec3 *v2);
void ds_math_v3scale(DsVec3 *out, const DsVec3 *v, double s); 
void ds_math_v3normalize(DsVec3 *out, const DsVec3 *v);
void ds_math_v3centroid(DsVec3 *out, const void *varr, size_t n, size_t stride,
                        size_t pos_offset);
void ds_math_v3perp_ref(DsVec3 *out, const DsVec3 *dir);
void ds_math_v3basis_from_dir(DsVec3 *x_out, DsVec3 *y_out, DsVec3 *z_out, 
                              const DsVec3 *dir, const DsVec3 *ref_vec,
                              DsAxis primary_axis);

// ---
// TODO: to be refactored
void ds_math_vec3_orientation_to_angles(const DsVec3 *v1, const DsVec3 *v2, double *theta, double *beta, double *phi);
void ds_math_vec3_angles_to_orientation(double theta, double beta, double phi, DsVec3 *v1, DsVec3 *v2);
double ds_math_vec3_diff(const DsVec3 *v1, const DsVec3 *v2);
// ---


// Complex
double ds_math_cabs(Complex c);
Complex ds_math_cadd(Complex c1, Complex c2);
Complex ds_math_csub(Complex c1, Complex c2);
Complex ds_math_cmul(Complex c1, Complex c2);
Complex ds_math_cmul_real(Complex c, double r);
Complex ds_math_conj(Complex c);
Complex ds_math_cexp(Complex c);


// ComplexVec3
double ds_math_cv3norm(const ComplexVec3 *c);
Complex ds_math_cv3dot(const ComplexVec3 *c1, const ComplexVec3 *c2);
void ds_math_cv3cross(ComplexVec3 *out, const ComplexVec3 *c1,
                      const ComplexVec3 *c2);
void ds_math_cv3add(ComplexVec3 *out, const ComplexVec3 *c1,
                    const ComplexVec3 *c2);



void ds_math_cplx_vec3_conj(ComplexVec3 *conj, const ComplexVec3 *c);
void ds_math_cplx_vec3_normalize(ComplexVec3 *e, const ComplexVec3 *c,
                                         double abs);


void ds_math_cplx_vec3_add_real(ComplexVec3 *vsum, const ComplexVec3 *v1, const DsVec3 *v2);

// ComplexVec2
double ds_math_cplx_vec2_abs(const ComplexVec2 *c);
void ds_math_cplx_vec2_normalize(ComplexVec2 *e, const ComplexVec2 *c, double abs);
void ds_math_cplx_vec2_scale(ComplexVec2 *out, const ComplexVec2 *v, Complex c); 
void ds_math_cplx_vec2_add(ComplexVec2 *vsum, const ComplexVec2 *v1, const ComplexVec2 *v2);

// ComplexMat2
void ds_math_cplx_mat2_cplx_vec2_mult(ComplexVec2 *vout, const ComplexMat2 *m, const ComplexVec2 *v);




// DsMat3
void ds_math_mat3_transpose(DsMat3 *transpose, const DsMat3 *m);
void ds_math_mat3_vec3_mult(DsVec3 *vout, const DsMat3 *m, const DsVec3 *v);
void ds_math_mat3_cplx_vec3_mult(ComplexVec3 *vout, const DsMat3 *m, const ComplexVec3 *v);
void ds_math_mat3_mat3_mult(DsMat3 *mout, const DsMat3 *m1, const DsMat3 *m2);
void ds_math_mat3_basis_to_rotmat(DsMat3 *mout, const DsVec3 *x, const DsVec3 *y, const DsVec3 *z);

// Utilities
void ds_math_bracket_value(const void *arr, size_t n, size_t stride, size_t var_offset, double target,
                                size_t *idx_low, size_t *idx_high);

double ds_math_linterp(double x, double f0, double f1, double x0, double x1);

Complex ds_math_cplx_linterp(double x, Complex f0, Complex f1, double x0, double x1);

#endif  // DS_MATH_H
