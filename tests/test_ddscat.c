#include "ds_test.h"

#include "detscat.h"
#include "ds_ddscat.h"
#include "ds_math.h"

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
static void test_par_all_data_accepted(void);
static void test_par_orientations_match_fml_headers(void);
static void test_par_single_theta(void);
static void test_par_cmdfrm_rejected(void);
static void test_par_iorth_rejected(void);
static void test_par_nambient_rejected(void);
static void test_par_e01_rejected(void);
static void test_par_long_method_rejected(void);
static void test_fml_planes_aligned(void);
static void test_fml_truncated_rejected(void);
static void test_fml_extra_row_rejected(void);
static void test_fml_missing_row_rejected(void);
static void test_fml_nonfinite_rejected(void);
static void test_fml_header_angles(void);
static void test_fml_missing_angle_rejected(void);
static void test_fml_optical_theorem(void);
static void test_fmatrix_exact_at_nodes(void);
static void test_fmatrix_linear_between_nodes(void);
static void test_fmatrix_phi_wraps(void);
static void test_fmatrix_outside_theta_rejected(void);
static void test_fmatrix_partial_phi_table(void);
static void test_fmatrix_single_plane(void);

int main(void) {
    DsError *err = ds_error_create();
    if (!err || !ds_init(err)) return 1;

    DS_RUN(test_par_single_wavelength_and_radius);
    DS_RUN(test_par_single_wavelength_many_orientations);
    DS_RUN(test_par_all_data_accepted);
    DS_RUN(test_par_orientations_match_fml_headers);
    DS_RUN(test_par_single_theta);
    DS_RUN(test_par_cmdfrm_rejected);
    DS_RUN(test_par_iorth_rejected);
    DS_RUN(test_par_nambient_rejected);
    DS_RUN(test_par_e01_rejected);
    DS_RUN(test_par_long_method_rejected);
    DS_RUN(test_fml_planes_aligned);
    DS_RUN(test_fml_truncated_rejected);
    DS_RUN(test_fml_extra_row_rejected);
    DS_RUN(test_fml_missing_row_rejected);
    DS_RUN(test_fml_nonfinite_rejected);
    DS_RUN(test_fml_header_angles);
    DS_RUN(test_fml_missing_angle_rejected);
    DS_RUN(test_fml_optical_theorem);
    DS_RUN(test_fmatrix_exact_at_nodes);
    DS_RUN(test_fmatrix_linear_between_nodes);
    DS_RUN(test_fmatrix_phi_wraps);
    DS_RUN(test_fmatrix_outside_theta_rejected);
    DS_RUN(test_fmatrix_partial_phi_table);
    DS_RUN(test_fmatrix_single_plane);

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

static void test_par_all_data_accepted(void) {
    const char *const paths[] = {
        DS_TEST_DATA_DIR "test_sphere/ddscat.par",
        DS_TEST_DATA_DIR "test_sphere_phi90/ddscat.par",
        DS_TEST_DATA_DIR "test_spheroid_nth2/ddscat.par",
        DS_TEST_DATA_DIR "test_spheroid_nth3/ddscat.par",
    };
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        DsError *err = ds_error_create();
        DsDdscatParams par = {0};
        bool ok = ds_ddscat_par_load(paths[i], &par, err);
        DS_CHECK(ok);
        if (!ok) fprintf(stderr, "  %s: %s\n", paths[i], ds_error_message(err));
        ds_ddscat_par_free(&par);
        ds_error_destroy(&err);
    }
}

/* The angles DDSCAT wrote into an .fml header, in degrees with 3 decimals. */
static bool read_fml_angles(const char *path, double *beta, double *theta, double *phi) {
    FILE *in = fopen(path, "r");
    int n_found = 0;
    char line[512];
    while (in && n_found < 3 && fgets(line, sizeof line, in)) {
        n_found += sscanf(line, " BETA = %lf", beta) == 1;
        n_found += sscanf(line, " THETA= %lf", theta) == 1;
        n_found += sscanf(line, " PHI = %lf", phi) == 1;
    }
    if (in) fclose(in);
    return n_found == 3;
}

/* The orientations computed from the ranges in ddscat.par, and their order, are the ones
 * DDSCAT used. Even NTHETA (nth2): midpoints in cos(theta); odd (nth3): both ends included.
 * Odd NTHETA used to be divided by THETMX - 1 (theta = 0, 8.6, 12.2 instead of 0, 60, 90). */
