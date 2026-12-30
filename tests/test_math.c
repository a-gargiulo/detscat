#include "ds_test.h"

#include "ds_math.h"

#include <complex.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static void test_cvec3_vdot_known_value(void);
static void test_cvec3_vdot_self_is_norm_squared(void);
static void test_cvec3_cross_known_value(void);
static void test_cvec3_cross_cyclic(void);
static void test_math_bracket_value_returns_correct_bracket(void);
static void test_math_bracket_value_two_nodes(void);
static void test_vec3_mul_el_known_value(void);
static void test_vec3_basis_from_dir_six_pairs(void);
static void test_vec3_normalize_tiny(void);
static void test_vec3_basis_from_dir_rejects_degenerate(void);
static void test_vec3_basis_from_dir_near_threshold(void);
static void test_vec3_basis_from_dir_ignores_length(void);
static void test_vec3_orientation_angles_round_trip(void);
static void test_vec3_orientation_angles_on_axis(void);

int main(void) {
    DS_RUN(test_cvec3_vdot_known_value);
    DS_RUN(test_cvec3_vdot_self_is_norm_squared);
    DS_RUN(test_cvec3_cross_known_value);
    DS_RUN(test_cvec3_cross_cyclic);
    DS_RUN(test_math_bracket_value_returns_correct_bracket);
    DS_RUN(test_math_bracket_value_two_nodes);
    DS_RUN(test_vec3_mul_el_known_value);
    DS_RUN(test_vec3_basis_from_dir_six_pairs);
    DS_RUN(test_vec3_normalize_tiny);
    DS_RUN(test_vec3_basis_from_dir_rejects_degenerate);
    DS_RUN(test_vec3_basis_from_dir_near_threshold);
    DS_RUN(test_vec3_basis_from_dir_ignores_length);
    DS_RUN(test_vec3_orientation_angles_round_trip);
    DS_RUN(test_vec3_orientation_angles_on_axis);
    return DS_TEST_RESULT();
}

static void test_cvec3_vdot_known_value(void) {
    double complex expected = CMPLX(-3.0, 3.0);

    DsCVec3 a = {CMPLX(1.0, 2.0), CMPLX(3.0, -1.0), CMPLX(0.0, 1.0)};
    DsCVec3 b = {CMPLX(2.0, 1.0), CMPLX(-1.0, 4.0), CMPLX(5.0, 0.0)};

    double complex result = ds_cvec3_vdot(&a, &b);
    DS_CHECK_CNEAR(result, expected, 0.0);
}

static void test_cvec3_vdot_self_is_norm_squared(void) {
    double complex expected = CMPLX(16.0, 0.0);

    DsCVec3 a = {CMPLX(1.0, 2.0), CMPLX(3.0, -1.0), CMPLX(0.0, 1.0)};

    double complex result = ds_cvec3_vdot(&a, &a);
    DS_CHECK_CNEAR(result, expected, 0.0);

    double norm = ds_cvec3_norm(&a);
    DS_CHECK_NEAR(norm * norm, creal(result), 4 * DBL_EPSILON * 16.0);
}

static void test_cvec3_cross_known_value(void) {
    DsCVec3 a = {CMPLX(1.0, 2.0), CMPLX(3.0, -1.0), CMPLX(-2.0, 4.0)};
    DsCVec3 b = {CMPLX(2.0, -1.0), CMPLX(1.0, 3.0), CMPLX(4.0, -2.0)};
    DsCVec3 c = {CMPLX(24.0, -8.0), CMPLX(-8.0, 4.0), CMPLX(-10.0, 10.0)};

    DsCVec3 result;

    ds_cvec3_cross(&result, &a, &b);
    DS_CHECK_CNEAR(result.x, c.x, 0.0);
    DS_CHECK_CNEAR(result.y, c.y, 0.0);
    DS_CHECK_CNEAR(result.z, c.z, 0.0);
}

