#include "ds_test.h"

#include "detscat.h"
#include "ds_ddscat.h"

#include <complex.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* DS_TEST_DATA_DIR and DS_TEST_TMP_DIR are set by tests/CMakeLists.txt (with trailing slash). */

static void test_par_single_wavelength_and_radius(void);
static void test_par_single_wavelength_many_orientations(void);
static void test_fml_planes_aligned(void);
static void test_fml_truncated_rejected(void);
static void test_fml_extra_row_rejected(void);
static void test_fml_missing_row_rejected(void);
static void test_fml_nonfinite_rejected(void);

int main(void) {
    DsError *err = ds_error_create();
    if (!err || !ds_init(err)) return 1;

    DS_RUN(test_par_single_wavelength_and_radius);
    DS_RUN(test_par_single_wavelength_many_orientations);
    DS_RUN(test_fml_planes_aligned);
    DS_RUN(test_fml_truncated_rejected);
    DS_RUN(test_fml_extra_row_rejected);
    DS_RUN(test_fml_missing_row_rejected);
    DS_RUN(test_fml_nonfinite_rejected);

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


/* --- .fml tests, on tests/data/test_sphere: 91 planes phi = 0, 4, ..., 360 deg, each with
 * 91 rows theta = 0, 2, ..., 180 deg; 29 header lines, then the rows plane by plane. --- */

#define TEST_SPHERE_DIR DS_TEST_DATA_DIR "test_sphere/"
#define TEST_SPHERE_FML TEST_SPHERE_DIR "w000r000k000.fml"
#define TEST_SPHERE_HEADER_LINES 29

/* Load an .fml with the test_sphere .par. Returns the table (free with ds_ddscat_fml_free)
 * or NULL if loading failed. */
static DsDdscatFml *load_test_sphere_fml(const char *fml_path) {
    DsError *err = ds_error_create();
    DsDdscatParams par = {0};
    DsDdscatFml *fml = calloc(1, sizeof(*fml));
    bool ok = fml && ds_ddscat_par_load(TEST_SPHERE_DIR "ddscat.par", &par, err) &&
              ds_ddscat_fml_load(fml_path, fml, &par, err);
    if (!ok) {
        free(fml);  // a failed load has already freed the planes
        fml = NULL;
    }
    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
    return fml;
}

/* Copy test_sphere's .fml to DS_TEST_TMP_DIR/name with one change: line `replace_line`
 * (1-based; 0 = none) replaced by `replacement` (NULL = dropped), the last line dropped,
 * or the last line written twice. Returns false if the copy could not be written. */
static bool write_modified_fml(const char *path, size_t replace_line, const char *replacement,
                               bool drop_last, bool repeat_last) {
    FILE *in = fopen(TEST_SPHERE_FML, "r");
    FILE *out = fopen(path, "w");
    bool ok = in && out;
    char line[512], prev[512] = "";
    size_t n = 0;
    while (ok && fgets(line, sizeof line, in)) {
        if (n > 0 && !(n == replace_line && !replacement)) fputs(prev, out);
        if (++n == replace_line && replacement) {
            snprintf(prev, sizeof prev, "%s\n", replacement);
        } else {
            memcpy(prev, line, sizeof prev);
        }
    }
    if (ok && n > 0 && !drop_last && !(n == replace_line && !replacement)) fputs(prev, out);
    if (ok && repeat_last) fputs(prev, out);
    if (in) fclose(in);
    if (out && fclose(out) != 0) ok = false;
    return ok;
}

/* Every plane holds its own rows. The parser used to drop the first row of each plane
 * after the first, so plane i was shifted by i rows (plane 1 started at theta = 2). */
static void test_fml_planes_aligned(void) {
    DsDdscatFml *fml = load_test_sphere_fml(TEST_SPHERE_FML);
    DS_CHECK(fml != NULL);
    if (!fml) return;

    DS_CHECK(fml->n_fmats == 91);
    for (size_t i = 0; i < fml->n_fmats; ++i) {
        const DsDdscatFmatrix *fm = &fml->fmats[i];
        DS_CHECK_NEAR(fm->phi, 4.0 * (double)i, 0.0);
        DS_CHECK(fm->n_theta == 91);
        for (size_t j = 0; j < fm->n_theta; ++j) {
            DS_CHECK_NEAR(fm->theta[j], 2.0 * (double)j, 0.0);
        }
    }

    // First row after the first plane change: theta 0, phi 4.
    if (fml->n_fmats > 1 && fml->fmats[1].n_theta > 0) {
        DS_CHECK_CNEAR(fml->fmats[1].f11[0], CMPLX(4.725E+00, 3.738E+00), 0.0);
        DS_CHECK_CNEAR(fml->fmats[1].f21[0], CMPLX(-3.304E-01, -2.614E-01), 0.0);
        DS_CHECK_CNEAR(fml->fmats[1].f12[0], CMPLX(3.304E-01, 2.614E-01), 0.0);
        DS_CHECK_CNEAR(fml->fmats[1].f22[0], CMPLX(4.725E+00, 3.738E+00), 0.0);
    }
    // Last row of the file: theta 180, phi 360.
    if (fml->n_fmats == 91 && fml->fmats[90].n_theta == 91) {
        DS_CHECK_CNEAR(fml->fmats[90].f11[90], CMPLX(-3.677E-01, 1.672E-01), 0.0);
        DS_CHECK_CNEAR(fml->fmats[90].f22[90], CMPLX(3.677E-01, -1.672E-01), 0.0);
    }

    ds_ddscat_fml_free(fml);
}

/* A file that ends before the last plane is full used to load, with zeros in the gap. */
static void test_fml_truncated_rejected(void) {
    const char *path = DS_TEST_TMP_DIR "fml_truncated.fml";
    DS_CHECK(write_modified_fml(path, 0, NULL, true, false));
    DsDdscatFml *fml = load_test_sphere_fml(path);
    DS_CHECK(fml == NULL);
    if (fml) ds_ddscat_fml_free(fml);
}

/* Rows after the last plane used to be ignored. */
static void test_fml_extra_row_rejected(void) {
    const char *path = DS_TEST_TMP_DIR "fml_extra_row.fml";
    DS_CHECK(write_modified_fml(path, 0, NULL, false, true));
    DsDdscatFml *fml = load_test_sphere_fml(path);
    DS_CHECK(fml == NULL);
    if (fml) ds_ddscat_fml_free(fml);
}

/* A missing row inside a plane shifts every later row: the theta check must catch it. */
static void test_fml_missing_row_rejected(void) {
    const char *path = DS_TEST_TMP_DIR "fml_missing_row.fml";
    DS_CHECK(write_modified_fml(path, TEST_SPHERE_HEADER_LINES + 50, NULL, false, false));
    DsDdscatFml *fml = load_test_sphere_fml(path);
    DS_CHECK(fml == NULL);
    if (fml) ds_ddscat_fml_free(fml);
}

/* sscanf reads "nan" as a valid double; the parser must reject it. */
static void test_fml_nonfinite_rejected(void) {
    const char *path = DS_TEST_TMP_DIR "fml_nonfinite.fml";
    DS_CHECK(write_modified_fml(path, TEST_SPHERE_HEADER_LINES + 1,
                                "   0.0   0.0        nan  3.747E+00  0.0  0.0  0.0  0.0  "
                                "4.737E+00  3.747E+00",
                                false, false));
    DsDdscatFml *fml = load_test_sphere_fml(path);
    DS_CHECK(fml == NULL);
    if (fml) ds_ddscat_fml_free(fml);
}
