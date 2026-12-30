#include "ds_ddscat.h"

#include "detscat.h"
#include "ds_error.h"
#include "ds_math.h"
#include "ds_str.h"

#include <assert.h>
#include <complex.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// --- Internal helpers (PRIVATE) ---

/* Angles closer than this to a table end count as lying on it, so that round-off in
 * acos/atan2 (e.g. theta = 180.00000000000003) is not reported as out of range. */
#define DS_DDSCAT_ANGLE_EPS 1e-9  // degrees

static double ds_ddscat_snap_to_ends(double x, double first, double last) {
    if (x < first && x >= first - DS_DDSCAT_ANGLE_EPS) return first;
    if (x > last && x <= last + DS_DDSCAT_ANGLE_EPS) return last;
    return x;
}

/* Map phi into the table's period [phi_min, phi_min + 360) if it is not already inside
 * [phi_min, phi_max]. Whether the result is covered by the table is checked by the caller. */
static double ds_ddscat_wrap_phi(double phi, double phi_min, double phi_max) {
    if (phi >= phi_min && phi <= phi_max) return phi;

    double wrapped = phi_min + fmod(phi - phi_min, 360.0);
    if (wrapped < phi_min) wrapped += 360.0;
    // Just below phi_min (by round-off) wraps to just below phi_min + 360: take phi_min.
    if (phi_min + 360.0 - wrapped <= DS_DDSCAT_ANGLE_EPS) wrapped = phi_min;
    return wrapped;
}

/* Interpolate the four amplitudes of one scattering plane in theta, linearly in real and
 * imaginary parts. Returns false if theta is outside the plane's theta range. */
static bool ds_ddscat_interp_theta(const DsDdscatFmatrix *fm, double theta,
                                   double complex f[4]) {
    assert(fm && f);

    theta = ds_ddscat_snap_to_ends(theta, fm->theta[0], fm->theta[fm->n_theta - 1]);

    size_t lo, hi;
    if (!ds_math_bracket_value(fm->theta, fm->n_theta, sizeof(double), 0, theta, &lo,
                               &hi)) {
        return false;
    }

    double t0 = fm->theta[lo], t1 = fm->theta[hi];
    f[0] = ds_math_clinterp(theta, fm->f11[lo], fm->f11[hi], t0, t1);
    f[1] = ds_math_clinterp(theta, fm->f12[lo], fm->f12[hi], t0, t1);
    f[2] = ds_math_clinterp(theta, fm->f21[lo], fm->f21[hi], t0, t1);
    f[3] = ds_math_clinterp(theta, fm->f22[lo], fm->f22[hi], t0, t1);
    return true;
}



// --- Internal helpers (SHARED)
bool ds_ddscat_init(DsDdscat *ddscat, size_t n_pars, size_t n_fmls,
                         size_t n_par_idxs, DsError *err) {
    assert(ddscat);

    if (!n_pars || !n_fmls || !n_par_idxs) {
        DS_SET_ERROR(
            err, DS_ERR_INVALID_ARG,
            "Invalid or zero size parameters provided");
        return false;
    }

    ddscat->pars = calloc(n_pars, sizeof(*ddscat->pars));
    ddscat->fmls = calloc(n_fmls, sizeof(*ddscat->fmls));
    ddscat->par_idxs = calloc(n_par_idxs, sizeof(*ddscat->par_idxs));

    if (!ddscat->pars || !ddscat->fmls || !ddscat->par_idxs) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for ddscat fields");
        free(ddscat->pars);
        free(ddscat->fmls);
        free(ddscat->par_idxs);

        ddscat->pars = NULL;
        ddscat->fmls = NULL;
        ddscat->par_idxs = NULL;

        return false;
    }

    ddscat->n_pars = n_pars;
    ddscat->n_fmls = n_fmls;
    ddscat->n_par_idxs = n_par_idxs;

    return true;
}

void ds_ddscat_par_free(DsDdscatParams *par) {
    if (!par) return;

    if (par->components) {
        for (size_t i = 0; i < par->n_components; ++i) {
            ds_str_free(&par->components[i]);
        }
        free(par->components);
        par->components = NULL;
    }

    if (par->scat_planes) {
        free(par->scat_planes);
        par->scat_planes = NULL;
    }

    if (par->orientations) {
        free(par->orientations);
        par->orientations = NULL;
    }

    if (par->wavelengths) {
        free(par->wavelengths);
        par->wavelengths = NULL;
    }

    if (par->radii) {
        free(par->radii);
        par->radii= NULL;
    }

    if (par->cases) {
        free(par->cases);
        par->cases = NULL;
    }

    par->n_components = 0;
    par->n_scat_planes = 0;
    par->n_cases = 0;
    par->n_orientations = 0;
    par->n_wavelengths = 0;
    par->n_radii = 0;
    memset(&par->e01, 0, sizeof(par->e01));
}

void ds_ddscat_fml_free(DsDdscatFml *fml) {
    if (!fml) return;

    if (fml->refcount == 0) return;
    fml->refcount--;
    if (fml->refcount > 0) return;

    if (fml->fmats) {
        for (size_t i = 0; i < fml->n_fmats; ++i) {
            free(fml->fmats[i].f11);
            free(fml->fmats[i].f21);
            free(fml->fmats[i].f12);
            free(fml->fmats[i].f22);
            free(fml->fmats[i].theta);

            fml->fmats[i].f11 = NULL;
            fml->fmats[i].f21 = NULL;
            fml->fmats[i].f12 = NULL;
            fml->fmats[i].f22 = NULL;
            fml->fmats[i].theta = NULL;

            fml->fmats[i].phi = 0;
            fml->fmats[i].n_theta = 0;
        }
        free(fml->fmats);
        fml->fmats = NULL;
    }

    fml->n_fmats = 0;

    free(fml);
}