static void test_cvec3_cross_cyclic(void) {
    DsCVec3 a = {CMPLX(1.0, 0.0), CMPLX(0.0, 0.0), CMPLX(0.0, 0.0)};
    DsCVec3 b = {CMPLX(0.0, 0.0), CMPLX(1.0, 0.0), CMPLX(0.0, 0.0)};
    DsCVec3 c = {CMPLX(0.0, 0.0), CMPLX(0.0, 0.0), CMPLX(1.0, 0.0)};

    DsCVec3 result;

    ds_cvec3_cross(&result, &a, &b);
    DS_CHECK_CNEAR(result.x, c.x, 0.0);
    DS_CHECK_CNEAR(result.y, c.y, 0.0);
    DS_CHECK_CNEAR(result.z, c.z, 0.0);

    ds_cvec3_cross(&result, &b, &c);
    DS_CHECK_CNEAR(result.x, a.x, 0.0);
    DS_CHECK_CNEAR(result.y, a.y, 0.0);
    DS_CHECK_CNEAR(result.z, a.z, 0.0);

    ds_cvec3_cross(&result, &c, &a);
    DS_CHECK_CNEAR(result.x, b.x, 0.0);
    DS_CHECK_CNEAR(result.y, b.y, 0.0);
    DS_CHECK_CNEAR(result.z, b.z, 0.0);
}


static void test_math_bracket_value_returns_correct_bracket(void) {
    size_t n = 4;
    double arr1[] = {0.0, 1.0, 2.5, 4.0};
    struct SampleData {
        int value;
        const char* str;
        double key;
    };
    struct SampleData arr2[] = {
        {20, "hello", 0.0},
        {30, "how", 1.0},
        {40, "are", 2.5},
        {50, "you", 4.0}
    };

    static const size_t unset = 100;

    // end node
    size_t idx_low = unset, idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr1, n, sizeof(double), 0, 4.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == n-1);
    DS_CHECK(idx_low == n-2);
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), 4.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == n-1);
    DS_CHECK(idx_low == n-2);

    // first node
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr1, n, sizeof(double), 0, 0.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 1);
    DS_CHECK(idx_low == 0);
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), 0.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 1);
    DS_CHECK(idx_low == 0);


    // interior node
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr1, n, sizeof(double), 0, 1.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 2);
    DS_CHECK(idx_low == 1);
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), 1.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 2);
    DS_CHECK(idx_low == 1);

    // between nodes
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr1, n, sizeof(double), 0, 3.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 3);
    DS_CHECK(idx_low == 2);
    idx_low = idx_high = unset;
    DS_CHECK(ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), 3.0, &idx_low, &idx_high));
    DS_CHECK(idx_high == 3);
    DS_CHECK(idx_low == 2);

    // just below 
    idx_low = idx_high = unset;
    DS_CHECK(!ds_math_bracket_value(arr1, n, sizeof(double), 0, -0.1, &idx_low, &idx_high));
    DS_CHECK(idx_high == SIZE_MAX);
    DS_CHECK(idx_low == SIZE_MAX);
    idx_low = idx_high = unset;
    DS_CHECK(!ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), -0.1, &idx_low, &idx_high));
    DS_CHECK(idx_high == SIZE_MAX);
    DS_CHECK(idx_low == SIZE_MAX);

    // just above 
    idx_low = idx_high = unset;
    DS_CHECK(!ds_math_bracket_value(arr1, n, sizeof(double), 0, 4.1, &idx_low, &idx_high));
    DS_CHECK(idx_high == SIZE_MAX);
    DS_CHECK(idx_low == SIZE_MAX);
    idx_low = idx_high = unset;
    DS_CHECK(!ds_math_bracket_value(arr2, n, sizeof(struct SampleData), offsetof(struct SampleData, key), 4.1, &idx_low, &idx_high));
    DS_CHECK(idx_high == SIZE_MAX);
    DS_CHECK(idx_low == SIZE_MAX);

}


/* n = 2: the binary search loop never runs, so every in-range target must give
 * (0, 1) directly from the initial low/high. */
static void test_math_bracket_value_two_nodes(void) {
    double arr[] = {0.0, 1.0};
    size_t n = sizeof arr / sizeof arr[0];
    static const size_t unset = 100;
    double inside[] = {0.0, 0.5, 1.0};
    double outside[] = {-0.1, 1.1};

    for (size_t i = 0; i < sizeof inside / sizeof inside[0]; i++) {
        size_t idx_low = unset, idx_high = unset;
        DS_CHECK(ds_math_bracket_value(arr, n, sizeof(double), 0, inside[i], &idx_low, &idx_high));
        DS_CHECK(idx_low == 0);
        DS_CHECK(idx_high == 1);
    }

    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        size_t idx_low = unset, idx_high = unset;
        DS_CHECK(!ds_math_bracket_value(arr, n, sizeof(double), 0, outside[i], &idx_low, &idx_high));
        DS_CHECK(idx_low == SIZE_MAX);
        DS_CHECK(idx_high == SIZE_MAX);
    }
}

