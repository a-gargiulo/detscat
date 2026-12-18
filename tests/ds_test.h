#ifndef DS_TEST_H
#define DS_TEST_H

#include <complex.h>
#include <math.h>
#include <stdio.h>

static int ds_test_failures = 0;

#define DS_CHECK(cond)                                                         \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                    #cond);                                                    \
            ds_test_failures++;                                                \
        }                                                                      \
    } while (0)

/* Real values only: a double complex argument would silently lose its
 * imaginary part here. Use DS_CHECK_CNEAR for complex values. */
#define DS_CHECK_NEAR(a, b, tol)                                               \
    do {                                                                       \
        double ds_a_ = (a), ds_b_ = (b);                                       \
        if (!(fabs(ds_a_ - ds_b_) <= (tol))) {                                 \
            fprintf(stderr, "%s:%d: %s = %.17g, expected %.17g\n", __FILE__,   \
                    __LINE__, #a, ds_a_, ds_b_);                               \
            ds_test_failures++;                                                \
        }                                                                      \
    } while (0)

#define DS_CHECK_CNEAR(a, b, tol)                                              \
    do {                                                                       \
        double complex ds_a_ = (a), ds_b_ = (b);                               \
        if (!(cabs(ds_a_ - ds_b_) <= (tol))) {                                 \
            fprintf(stderr,                                                    \
                    "%s:%d: %s = %.17g%+.17gi, expected %.17g%+.17gi\n",       \
                    __FILE__, __LINE__, #a, creal(ds_a_), cimag(ds_a_),        \
                    creal(ds_b_), cimag(ds_b_));                               \
            ds_test_failures++;                                                \
        }                                                                      \
    } while (0)

/* Runs a test function void f(void); it failed if the counter went up. */
#define DS_RUN(test_fn)                                                        \
    do {                                                                       \
        int ds_before_ = ds_test_failures;                                     \
        test_fn();                                                             \
        fprintf(stderr, "%s %s\n",                                             \
                ds_test_failures == ds_before_ ? "PASS" : "FAIL", #test_fn);   \
    } while (0)

/* Return value for main: 0 if all checks passed, 1 otherwise. */
#define DS_TEST_RESULT() (ds_test_failures ? 1 : 0)

#endif  // DS_TEST_H
