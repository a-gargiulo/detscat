#include "ds_test.h"

#include "detscat.h"
#include "ds_ddscat.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

/* DS_TEST_DATA_DIR is set by tests/CMakeLists.txt (tests/data/ with trailing slash). */

static void test_par_single_wavelength_and_radius(void);
static void test_par_single_wavelength_many_orientations(void);

int main(void) {
    DsError *err = ds_error_create();
    if (!err || !ds_init(err)) return 1;

    DS_RUN(test_par_single_wavelength_and_radius);
    DS_RUN(test_par_single_wavelength_many_orientations);

    ds_shutdown();
    ds_error_destroy(&err);
    return DS_TEST_RESULT();
}

/* A run with one wavelength and one radius ('LIN' with howmany = 1) has exactly those
 * values; the grid step (max - min)/(n - 1) must not turn them into NaN. */
static void test_par_single_wavelength_and_radius(void) {
    DsError *err = ds_error_create();
    DsDdscatParams par = {0};

    bool ok = ds_ddscat_par_load(DS_TEST_DATA_DIR "test_sphere/ddscat.par", &par, err);
    DS_CHECK(ok);
    if (ok) {
        DS_CHECK(par.n_wavelengths == 1);
        DS_CHECK(par.n_radii == 1);
        DS_CHECK(par.n_cases == 1);
        if (par.n_wavelengths == 1) DS_CHECK_NEAR(par.wavelengths[0], 0.532, 0.0);
        if (par.n_radii == 1) DS_CHECK_NEAR(par.radii[0], 0.25, 0.0);
        for (size_t i = 0; i < par.n_cases; ++i) {
            DS_CHECK_NEAR(par.cases[i].wavelength, 0.532, 0.0);
            DS_CHECK_NEAR(par.cases[i].radius, 0.25, 0.0);
        }
    }

    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
}

static void test_par_single_wavelength_many_orientations(void) {
    DsError *err = ds_error_create();
    DsDdscatParams par = {0};

    bool ok = ds_ddscat_par_load(DS_TEST_DATA_DIR "test_spheroid_nth3/ddscat.par", &par,
                                 err);
    DS_CHECK(ok);
    if (ok) {
        DS_CHECK(par.n_cases == 18);
        for (size_t i = 0; i < par.n_cases; ++i) {
            DS_CHECK(isfinite(par.cases[i].wavelength) && isfinite(par.cases[i].radius));
            DS_CHECK_NEAR(par.cases[i].wavelength, 0.532, 0.0);
            DS_CHECK_NEAR(par.cases[i].radius, 0.25, 0.0);
        }
    }

    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
}
