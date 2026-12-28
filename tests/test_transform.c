#include "ds_test.h"

#include "ds_math.h"
#include "ds_transform.h"

#include <complex.h>

static void test_transform_known_values(void);
static void test_transform_from_origin(void);
static void test_transform_point_round_trip(void);
static void test_transform_cvec_keeps_norm(void);

int main(void) {
    DS_RUN(test_transform_known_values);
    DS_RUN(test_transform_from_origin);
    DS_RUN(test_transform_point_round_trip);
    DS_RUN(test_transform_cvec_keeps_norm);
    return DS_TEST_RESULT();
}

static void check_vec3(const DsVec3 *v, double x, double y, double z) {
    DS_CHECK_NEAR(v->x, x, 1e-14);
    DS_CHECK_NEAR(v->y, y, 1e-14);
    DS_CHECK_NEAR(v->z, z, 1e-14);
}

/* Oblique rotation (new axes as rows) with its origin at (1, 2, 3). */
static const DsVec3 origin = {1.0, 2.0, 3.0};

static void oblique_transform(DsTransform *T, DsVec3 *new_x) {
    DsVec3 y, z;
    DS_CHECK(ds_vec3_basis_from_dir(new_x, &y, &z, &(DsVec3){0.3, -0.5, 0.8},
                                    &(DsVec3){0.0, 1.0, 0.0}, DS_AXIS_X,
                                    DS_AXIS_Y));
    DsMat3 R;
    ds_mat3_from_rows(&R, new_x, &y, &z);
    ds_transform_from_origin(T, &R, &origin);
}

/* A point is translated; a direction and a complex vector are not. */
static void test_transform_known_values(void) {
    const DsTransform T = {
        .translation = {10.0, 20.0, 30.0},
        .rotation = {.m12 = 1.0, .m23 = 1.0, .m31 = 1.0}}; /* (y, z, x) */
    const DsVec3 v = {1.0, 2.0, 3.0};
    DsVec3 out;

    ds_transform_point(&out, &T, &v);
    check_vec3(&out, 12.0, 23.0, 31.0);

    ds_transform_vec(&out, &T, &v);
    check_vec3(&out, 2.0, 3.0, 1.0);

    const DsCVec3 c = {1.0 + 4.0 * I, 2.0 - 5.0 * I, 3.0 * I};
    DsCVec3 cout;
    ds_transform_cvec(&cout, &T, &c);
    DS_CHECK_CNEAR(cout.x, 2.0 - 5.0 * I, 0);
    DS_CHECK_CNEAR(cout.y, 3.0 * I, 0);
    DS_CHECK_CNEAR(cout.z, 1.0 + 4.0 * I, 0);
}

static void test_transform_from_origin(void) {
    DsTransform T;
    DsVec3 new_x, out;
    oblique_transform(&T, &new_x);

    ds_transform_point(&out, &T, &origin);
    check_vec3(&out, 0.0, 0.0, 0.0);

    /* One step along the new x axis */
    ds_vec3_add(&out, &origin, &new_x);
    ds_transform_point(&out, &T, &out);
    check_vec3(&out, 1.0, 0.0, 0.0);

    ds_transform_point_inv(&out, &T, &(DsVec3){0.0, 0.0, 0.0});
    check_vec3(&out, origin.x, origin.y, origin.z);
}

/* Also in place: input and output are the same vector. */
static void test_transform_point_round_trip(void) {
    DsTransform T;
    DsVec3 new_x;
    oblique_transform(&T, &new_x);

    DsVec3 p = {-4.0, 0.5, 7.0};
    ds_transform_point(&p, &T, &p);
    ds_transform_point_inv(&p, &T, &p);
    check_vec3(&p, -4.0, 0.5, 7.0);
}

static void test_transform_cvec_keeps_norm(void) {
    DsTransform T;
    DsVec3 new_x;
    oblique_transform(&T, &new_x);

    const DsCVec3 v = {1.0 + 2.0 * I, -3.0 * I, 0.5};
    DsCVec3 out;
    ds_transform_cvec(&out, &T, &v);
    DS_CHECK_NEAR(creal(ds_cvec3_vdot(&out, &out)),
                  creal(ds_cvec3_vdot(&v, &v)), 1e-13);
}