static void test_par_orientations_match_fml_headers(void) {
    const char *const dirs[] = {
        DS_TEST_DATA_DIR "test_sphere/", DS_TEST_DATA_DIR "test_sphere_phi90/",
        DS_TEST_DATA_DIR "test_spheroid_nth2/", DS_TEST_DATA_DIR "test_spheroid_nth3/"};
    const size_t n_cases[] = {1, 1, 12, 18};
    const double tol = 5.1e-4;  // the header has 3 decimals

    for (size_t d = 0; d < sizeof dirs / sizeof dirs[0]; ++d) {
        char path[512];
        snprintf(path, sizeof path, "%sddscat.par", dirs[d]);
        DsError *err = ds_error_create();
        DsDdscatParams par = {0};
        bool ok = ds_ddscat_par_load(path, &par, err);
        DS_CHECK(ok);
        DS_CHECK(par.n_cases == n_cases[d]);

        for (size_t c = 0; ok && c < par.n_cases; ++c) {
            const DsDdscatCase *id = &par.cases[c];
            double beta = NAN, theta = NAN, phi = NAN;
            snprintf(path, sizeof path, "%sw%03dr%03dk%03d.fml", dirs[d], id->w, id->r, id->k);
            DS_CHECK(read_fml_angles(path, &beta, &theta, &phi));
            int failures_before = ds_test_failures;
            DS_CHECK_NEAR(id->orientation.beta, beta, tol);
            DS_CHECK_NEAR(id->orientation.theta, theta, tol);
            DS_CHECK_NEAR(id->orientation.phi, phi, tol);
            if (ds_test_failures != failures_before) fprintf(stderr, "  in %s\n", path);
        }
        ds_ddscat_par_free(&par);
        ds_error_destroy(&err);
    }
}

/* Write a copy of test_sphere's ddscat.par in which the line containing `key` is replaced by
 * `replacement` (NULL = dropped). */
static void write_modified_par(const char *path, const char *key, const char *replacement) {
    FILE *in = fopen(DS_TEST_DATA_DIR "test_sphere/ddscat.par", "r");
    FILE *out = fopen(path, "w");
    size_t n_changed = 0;
    char line[512];
    while (in && out && fgets(line, sizeof line, in)) {
        if (!strstr(line, key)) {
            fputs(line, out);
        } else {
            n_changed++;
            if (replacement) fprintf(out, "%s\n", replacement);
        }
    }
    DS_CHECK(n_changed == 1);
    if (in) fclose(in);
    if (out) fclose(out);
}

/* NTHETA = 1 with a range: the mean of the two cosines (DDSCAT, orient.f90), here
 * cos(theta) = 0.5. There is no DDSCAT run of this case to compare with. */
static void test_par_single_theta(void) {
    const char *path = DS_TEST_TMP_DIR "single_theta.par";
    write_modified_par(path, "NTHETA", "0. 90. 1 = THETMI, THETMX, NTHETA");

    DsError *err = ds_error_create();
    DsDdscatParams par = {0};
    bool ok = ds_ddscat_par_load(path, &par, err);
    DS_CHECK(ok);
    DS_CHECK(par.n_cases == 1);
    if (ok && par.n_cases == 1) DS_CHECK_NEAR(par.cases[0].orientation.theta, 60.0, 1e-11);
    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
}

/* A ddscat.par modified as in write_modified_par must be rejected with `expected` in the
 * message. */
static void check_par_rejected(const char *key, const char *replacement,
                               const char *expected) {
    const char *path = DS_TEST_TMP_DIR "modified.par";
    write_modified_par(path, key, replacement);

    DsError *err = ds_error_create();
    DsDdscatParams par = {0};
    bool ok = ds_ddscat_par_load(path, &par, err);
    DS_CHECK(!ok);
    if (!ok && !strstr(ds_error_message(err), expected)) {
        fprintf(stderr, "  message '%s' lacks '%s'\n", ds_error_message(err), expected);
        ds_test_failures++;
    }
    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
}

