#include "ds_test.h"

#include "ds_math.h"

#include <complex.h>
#include <float.h>
#include <stddef.h>
#include <stdint.h>

static void test_cvec3_vdot_known_value(void);
static void test_cvec3_vdot_self_is_norm_squared(void);
static void test_cvec3_cross_known_value(void);
static void test_cvec3_cross_cyclic(void);
static void test_math_bracket_value_returns_correct_bracket(void);
static void test_math_bracket_value_two_nodes(void);
static void test_vec3_mul_el_known_value(void);

int main(void) {
    DS_RUN(test_cvec3_vdot_known_value);
    DS_RUN(test_cvec3_vdot_self_is_norm_squared);
    DS_RUN(test_cvec3_cross_known_value);
    DS_RUN(test_cvec3_cross_cyclic);
    DS_RUN(test_math_bracket_value_returns_correct_bracket);
    DS_RUN(test_math_bracket_value_two_nodes);
    DS_RUN(test_vec3_mul_el_known_value);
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