void ds_ddscat_free(DsDdscat *ddscat) {
    if (!ddscat) return;

    if (ddscat->pars) {
        for (size_t i = 0; i < ddscat->n_pars; ++i) {
            ds_ddscat_par_free(&ddscat->pars[i]);
        }
        free(ddscat->pars);
        ddscat->pars = NULL;
    }

    if (ddscat->fmls) {
        for (size_t i = 0; i < ddscat->n_fmls; ++i) {
            if (ddscat->fmls[i]) {
                ds_ddscat_fml_free(ddscat->fmls[i]);
            }
        }
        free(ddscat->fmls);
        ddscat->fmls = NULL;
    }

    if (ddscat->par_idxs) {
        free(ddscat->par_idxs);
        ddscat->par_idxs = NULL;
    }

    ddscat->n_pars = 0;
    ddscat->n_fmls = 0;
    ddscat->n_par_idxs = 0;
}

void ds_ddscat_par_free_subset(DsDdscatParams *par, size_t count) {
    if (!par) return;

    if (par->components) {
        for (size_t i = 0; i < count; ++i) {
            ds_str_free(&par->components[i]);
        }
        free(par->components);
        par->components = NULL;
    }

    if (par->scat_planes) {
        free(par->scat_planes);
        par->scat_planes = NULL;
    }

    if (par->orientations) {
        free(par->orientations);
        par->orientations= NULL;
    }

    if (par->wavelengths) {
        free(par->wavelengths);
        par->wavelengths = NULL;
    }

    if (par->radii) {
        free(par->radii);
        par->radii= NULL;
    }

    if (par->cases) {
        free(par->cases);
        par->cases = NULL;
    }

    par->n_components = 0;
    par->n_scat_planes = 0;
    par->n_cases = 0;
    par->n_orientations = 0;
    par->n_wavelengths = 0;
    par->n_radii = 0;
    memset(&par->e01, 0, sizeof(par->e01));
}

void ds_ddscat_fml_free_subset(DsDdscatFml *fml, size_t count) {
    if (!fml) return;

    if (fml->fmats) {
        for (size_t i = 0; i < count; ++i) {
            free(fml->fmats[i].f11);
            free(fml->fmats[i].f21);
            free(fml->fmats[i].f12);
            free(fml->fmats[i].f22);
            free(fml->fmats[i].theta);

            fml->fmats[i].f11 = NULL;
            fml->fmats[i].f21 = NULL;
            fml->fmats[i].f12 = NULL;
            fml->fmats[i].f22 = NULL;
            fml->fmats[i].theta = NULL;

            fml->fmats[i].phi = 0;
            fml->fmats[i].n_theta = 0;
        }
        free(fml->fmats);
        fml->fmats = NULL;
    }

    fml->n_fmats = 0;
}


bool ds_ddscat_get_fmatrix(const DsDdscatFml *fml, double phi, double theta,
                           DsCMat2 *F) {
    assert(fml && fml->fmats && fml->n_fmats >= 1 && F);

    // NaN would pass every range check (all comparisons are false).
    if (!isfinite(phi) || !isfinite(theta)) return false;

    const DsDdscatFmatrix *fmats = fml->fmats;
    const size_t n = fml->n_fmats;
    const double phi_min = fmats[0].phi, phi_max = fmats[n - 1].phi;

    phi = ds_ddscat_wrap_phi(phi, phi_min, phi_max);
    phi = ds_ddscat_snap_to_ends(phi, phi_min, phi_max);

    size_t phi_low, phi_high;
    if (n == 1) {
        // A single plane is valid only at its own phi: f_ml depends on phi even for a
        // sphere, through the (theta, phi) basis it is expressed in.
        if (phi != phi_min) return false;
        phi_low = phi_high = 0;
    } else if (!ds_math_bracket_value(fmats, n, sizeof(DsDdscatFmatrix),
                                      offsetof(DsDdscatFmatrix, phi), phi, &phi_low,
                                      &phi_high)) {
        return false;
    }

    const DsDdscatFmatrix *fm_low = &fmats[phi_low];
    const DsDdscatFmatrix *fm_high = &fmats[phi_high];

    double complex f_low[4], f_high[4];
    if (!ds_ddscat_interp_theta(fm_low, theta, f_low) ||
        !ds_ddscat_interp_theta(fm_high, theta, f_high)) {
        return false;
    }

    F->f11 = ds_math_clinterp(phi, f_low[0], f_high[0], fm_low->phi, fm_high->phi);
    F->f12 = ds_math_clinterp(phi, f_low[1], f_high[1], fm_low->phi, fm_high->phi);
    F->f21 = ds_math_clinterp(phi, f_low[2], f_high[2], fm_low->phi, fm_high->phi);
    F->f22 = ds_math_clinterp(phi, f_low[3], f_high[3], fm_low->phi, fm_high->phi);
    return true;
}