/* The comment names both frames, as in DDSCAT's own files: only the value counts. */
static void test_par_cmdfrm_rejected(void) {
    const char *comment_only = " = CMDFRM (LFRAME, TFRAME for Lab Frame or Target Frame)";
    check_par_rejected("CMDFRM", "'TFRAME' = CMDFRM (LFRAME, TFRAME for Lab Frame or "
                                 "Target Frame)", "but got 'TFRAME' at line 47");
    check_par_rejected("CMDFRM", "'LFRAME_and_much_more_text' = CMDFRM", "must be 'LFRAME'");
    check_par_rejected("CMDFRM", "'' = CMDFRM (LFRAME, TFRAME)", "Invalid CMDFRM format");
    check_par_rejected("CMDFRM", comment_only, "Invalid CMDFRM format");
    check_par_rejected("CMDFRM", NULL, "No CMDFRM line found");
}

static void test_par_iorth_rejected(void) {
    check_par_rejected("IORTH", "1 = IORTH  (=1 to do only pol. state e01; =2 to also do "
                                "orth. pol. state)", "IORTH must be 2, but got 1 at line 34");
    check_par_rejected("IORTH", "-1 = IORTH", "but got -1");
    check_par_rejected("IORTH", "= IORTH  (=1 to do only pol. state e01)",
                       "Invalid IORTH format");
    check_par_rejected("IORTH", NULL, "No IORTH line found");
}

static void test_par_nambient_rejected(void) {
    check_par_rejected("NAMBIENT", "1.3300 = NAMBIENT",
                       "NAMBIENT must be 1, but got 1.33 at line 29");
    check_par_rejected("NAMBIENT", "1.0003 = NAMBIENT", "but got 1.0003");
    check_par_rejected("NAMBIENT", "nan = NAMBIENT", "NAMBIENT must be 1");
    check_par_rejected("NAMBIENT", "= NAMBIENT", "Invalid NAMBIENT format");
    check_par_rejected("NAMBIENT", NULL, "No NAMBIENT line found");
}

static void test_par_e01_rejected(void) {
    const char *key = "Polarization state";
    check_par_rejected(key, "(0,0) (0.,0.) (1.,0.) = Polarization state e01 (k along x axis)",
                       "must be (0, 1, 0), but got (0+0i, 0+0i, 1+0i)");
    /* Circular, and a phase factor i: both change the meaning of the coefficients */
    check_par_rejected(key, "(0,0) (1.,0.) (0.,1.) = Polarization state e01 (k along x axis)",
                       "but got (0+0i, 1+0i, 0+1i)");
    check_par_rejected(key, "(0,0) (0.,1.) (0.,0.) = Polarization state e01 (k along x axis)",
                       "but got (0+0i, 0+1i, 0+0i)");
    check_par_rejected(key, NULL, "but got (0+0i, 0+0i, 0+0i)");
}

/* Only 7 characters and the final '\0' fit into `method`; 8 used to overflow it by one. */
static void test_par_long_method_rejected(void) {
    check_par_rejected("= wavelengths", "0.532 0.532 1 'LINEAR_LONG' = wavelengths",
                       "method 'LINEAR_'");
}


/* --- .fml tests, on tests/data/test_sphere: 91 planes phi = 0, 4, ..., 360 deg, each with
 * 91 rows theta = 0, 2, ..., 180 deg; 29 header lines, then the rows plane by plane. --- */

#define TEST_SPHERE_DIR DS_TEST_DATA_DIR "test_sphere/"
#define TEST_SPHERE_FML TEST_SPHERE_DIR "w000r000k000.fml"
#define TEST_SPHERE_HEADER_LINES 29

/* Load an .fml with the given .par. Returns the table (free with ds_ddscat_fml_free) or
 * NULL if loading failed. */
static DsDdscatFml *load_fml(const char *par_path, const char *fml_path) {
    DsError *err = ds_error_create();
    DsDdscatParams par = {0};
    DsDdscatFml *fml = calloc(1, sizeof(*fml));
    bool ok = fml && ds_ddscat_par_load(par_path, &par, err) &&
              ds_ddscat_fml_load(fml_path, fml, &par, err);
    if (!ok) {
        free(fml);  // a failed load has already freed the planes
        fml = NULL;
    }
    ds_ddscat_par_free(&par);
    ds_error_destroy(&err);
    return fml;
}

