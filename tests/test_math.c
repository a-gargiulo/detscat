#include "ds_test.h"

#include "ds_math.h"

#include <complex.h>
#include <float.h>

static void test_cvec3_vdot_known_value(void);
static void test_cvec3_vdot_self_is_norm_squared(void);

int main(void) {
    DS_RUN(test_cvec3_vdot_known_value);
    DS_RUN(test_cvec3_vdot_self_is_norm_squared);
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