static void test_vec3_mul_el_known_value(void) {
    DsVec3 a = {3.0, 5.0, -10.0};
    DsVec3 b = {2.0, -4.0, -1.0};
    DsVec3 expected = {6.0, -20.0, 10.0};
    DsVec3 result;
    ds_vec3_mul_el(&result, &a, &b);
    DS_CHECK_NEAR(result.x, expected.x, 0);
    DS_CHECK_NEAR(result.y, expected.y, 0);
    DS_CHECK_NEAR(result.z, expected.z, 0);
}


static void test_vec3_basis_from_dir_six_pairs(void) {
    /* Every ordered pair of different axes, cyclic first. The inputs are not
     * unit length, have three different nonzero components and are 58-100 deg
     * apart. */
    const struct {
        DsAxis dir_axis;
        DsAxis ref_axis;
        DsVec3 dir;
        DsVec3 ref;
    } cases[] = {
        {DS_AXIS_X, DS_AXIS_Y, { 6.0,  1.0,  2.0}, { 1.0,  3.0,  1.0}},
        {DS_AXIS_Y, DS_AXIS_Z, { 1.0,  5.0, -2.0}, { 3.0,  1.0,  2.0}},
        {DS_AXIS_Z, DS_AXIS_X, {-2.0,  1.0,  4.0}, { 1.0, -3.0,  2.0}},
        {DS_AXIS_Y, DS_AXIS_X, { 3.0, -2.0,  5.0}, {-1.0,  4.0,  2.0}},
        {DS_AXIS_Z, DS_AXIS_Y, {-4.0,  2.0, -1.0}, { 2.0,  1.0, -3.0}},
        {DS_AXIS_X, DS_AXIS_Z, { 2.0, -3.0, -5.0}, { 4.0,  1.0, -2.0}},
    };
    /* Round-off is a few DBL_EPSILON for every quantity checked (all of order
     * 1); a wrong slot or sign gives an error of order 1. */
    const double tol = 1e-14;

    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        int failures_before = ds_test_failures;

        DsVec3 out[3];
        for (size_t k = 0; k < 3; ++k) {
            out[k] = (DsVec3){NAN, NAN, NAN};
        }
        ds_vec3_basis_from_dir(&out[0], &out[1], &out[2], &cases[c].dir,
                               &cases[c].ref, cases[c].dir_axis,
                               cases[c].ref_axis);

        /* Direction axis: dir normalized. */
        DsVec3 p;
        ds_vec3_normalize(&p, &cases[c].dir);
        const DsVec3 *d = &out[cases[c].dir_axis];
        DS_CHECK_NEAR(d->x, p.x, tol);
        DS_CHECK_NEAR(d->y, p.y, tol);
        DS_CHECK_NEAR(d->z, p.z, tol);

        /* Reference axis: perpendicular to dir (checked below with the other
         * pairs), in the plane of dir and ref, on the side of ref. These
         * properties fix it without repeating the projection. */
        DsVec3 r;
        ds_vec3_normalize(&r, &cases[c].ref);
        DsVec3 normal;
        ds_vec3_cross(&normal, &p, &r);
        const DsVec3 *s = &out[cases[c].ref_axis];
        DS_CHECK_NEAR(ds_vec3_dot(s, &normal), 0.0, tol);
        DS_CHECK(ds_vec3_dot(s, &r) > 0.0);

        /* All three: orthonormal (R R^T = I) and right-handed (det R = +1). */
        for (size_t i = 0; i < 3; ++i) {
            for (size_t j = 0; j < 3; ++j) {
                DS_CHECK_NEAR(ds_vec3_dot(&out[i], &out[j]),
                              i == j ? 1.0 : 0.0, tol);
            }
        }
        DsVec3 yz;
        ds_vec3_cross(&yz, &out[1], &out[2]);
        DS_CHECK_NEAR(ds_vec3_dot(&out[0], &yz), 1.0, tol);

        if (ds_test_failures != failures_before) {
            fprintf(stderr, "  in case %zu (dir_axis %d, ref_axis %d)\n", c,
                    (int)cases[c].dir_axis, (int)cases[c].ref_axis);
        }
    }
}