/* Load an .fml with the test_sphere .par. */
static DsDdscatFml *load_test_sphere_fml(const char *fml_path) {
    return load_fml(TEST_SPHERE_DIR "ddscat.par", fml_path);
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

/* The orientation in the .fml header is stored with the table. k009: three different angles. */
static void test_fml_header_angles(void) {
    DsDdscatFml *fml = load_fml(DS_TEST_DATA_DIR "test_spheroid_nth2/ddscat.par",
                                DS_TEST_DATA_DIR "test_spheroid_nth2/w000r000k009.fml");
    DS_CHECK(fml != NULL);
    if (!fml) return;
    DS_CHECK_NEAR(fml->beta, 60.0, 0.0);
    DS_CHECK_NEAR(fml->theta, 75.522, 0.0);
    DS_CHECK_NEAR(fml->phi, 90.0, 0.0);
    ds_ddscat_fml_free(fml);
}

/* Header lines 22, 23, 24 are BETA, THETA, PHI: all three are needed. */
static void test_fml_missing_angle_rejected(void) {
    const char *path = DS_TEST_TMP_DIR "fml_missing_angle.fml";
    for (size_t line = 22; line <= 24; ++line) {
        DS_CHECK(write_modified_fml(path, line, NULL, false, false));
        DsError *err = ds_error_create();
        DsDdscatParams par = {0};
        DsDdscatFml fml = {0};
        DS_CHECK(ds_ddscat_par_load(TEST_SPHERE_DIR "ddscat.par", &par, err));
        DS_CHECK(!ds_ddscat_fml_load(path, &fml, &par, err));
        DS_CHECK(strstr(ds_error_message(err), "BETA, THETA, or PHI") != NULL);
        ds_ddscat_par_free(&par);
        ds_error_destroy(&err);
    }
}


/* --- ds_ddscat_get_fmatrix: angles in degrees, DDSCAT lab frame. --- */

static void check_fmatrix_equal(const DsCMat2 *a, const DsCMat2 *b, double tol) {
    DS_CHECK_CNEAR(a->f11, b->f11, tol);
    DS_CHECK_CNEAR(a->f12, b->f12, tol);
    DS_CHECK_CNEAR(a->f21, b->f21, tol);
    DS_CHECK_CNEAR(a->f22, b->f22, tol);
}

/* Q_ext for both incident polarizations from a DDSCAT .sca file: the first number of the
 * first "JO=1:" and "JO=2:" lines. */
static bool read_sca_qext(const char *path, double qext[2]) {
    FILE *in = fopen(path, "r");
    bool found[2] = {false, false};
    char line[512];
    while (in && !(found[0] && found[1]) && fgets(line, sizeof line, in)) {
        if (!found[0]) found[0] = sscanf(line, " JO=1: %lf", &qext[0]) == 1;
        if (!found[1]) found[1] = sscanf(line, " JO=2: %lf", &qext[1]) == 1;
    }
    if (in) fclose(in);
    return found[0] && found[1];
}

/* Optical theorem: 4 Im f(forward) / (k a)^2 = Q_ext, for every case, both polarizations and
 * every phi plane. DDSCAT computes Q_ext separately, so this checks how the tables are read
 * (rows, columns, polarizations) and the convention: no extra factor i, although the .fml
 * header text has one (Eq. 5), and outgoing waves e^{+ikr}. */
static void test_fml_optical_theorem(void) {
    const char *const dirs[] = {
        DS_TEST_DATA_DIR "test_sphere/", DS_TEST_DATA_DIR "test_sphere_phi90/",
        DS_TEST_DATA_DIR "test_spheroid_nth2/", DS_TEST_DATA_DIR "test_spheroid_nth3/"};
    const double pi = acos(-1.0);
    size_t n_checked = 0;

    for (size_t d = 0; d < sizeof dirs / sizeof dirs[0]; ++d) {
        char path[512], par_path[512];
        snprintf(par_path, sizeof par_path, "%sddscat.par", dirs[d]);
        DsError *err = ds_error_create();
        DsDdscatParams par = {0};
        bool par_ok = ds_ddscat_par_load(par_path, &par, err);
        DS_CHECK(par_ok);

        for (size_t c = 0; par_ok && c < par.n_cases; ++c) {
            const DsDdscatCase *id = &par.cases[c];
            double ka = 2.0 * pi * id->radius / id->wavelength;
            double qext[2] = {0.0, 0.0};

            snprintf(path, sizeof path, "%sw%03dr%03dk%03d.sca", dirs[d], id->w, id->r, id->k);
            bool sca_ok = read_sca_qext(path, qext);
            DS_CHECK(sca_ok);
            snprintf(path, sizeof path, "%sw%03dr%03dk%03d.fml", dirs[d], id->w, id->r, id->k);
            DsDdscatFml *fml = load_fml(par_path, path);
            DS_CHECK(fml != NULL);
            if (!sca_ok || !fml) {
                if (fml) ds_ddscat_fml_free(fml);
                continue;
            }

            int failures_before = ds_test_failures;
            for (size_t i = 0; i < fml->n_fmats; ++i) {
                const DsDdscatFmatrix *fm = &fml->fmats[i];
                DS_CHECK_NEAR(fm->theta[0], 0.0, 0.0);
                /* Forward: from (theta_s, phi_s) back to the fixed axes (e01, e02) */
                double cos_phi = cos(fm->phi * pi / 180.0);
                double sin_phi = sin(fm->phi * pi / 180.0);
                double complex f_e01 = cos_phi * fm->f11[0] - sin_phi * fm->f21[0];
                double complex f_e02 = sin_phi * fm->f12[0] + cos_phi * fm->f22[0];
                /* The .fml values have 4 significant digits */
                DS_CHECK_NEAR(4.0 * cimag(f_e01) / (ka * ka), qext[0], 5e-4 * qext[0]);
                DS_CHECK_NEAR(4.0 * cimag(f_e02) / (ka * ka), qext[1], 5e-4 * qext[1]);
                n_checked++;
            }
            if (ds_test_failures != failures_before) fprintf(stderr, "  in %s\n", path);
            ds_ddscat_fml_free(fml);
        }
        ds_ddscat_par_free(&par);
        ds_error_destroy(&err);
    }
    DS_CHECK(n_checked > 0);
}

/* At a table node the result is the stored value, exactly. */
static void test_fmatrix_exact_at_nodes(void) {
    DsDdscatFml *fml = load_test_sphere_fml(TEST_SPHERE_FML);
    DS_CHECK(fml != NULL);
    if (!fml) return;

    DsCMat2 F;
    DS_CHECK(ds_ddscat_get_fmatrix(fml, 4.0, 2.0, &F));  // plane 1, row 1
    DsCMat2 node = {fml->fmats[1].f11[1], fml->fmats[1].f12[1], fml->fmats[1].f21[1],
                    fml->fmats[1].f22[1]};
    check_fmatrix_equal(&F, &node, 0.0);

    ds_ddscat_fml_free(fml);
}

/* Halfway between two planes and two theta rows: the mean of the four corner values. */
static void test_fmatrix_linear_between_nodes(void) {
    DsDdscatFml *fml = load_test_sphere_fml(TEST_SPHERE_FML);
    DS_CHECK(fml != NULL);
    if (!fml) return;

    DsCMat2 F;
    DS_CHECK(ds_ddscat_get_fmatrix(fml, 2.0, 1.0, &F));  // phi 0..4, theta 0..2
    const DsDdscatFmatrix *p0 = &fml->fmats[0], *p1 = &fml->fmats[1];
    DsCMat2 mean = {0.25 * (p0->f11[0] + p0->f11[1] + p1->f11[0] + p1->f11[1]),
                    0.25 * (p0->f12[0] + p0->f12[1] + p1->f12[0] + p1->f12[1]),
                    0.25 * (p0->f21[0] + p0->f21[1] + p1->f21[0] + p1->f21[1]),
                    0.25 * (p0->f22[0] + p0->f22[1] + p1->f22[0] + p1->f22[1])};
    check_fmatrix_equal(&F, &mean, 1e-14);

    ds_ddscat_fml_free(fml);
}

/* phi from atan2 lies in (-180, 180]; the table covers 0..360. Equivalent azimuths must give
 * the same result (they used to be extrapolated from the first two planes). */
static void test_fmatrix_phi_wraps(void) {
    DsDdscatFml *fml = load_test_sphere_fml(TEST_SPHERE_FML);
    DS_CHECK(fml != NULL);
    if (!fml) return;

    const double pairs[][2] = {{-90.0, 270.0}, {-178.5, 181.5}, {450.0, 90.0},
                               {-360.0, 0.0}, {-1e-12, 0.0}};
    for (size_t k = 0; k < sizeof pairs / sizeof pairs[0]; ++k) {
        DsCMat2 Fa, Fb;
        DS_CHECK(ds_ddscat_get_fmatrix(fml, pairs[k][0], 37.0, &Fa));
        DS_CHECK(ds_ddscat_get_fmatrix(fml, pairs[k][1], 37.0, &Fb));
        check_fmatrix_equal(&Fa, &Fb, 0.0);
    }

    ds_ddscat_fml_free(fml);
}

/* theta outside the table, or a non-finite angle, is an error and leaves F unchanged;
 * round-off at the ends (acos) is not. */
static void test_fmatrix_outside_theta_rejected(void) {
    DsDdscatFml *fml = load_test_sphere_fml(TEST_SPHERE_FML);
    DS_CHECK(fml != NULL);
    if (!fml) return;

    const DsCMat2 unset = {CMPLX(7.0, 7.0), CMPLX(7.0, 7.0), CMPLX(7.0, 7.0),
                           CMPLX(7.0, 7.0)};
    const double bad[][2] = {{10.0, 180.5}, {10.0, -0.5}, {10.0, NAN},
                             {NAN, 10.0},   {INFINITY, 10.0}};
    for (size_t k = 0; k < sizeof bad / sizeof bad[0]; ++k) {
        DsCMat2 F = unset;
        DS_CHECK(!ds_ddscat_get_fmatrix(fml, bad[k][0], bad[k][1], &F));
        check_fmatrix_equal(&F, &unset, 0.0);
    }

    DsCMat2 F_end, F_roundoff;
    DS_CHECK(ds_ddscat_get_fmatrix(fml, 10.0, 180.0, &F_end));
    DS_CHECK(ds_ddscat_get_fmatrix(fml, 10.0, 180.0 + 1e-12, &F_roundoff));
    check_fmatrix_equal(&F_roundoff, &F_end, 0.0);

    ds_ddscat_fml_free(fml);
}

/* test_sphere_phi90 has planes phi = 0..88 only: wrapping still applies, but azimuths in
 * the uncovered part of the period are errors (no interpolation across the gap). */
static void test_fmatrix_partial_phi_table(void) {
    DsDdscatFml *fml = load_fml(DS_TEST_DATA_DIR "test_sphere_phi90/ddscat.par",
                                DS_TEST_DATA_DIR "test_sphere_phi90/w000r000k000.fml");
    DS_CHECK(fml != NULL);
    if (!fml) return;

    DsCMat2 F, F_ref;
    DS_CHECK(!ds_ddscat_get_fmatrix(fml, 180.0, 37.0, &F));
    DS_CHECK(!ds_ddscat_get_fmatrix(fml, 89.0, 37.0, &F));   // between 88 and 360
    DS_CHECK(!ds_ddscat_get_fmatrix(fml, -90.0, 37.0, &F));  // = 270
    DS_CHECK(ds_ddscat_get_fmatrix(fml, 88.0, 37.0, &F));

    DS_CHECK(ds_ddscat_get_fmatrix(fml, 60.0, 37.0, &F_ref));
    DS_CHECK(ds_ddscat_get_fmatrix(fml, -300.0, 37.0, &F));  // = 60
    check_fmatrix_equal(&F, &F_ref, 0.0);

    ds_ddscat_fml_free(fml);
}

/* One plane: valid only at its own phi (modulo 360), interpolated in theta. */
static void test_fmatrix_single_plane(void) {
    double theta[] = {0.0, 90.0, 180.0};
    double complex f11[] = {1.0, 2.0, 3.0}, f12[] = {4.0, 5.0, 6.0};
    double complex f21[] = {7.0, 8.0, 9.0}, f22[] = {CMPLX(0.0, 1.0), CMPLX(0.0, 2.0),
                                                     CMPLX(0.0, 3.0)};
    DsDdscatFmatrix plane = {.phi = 30.0, .theta = theta, .f11 = f11, .f21 = f21,
                             .f12 = f12, .f22 = f22, .n_theta = 3};
    DsDdscatFml fml = {.refcount = 1, .fmats = &plane, .n_fmats = 1};

    const DsCMat2 expected = {1.5, 4.5, 7.5, CMPLX(0.0, 1.5)};  // theta = 45
    const double ok_phi[] = {30.0, 390.0, -330.0};
    for (size_t k = 0; k < sizeof ok_phi / sizeof ok_phi[0]; ++k) {
        DsCMat2 F;
        DS_CHECK(ds_ddscat_get_fmatrix(&fml, ok_phi[k], 45.0, &F));
        check_fmatrix_equal(&F, &expected, 0.0);
    }

    DsCMat2 F;
    DS_CHECK(!ds_ddscat_get_fmatrix(&fml, 31.0, 45.0, &F));
    DS_CHECK(!ds_ddscat_get_fmatrix(&fml, 210.0, 45.0, &F));
}
