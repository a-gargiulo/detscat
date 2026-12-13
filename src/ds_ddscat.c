#include "ds_ddscat.h"

#include "detscat.h"
#include "ds_error.h"

#include <complex.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// --- Internal helpers (PRIVATE) ---
static double complex ds_ddscat_linterp_theta_array(double theta,
                                                    double *theta_arr,
                                                    double complex *values,
                                                    size_t n) {
    assert(theta_arr && values);

    // Bracket theta
    size_t idx_low, idx_high;
    ds_math_bracket_value(theta_arr, n, sizeof(double), 0, theta,
                               &idx_low, &idx_high);

    return ds_math_clinterp(theta, values[idx_low], values[idx_high],
                            theta_arr[idx_low], theta_arr[idx_high]);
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


DsCMat2 ds_ddscat_get_fmatrix(const DsDdscatFml *fml, double phi, double theta) {
    DsCMat2 F = (DsCMat2){0};
    
    // Bracket phi 
    size_t phi_low, phi_high;
    ds_math_bracket_value(
        fml->fmats,
        fml->n_fmats,
        sizeof(DsDdscatFmatrix),
        offsetof(DsDdscatFmatrix, phi),
        phi,
        &phi_low,
        &phi_high);

    const DsDdscatFmatrix *fm_low  = &fml->fmats[phi_low];
    const DsDdscatFmatrix *fm_high = &fml->fmats[phi_high];

    double complex f11_low = ds_ddscat_linterp_theta_array(
        theta, fm_low->theta, fm_low->f11, fm_low->n_theta);
    double complex f12_low = ds_ddscat_linterp_theta_array(
        theta, fm_low->theta, fm_low->f12, fm_low->n_theta);
    double complex f21_low = ds_ddscat_linterp_theta_array(
        theta, fm_low->theta, fm_low->f21, fm_low->n_theta);
    double complex f22_low = ds_ddscat_linterp_theta_array(
        theta, fm_low->theta, fm_low->f22, fm_low->n_theta);

    double complex f11_high = ds_ddscat_linterp_theta_array(
        theta, fm_high->theta, fm_high->f11, fm_high->n_theta);
    double complex f12_high = ds_ddscat_linterp_theta_array(
        theta, fm_high->theta, fm_high->f12, fm_high->n_theta);
    double complex f21_high = ds_ddscat_linterp_theta_array(
        theta, fm_high->theta, fm_high->f21, fm_high->n_theta);
    double complex f22_high = ds_ddscat_linterp_theta_array(
        theta, fm_high->theta, fm_high->f22, fm_high->n_theta);

    F.f11 = ds_math_clinterp(
        phi, f11_low, f11_high, fm_low->phi, fm_high->phi);
    F.f12 = ds_math_clinterp(
        phi, f12_low, f12_high, fm_low->phi, fm_high->phi);
    F.f21 = ds_math_clinterp(
        phi, f21_low, f21_high, fm_low->phi, fm_high->phi);
    F.f22 = ds_math_clinterp(
        phi, f22_low, f22_high, fm_low->phi, fm_high->phi);

    return F;
}