static void test_vec3_normalize_tiny(void) {
    /* Only an exactly zero vector has no direction; a short one is valid. */
    DsVec3 v = {3e-20, 4e-20, 0.0};
    DsVec3 n;
    ds_vec3_normalize(&n, &v);
    DS_CHECK_NEAR(n.x, 0.6, 4 * DBL_EPSILON);
    DS_CHECK_NEAR(n.y, 0.8, 4 * DBL_EPSILON);
    DS_CHECK_NEAR(n.z, 0.0, 0);
}

static void test_vec3_basis_from_dir_rejects_degenerate(void) {
    const struct {
        const char *name;
        DsVec3 dir;
        DsVec3 ref;
    } cases[] = {
        {"parallel",       {1.0, 2.0, 3.0},   {1.0, 2.0, 3.0}},
        {"antiparallel",   {1.0, 2.0, 3.0},   {-1.0, -2.0, -3.0}},
        {"parallel long",  {1.0, 2.0, 3.0},   {1e9, 2e9, 3e9}},
        {"parallel short", {1.0, 2.0, 3.0},   {1e-9, 2e-9, 3e-9}},
        /* sin(angle) = 0.9e-3, limit 1e-3 */
        {"below limit",    {0.9e-3, 1.0, 0.0}, {0.0, 1.0, 0.0}},
        {"below, anti",    {0.9e-3, 1.0, 0.0}, {0.0, -1.0, 0.0}},
        {"zero dir",       {0.0, 0.0, 0.0},   {0.0, 1.0, 0.0}},
        {"zero ref",       {1.0, 0.0, 0.0},   {0.0, 0.0, 0.0}},
        {"NaN dir",        {NAN, 1.0, 0.0},   {0.0, 1.0, 0.0}},
        {"NaN ref",        {1.0, 0.0, 0.0},   {0.0, 1.0, NAN}},
        {"inf dir",        {INFINITY, 0.0, 0.0}, {0.0, 1.0, 0.0}},
        {"inf ref",        {1.0, 0.0, 0.0},   {0.0, INFINITY, 0.0}},
    };

    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        int failures_before = ds_test_failures;

        DsVec3 out[3] = {{9.0, 9.0, 9.0}, {9.0, 9.0, 9.0}, {9.0, 9.0, 9.0}};
        DS_CHECK(!ds_vec3_basis_from_dir(&out[0], &out[1], &out[2],
                                         &cases[c].dir, &cases[c].ref,
                                         DS_AXIS_X, DS_AXIS_Y));
        /* Outputs must be left alone. */
        for (size_t i = 0; i < 3; ++i) {
            DS_CHECK_NEAR(out[i].x, 9.0, 0);
            DS_CHECK_NEAR(out[i].y, 9.0, 0);
            DS_CHECK_NEAR(out[i].z, 9.0, 0);
        }

        if (ds_test_failures != failures_before) {
            fprintf(stderr, "  in case \"%s\"\n", cases[c].name);
        }
    }
}

static void test_vec3_basis_from_dir_near_threshold(void) {
    /* sin(angle) ~ 1.14e-3, just above the limit of 1e-3. The projection of
     * ref cancels all but ~1e-3 of it, so round-off grows to ~DBL_EPSILON/1e-3;
     * hence a looser tolerance than in the six-pair test. */
    const double tol = 1e-12;
    DsVec3 dir = {1.1e-3, 1.0, 0.3e-3};
    DsVec3 ref = {0.0, 1.0, 0.0};
    DsVec3 out[3] = {{NAN, NAN, NAN}, {NAN, NAN, NAN}, {NAN, NAN, NAN}};
    DS_CHECK(ds_vec3_basis_from_dir(&out[0], &out[1], &out[2], &dir, &ref,
                                    DS_AXIS_X, DS_AXIS_Y));

    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < 3; ++j) {
            DS_CHECK_NEAR(ds_vec3_dot(&out[i], &out[j]), i == j ? 1.0 : 0.0,
                          tol);
        }
    }
    DsVec3 yz;
    ds_vec3_cross(&yz, &out[1], &out[2]);
    DS_CHECK_NEAR(ds_vec3_dot(&out[0], &yz), 1.0, tol);
}

static void test_vec3_basis_from_dir_ignores_length(void) {
    /* Perpendicular but very short inputs: a valid frame, with ref on the
     * requested axis and not replaced by some other direction. */
    DsVec3 dir = {1e-13, 0.0, 0.0};
    DsVec3 ref = {0.0, 0.0, 1e-13};
    DsVec3 x = {NAN, NAN, NAN}, y = x, z = x;
    DS_CHECK(ds_vec3_basis_from_dir(&x, &y, &z, &dir, &ref, DS_AXIS_X,
                                    DS_AXIS_Y));
    DS_CHECK_NEAR(x.x, 1.0, DBL_EPSILON);
    DS_CHECK_NEAR(y.z, 1.0, DBL_EPSILON);
    DS_CHECK_NEAR(z.y, -1.0, DBL_EPSILON);
}

/* Orientation -> angles -> orientation. Compares the vectors: at the poles
 * only a combination of beta and phi is defined, not each angle. */
static void check_orientation_round_trip(const DsVec3 *a1, const DsVec3 *a2) {
    const double tol = 1e-14;
    double theta, beta, phi;
    ds_vec3_orientation_to_angles(a1, a2, &theta, &beta, &phi);
    DS_CHECK(theta >= 0.0 && theta <= 180.0);

    DsVec3 b1, b2;
    ds_vec3_angles_to_orientation(theta, beta, phi, &b1, &b2);
    DS_CHECK_NEAR(ds_vec3_diff(&b1, a1), 0.0, tol);
    DS_CHECK_NEAR(ds_vec3_diff(&b2, a2), 0.0, tol);
}

static void test_vec3_orientation_angles_round_trip(void) {
    /* Both poles and points very close to them included. */
    const double thetas[] = {0.0,  1e-10, 1e-7, 1e-3, 20.0, 50.0, 90.0,
                             130.0, 180.0 - 1e-7, 180.0 - 1e-10, 180.0};
    for (size_t i = 0; i < sizeof thetas / sizeof thetas[0]; ++i) {
        for (int beta = -180; beta <= 180; beta += 30) {
            for (int phi = -180; phi <= 180; phi += 30) {
                int failures_before = ds_test_failures;
                DsVec3 a1, a2;
                ds_vec3_angles_to_orientation(thetas[i], beta, phi, &a1, &a2);
                check_orientation_round_trip(&a1, &a2);
                if (ds_test_failures != failures_before) {
                    fprintf(stderr, "  in case theta %.12g, beta %d, phi %d\n",
                            thetas[i], beta, phi);
                }
            }
        }
    }

    /* Away from the poles the angles themselves are unique. */
    DsVec3 a1, a2;
    double theta, beta, phi;
    ds_vec3_angles_to_orientation(50.0, 70.0, -120.0, &a1, &a2);
    ds_vec3_orientation_to_angles(&a1, &a2, &theta, &beta, &phi);
    DS_CHECK_NEAR(theta, 50.0, 1e-12);
    DS_CHECK_NEAR(beta, 70.0, 1e-12);
    DS_CHECK_NEAR(phi, -120.0, 1e-12);
}

static void test_vec3_orientation_angles_on_axis(void) {
    /* a1 exactly on the x axis; the sign of zero changes phi (0 or 180 deg). */
    const DsVec3 a1[] = {{1.0, 0.0, 0.0},   {1.0, -0.0, 0.0},
                         {1.0, -0.0, -0.0}, {-1.0, 0.0, 0.0},
                         {-1.0, -0.0, 0.0}, {-1.0, -0.0, -0.0}};
    const DsVec3 a2 = {0.0, 0.6, 0.8};
    for (size_t i = 0; i < sizeof a1 / sizeof a1[0]; ++i) {
        int failures_before = ds_test_failures;
        check_orientation_round_trip(&a1[i], &a2);
        if (ds_test_failures != failures_before) {
            fprintf(stderr, "  in case %zu\n", i);
        }
    }

    /* x component rounded to just above 1: acos would give NaN. */
    double theta, beta, phi;
    DsVec3 over = {1.0 + DBL_EPSILON, 0.0, 0.0};
    ds_vec3_orientation_to_angles(&over, &a2, &theta, &beta, &phi);
    DS_CHECK_NEAR(theta, 0.0, 0);
}
