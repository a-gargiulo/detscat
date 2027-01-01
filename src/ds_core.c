#include "detscat.h"

#include "ds_base.h"  /* DS_PI; also enforces the 64-bit platform check */
#include "ds_const.h"
#include "ds_camera.h"
#include "ds_cfg.h"
#include "ds_ddscat.h"
#include "ds_error.h"
#include "ds_log.h"
#include "ds_math.h"
#include "ds_prt.h"
#include "ds_str.h"
#include "ds_transform.h"
#include "ds_model.h"
#include "ds_npy.h"


#include <complex.h>  /* before fftw3.h: makes fftw_complex a double complex */
#include <fftw3.h>

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

struct DsContext {
    const char *cfg_file_path;
    DsStr output_dir;
    DsConfig cfg;
    DsPrt prt;
    DsDdscat ddscat;
    DsCamera cam;
    DsTransform transform;  // lab frame -> calculation frame
    DsCVec2 p_hat;          // polarization of the laser along (e01, e02), length 1
};

typedef struct {
    DsStr type_id;
    DsPrtCaseId case_id;
    DsDdscatFml *fml;
} DsFmlCacheEntry;

typedef struct {
    DsFmlCacheEntry *entries;
    size_t n_entries;
} DsFmlCache;

/* Aperture grid (M_x x M_y points, spacing dxi and deta in m) and zero-padded FFT grid
 * (N_x x N_y points, same spacing) */
typedef struct {
    size_t M_x, M_y;
    size_t N_x, N_y;
    double dxi, deta;
} DsGrid;

/* Margin for diffraction around the image of a particle, as an angle in units of lam / D_a:
 * 3 Airy radii of 1.22 lam / D_a each (first dark ring of a point in focus). Times z it is a
 * distance on the sensor.
 * Straight rays give the edge of the blurred disc, but the light also spreads a little beyond it
 * (faint rings). In focus the disc has radius 0, and the margin is all there is. Without it, a
 * particle just outside the sensor would be left out although its rings still reach the sensor,
 * and a particle at the edge of the FFT image would show up partly at the opposite edge.
 * Why 3: for a sharp particle at the limit, less than 2 % of its light lies beyond the edge, in
 * rings of at most about 0.2 % of the peak. The rings fade slowly (10 Airy radii would still miss
 * about 0.5 %), so a larger margin gains little. */
static const double DS_AIRY_MARGIN = 3.0 * 1.22;

/* Largest x * delta without a warning, with the size parameter x = 2 pi a / lam and the largest gap
 * delta between the angles of a DDSCAT table (rad). The scattered light changes with angle over
 * about 1/x, so linear interpolation is wrong by about (x delta)^2 / 8 halfway between two angles,
 * the worst place: 3 % of the field at 0.5, and up to twice that, 6 %, of the intensity. This is an
 * estimate, not a strict limit: near a dark direction the relative error can be larger. */
static const double DS_TABLE_SPACING_MAX = 0.5;


// --- Static helper (PRIVATE) ---
static void ds_banner_print(FILE *out) {
    if (!out) out = stdout;

    fprintf(out,
            "****************************************\n"
            "  _____       _    _____           _    \n"
            " |  __ \\     | |  / ____|         | |   \n"
            " | |  | | ___| |_| (___   ___ __ _| |_  \n"
            " | |  | |/ _ \\ __|\\___ \\ / __/ _` | __| \n"
            " | |__| |  __/ |_ ____) | (_| (_| | |_  \n"
            " |_____/ \\___|\\__|_____/ \\___\\__,_|\\__| \n"
            "\n"
            "****************************************\n"
            "\n"
            "Detonation Scattering\n"
            "A particle scattering image generator\n"
            "\n"
            "Version: 1.0.0\n"
            "Build date: %s, %s\n"
            "Compiler: %s\n"
            "Author: Aldo Gargiulo\n"
            "\n"
            "\n",
            __DATE__, __TIME__, __VERSION__);
}

static void vec3_print(const DsVec3 *v) {
    printf("[%10.6f, %10.6f, %10.6f ]", v->x, v->y, v->z);
}

static void complexvec3_print(const DsCVec3 *v) {
    printf("[%.6f+%.6fi, %.6f+%.6fi, %.6f+%.6fi]", creal(v->x), cimag(v->x),
           creal(v->y), cimag(v->y), creal(v->z), cimag(v->z));
}

static bool find_type_index(const DsPrt *prt, const char *type_id,
                            size_t *out_idx) {
    for (size_t j = 0; j < prt->n_types; ++j) {
        if (strcmp(type_id, prt->types[j].type_id.data) == 0) {
            *out_idx = j;
            return true;
        }
    }
    return false;
}

static DsDdscatFml *ds_get_cached_fml(DsFmlCache *cache,
                                                DsStr *type_id,
                                                DsPrtCaseId *case_id) {
    for (size_t i = 0; i < cache->n_entries; ++i) {
        if (strcmp(cache->entries[i].type_id.data, type_id->data) == 0 &&
            cache->entries[i].case_id.w == case_id->w &&
            cache->entries[i].case_id.r == case_id->r &&
            cache->entries[i].case_id.k == case_id->k) {
            return cache->entries[i].fml;  // already parsed
        }
    }
    return NULL;  // not in cache
}

static void ds_cache_fml(DsFmlCache *cache, DsStr *type_id,
                              DsPrtCaseId *case_id,
                              DsDdscatFml *fml) {

    cache->entries = realloc(
        cache->entries, sizeof(DsFmlCacheEntry) * (cache->n_entries + 1));
    cache->entries[cache->n_entries].type_id = (DsStr){0};
    ds_str_copy(&cache->entries[cache->n_entries].type_id, type_id);
    cache->entries[cache->n_entries].case_id.w = case_id->w;
    cache->entries[cache->n_entries].case_id.r = case_id->r;
    cache->entries[cache->n_entries].case_id.k = case_id->k;
    cache->entries[cache->n_entries].fml = fml;
    cache->n_entries++;
}

static void ds_cache_free_fml(DsFmlCache *cache) {
    if (!cache) return;

    for (size_t i = 0; i < cache->n_entries; ++i) {
        ds_str_free(&cache->entries[i].type_id);
    }
    free(cache->entries);  // free only the array of entries
    cache->entries = NULL;
    cache->n_entries = 0;
}

static void ds_fml_acquire(DsDdscatFml *fml) {
    if (!fml) return;

    assert(fml->refcount > 0);

    fml->refcount++;
}

static int cmp_phi(const void *a, const void *b) {
    const DsDdscatFmatrix *fa = (const DsDdscatFmatrix *)a;
    const DsDdscatFmatrix *fb = (const DsDdscatFmatrix *)b;
    return (fa->phi > fb->phi) - (fa->phi < fb->phi);
}



static void ds_compute_ddscat_case_mean_std(DsDdscatCase *cases, size_t n, double *mean, double *std) {

    for (size_t i = 0; i < 8; ++i) { mean[i] = 0; std[i] = 0; }

    for (size_t i = 0; i < n; ++i) {
        double coords[8] = {
            cases[i].wavelength, cases[i].radius,
            cases[i].orientation.a1.x,
            cases[i].orientation.a1.y,
            cases[i].orientation.a1.z,
            cases[i].orientation.a2.x,
            cases[i].orientation.a2.y,
            cases[i].orientation.a2.z
        };
        for(size_t j = 0; j < 8; ++j) mean[j] += coords[j];
    }
    for(size_t j = 0; j < 8; ++j) mean[j] /= n;


    // std
    for(size_t i = 0; i < n; ++i){
        double coords[8] = {
            cases[i].wavelength, cases[i].radius,
            cases[i].orientation.a1.x,
            cases[i].orientation.a1.y,
            cases[i].orientation.a1.z,
            cases[i].orientation.a2.x,
            cases[i].orientation.a2.y,
            cases[i].orientation.a2.z
        };
        for(size_t j = 0; j < 8; ++j) {
            double diff = coords[j] - mean[j];
            std[j] += diff*diff;
        }
    }
    for(int j = 0; j < 8; ++j) std[j] = sqrt(std[j]/n);
}


static void ds_normalize_ddscat_case(const DsDdscatCase *c, 
                                          double* mean,
                                          double* std,
                                          double* out) {
    double coords[8] = {c->wavelength, c->radius,
                        c->orientation.a1.x,
                        c->orientation.a1.y,
                        c->orientation.a1.z,
                        c->orientation.a2.x,
                        c->orientation.a2.y,
                        c->orientation.a2.z};
    // A value shared by all cases is ignored. Its std is not always exactly 0: round-off in the
    // mean leaves ~1e-16. Values are in um or components of unit vectors, so 1e-9 is safe.
    for(size_t i = 0; i < 8; ++i){
        out[i] = (std[i] < 1e-9) ? 0.0 : (coords[i] - mean[i]) / std[i];
    }
}

static double ds_euclidean_distance_vec8(const double* a, 
                                              const double* b) {
    double sum = 0;
    for(size_t i = 0; i < 8; ++i) {
        double d = a[i] - b[i];
        sum += d*d;
    }
    return sqrt(sum);
}


static int ds_find_nearest_case_id(DsDdscatCase* cases, int n, double* mean, double* std,
                      double wavelength, double radius,
                      const DsVec3 *a1, const DsVec3 *a2) {

    DsDdscatCase target;
    target.wavelength = wavelength;
    target.radius = radius;
    target.orientation.a1 = *a1;
    target.orientation.a2 = *a2;

    double target_norm[8];
    ds_normalize_ddscat_case(&target, mean, std, target_norm);

    double min_dist = 1e308;
    int min_index = -1;

    for(int i = 0; i < n; ++i){
        double c_norm[8];
        ds_normalize_ddscat_case(&cases[i], mean, std, c_norm);
        double d = ds_euclidean_distance_vec8(c_norm, target_norm);
        if (d < min_dist){
            min_dist = d;
            min_index = i;
        }
    }

    return min_index;
}

// --- Public API ---
bool ds_init(DsError *err) {
    (void)err;  /* no failure modes yet; kept so callers handle errors from the start */
    ds_log_init_lock();
    ds_banner_print(NULL);
    return true;
}

void ds_shutdown(void) {
    ds_log_destroy_lock();
}

DsContext *ds_create(const char *cfg_file_path, DsError *err) {
    if (!cfg_file_path || !*cfg_file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "Invalid cfg file path");
        return NULL;
    }

    DsContext *detscat = calloc(1, sizeof(*detscat));
    if (!detscat) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for DetScat context");
        return NULL;
    }

    detscat->cfg_file_path = cfg_file_path;
    detscat->cfg = (DsConfig){0};
    detscat->prt = (DsPrt){0};
    detscat->ddscat = (DsDdscat){0};
    detscat->cam = (DsCamera){0};
    detscat->transform = (DsTransform){0};

    if (!ds_str_init(&detscat->output_dir) ||
        !ds_str_set(&detscat->output_dir, ".")) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for the output folder");
        goto error_cleanup;
    }

    if (!ds_cfg_init(&detscat->cfg, err)) goto error_cleanup;

    if (!ds_cfg_load(cfg_file_path, &detscat->cfg, err))
        goto error_cleanup;

    return detscat;

error_cleanup:
    ds_str_free(&detscat->output_dir);
    ds_cfg_free(&detscat->cfg);
    free(detscat);
    return NULL;
}

void ds_destroy(DsContext **detscat) {
    if (!detscat || !*detscat) return;

    DsContext *d = *detscat;

    ds_str_free(&d->output_dir);
    ds_cfg_free(&d->cfg);
    ds_prt_free(&d->prt);
    ds_ddscat_free(&d->ddscat);
    ds_camera_free(&d->cam);

    *d = (DsContext){0};

    free(d);
    *detscat = NULL;
}

bool ds_set_output_dir(DsContext *detscat, const char *dir, DsError *err) {
    if (!detscat || !dir || !*dir) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG, "Invalid output folder");
        return false;
    }
    if (!ds_str_set(&detscat->output_dir, dir)) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for the output folder");
        return false;
    }
    return true;
}

/* out = "<output_dir>/<name>"; out must be uninitialised or freed. */
static bool ds_output_path(DsStr *out, const DsContext *detscat,
                           const char *name, DsError *err) {
    *out = (DsStr){0};
    if (!ds_str_init(out) ||
        !ds_str_init_fmt(out, "%s/%s", detscat->output_dir.data, name)) {
        ds_str_free(out);
        DS_SET_ERROR(err, DS_ERR_MEMORY, "Could not build output path");
        return false;
    }
    return true;
}

/* Largest part of the polarization along the laser, relative to its length (~0.06 deg) */
#define DS_POLARIZATION_MAX_ALONG 1e-3

/* Components (c1, c2) of the incident field along e01 = y' and e02 = z', Eq. (5), with length 1, from
 * the polarization in the lab frame. T: lab frame -> calculation frame (laser along x'). False if the
 * vector is zero, not finite or not perpendicular to the laser. */
static bool ds_polarization_init(DsCVec2 *p_hat, const DsConfig *cfg, const DsTransform *T,
                                 DsError *err) {
    const DsVec3 *re = &cfg->polarization_vector;
    const DsVec3 *im = &cfg->polarization_vector_imag;
    const DsCVec3 E_lab = {CMPLX(re->x, im->x), CMPLX(re->y, im->y), CMPLX(re->z, im->z)};

    // A field, so rotated only
    DsCVec3 E;
    ds_transform_cvec(&E, T, &E_lab);

    const double norm = ds_cvec3_norm(&E);
    if (!isfinite(norm) || norm <= 0.0) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                     "polarization_vector=(%g, %g, %g) with imaginary part (%g, %g, %g) must be "
                     "finite and not zero",
                     re->x, re->y, re->z, im->x, im->y, im->z);
        return false;
    }
    if (cabs(E.x) > DS_POLARIZATION_MAX_ALONG * norm) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                     "polarization_vector=(%g, %g, %g) with imaginary part (%g, %g, %g) must be "
                     "perpendicular to light_source_direction",
                     re->x, re->y, re->z, im->x, im->y, im->z);
        return false;
    }

    // e01 and e02 are real here, so their complex conjugates in Eq. (5) change nothing
    *p_hat = (DsCVec2){E.y, E.z};
    ds_cvec2_normalize(p_hat, p_hat);
    return true;
}

bool ds_load_data(DsContext *detscat, DsError *err) {
    assert(detscat);

    if (!detscat) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "DetScat object does not exist / is null");
        return false;
    }

    if (!detscat->cfg.particles_file_path.data ||
        !*detscat->cfg.particles_file_path.data) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "Invalid particles file path");
        return false;
    }
    const char *prt_file_path = detscat->cfg.particles_file_path.data;

    // PRT
    if (!ds_prt_load(prt_file_path, &detscat->prt, err)) goto cleanup;

    DsVec3 centroid;
    ds_vec3_centroid(&centroid,
                               detscat->prt.particles,
                               detscat->prt.n_particles,
                               sizeof(DsPrtParticle),
                               offsetof(DsPrtParticle, position));

    /* Calculation frame = DDSCAT lab frame (LFRAME), Eq. (5):
     *   x' = laser direction
     *   y' = world y projected perpendicular to the laser = e01
     *   z' = x' x y' = e02
     * With a laser along world y, world z takes its place. Either works: the polarization is given
     * in the lab frame. The DDSCAT runs must use e01 = (0,1,0); checked when ddscat.par is loaded. */
    const DsVec3 *laser = &detscat->cfg.light_source_direction;
    DsVec3 xprime, yprime, zprime;
    if (!ds_vec3_basis_from_dir(&xprime, &yprime, &zprime, laser, &(DsVec3){0, 1, 0},
                                DS_AXIS_X, DS_AXIS_Y) &&
        !ds_vec3_basis_from_dir(&xprime, &yprime, &zprime, laser, &(DsVec3){0, 0, 1},
                                DS_AXIS_X, DS_AXIS_Y)) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                     "light_source_direction=(%g, %g, %g) must be finite and not zero",
                     laser->x, laser->y, laser->z);
        goto cleanup;
    }

    DsMat3 R_tmp;
    ds_mat3_from_rows(&R_tmp, &xprime, &yprime, &zprime);

    ds_transform_from_origin(&detscat->transform, &R_tmp, &centroid);

    if (!ds_polarization_init(&detscat->p_hat, &detscat->cfg, &detscat->transform, err)) goto cleanup;

    ds_prt_transform(detscat->prt.particles,
                          detscat->prt.n_particles,
                          &detscat->transform);

    // DDSCAT
    DsFmlCache fml_cache = {0};

    size_t n_pars = detscat->prt.n_types;
    size_t n_fmls = detscat->prt.n_particles;
    size_t n_par_idxs = detscat->prt.n_particles;
    if (!ds_ddscat_init(&detscat->ddscat, n_pars, n_fmls, n_par_idxs, err)) goto cleanup_ddscat;

    // PARS
    for (size_t i = 0; i < n_pars; ++i) {
        const char *par_dir = detscat->prt.types[i].data_dir.data;

        DsStr par_file_path = {0};
        if (!ds_str_init_fmt(
            &par_file_path, "%s%sddscat.par", par_dir,
            (par_dir[0] && par_dir[strlen(par_dir) - 1] != '/') ? "/" : "")) {
            DS_SET_ERROR(err, DS_ERR_MEMORY,
                              "Could not allocate memory for .par file path");
            ds_str_free(&par_file_path);
        }

        if (!ds_ddscat_par_load(par_file_path.data,
                                     &detscat->ddscat.pars[i], err)) {
            ds_str_free(&par_file_path);
            goto cleanup_ddscat;
        }

        ds_str_free(&par_file_path);
    }


    // FMLS + PAR_IDXS
    for (size_t i = 0; i < detscat->prt.n_particles; ++i) {
        // The particle's wavelength selects the DDSCAT table, the one in the config sets k
        if (!(fabs(detscat->prt.particles[i].wavelength_nm - detscat->cfg.wavelength_nm) < 1e-6)) {
            DS_SET_ERROR(err, DS_ERR_RANGE,
                              "Particle %zu has wavelength %.10g nm, but wavelength_nm in the "
                              "config is %.10g nm",
                              i + 1, detscat->prt.particles[i].wavelength_nm,
                              detscat->cfg.wavelength_nm);
            goto cleanup_ddscat;
        }

        size_t idx;
        if (!find_type_index(&detscat->prt,
                             detscat->prt.particles[i].type_id.data, &idx)) {
            DS_SET_ERROR(err, DS_ERR_KEY_LOOKUP,
                              "Particle type '%s' not found in definitions",
                              detscat->prt.particles[i].type_id.data);
            goto cleanup_ddscat;
        }
        detscat->ddscat.par_idxs[i] = idx;

        double mean[8], std[8];
        ds_compute_ddscat_case_mean_std(
            detscat->ddscat.pars[idx].cases,
            detscat->ddscat.pars[idx].n_cases,
            mean, std);

        int nearest_idx = ds_find_nearest_case_id(
            detscat->ddscat.pars[idx].cases, 
            detscat->ddscat.pars[idx].n_cases,
            mean,
            std,
            detscat->prt.particles[i].wavelength_nm * 1e-3,
            detscat->prt.particles[i].eff_radius_um,
            &detscat->prt.particles[i].orientation.a1,
            &detscat->prt.particles[i].orientation.a2);
        if (nearest_idx < 0) {
            DS_SET_ERROR(err, DS_ERR_KEY_LOOKUP,
                              "No DDSCAT case matches particle %zu", i);
            goto cleanup_ddscat;
        }

        detscat->prt.particles[i].case_id.w = detscat->ddscat.pars[idx].cases[nearest_idx].w;
        detscat->prt.particles[i].case_id.r = detscat->ddscat.pars[idx].cases[nearest_idx].r;
        detscat->prt.particles[i].case_id.k = detscat->ddscat.pars[idx].cases[nearest_idx].k;


        double delta_w = 100.0 * (
            detscat->prt.particles[i].wavelength_nm * 1e-3 -
            detscat->ddscat.pars[idx].cases[nearest_idx].wavelength) / 
            detscat->ddscat.pars[idx].cases[nearest_idx].wavelength;
        double delta_r = 100.0 * (
            detscat->prt.particles[i].eff_radius_um -
            detscat->ddscat.pars[idx].cases[nearest_idx].radius) / 
            detscat->ddscat.pars[idx].cases[nearest_idx].radius;
        double delta_a1 = 100.0 * ds_vec3_diff(
            &detscat->prt.particles[i].orientation.a1,
            &detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a1);  
        double delta_a2 = 100.0 * ds_vec3_diff(
            &detscat->prt.particles[i].orientation.a2,
            &detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a2);  

        ds_log(DS_INFO,
            "\n\nParticle %zu / %zu\n"
            "--------------------------------------------------------------------------------\n"
            "    %-14s :  %12.3f nm  |  %12.3f um  |  [%6.3f, %6.3f, %6.3f]  |  [%6.3f, %6.3f, %6.3f]  |\n"
            "    %-14s :  %12.3f nm  |  %12.3f um  |  [%6.3f, %6.3f, %6.3f]  |  [%6.3f, %6.3f, %6.3f]  |\n"
            "    %-14s :  %12.2f %%   |  %12.2f %%   |  %21.2f %%   |  %21.2f %%   |\n"
            "    %-14s :  %12d     |  %12d     |  %21d     |  %21s     |",
            i + 1, detscat->prt.n_particles,
            "Requested",
            detscat->prt.particles[i].wavelength_nm,
            detscat->prt.particles[i].eff_radius_um,
            detscat->prt.particles[i].orientation.a1.x, 
            detscat->prt.particles[i].orientation.a1.y, 
            detscat->prt.particles[i].orientation.a1.z, 
            detscat->prt.particles[i].orientation.a2.x, 
            detscat->prt.particles[i].orientation.a2.y, 
            detscat->prt.particles[i].orientation.a2.z, 
            "Obtained",
            detscat->ddscat.pars[idx].cases[nearest_idx].wavelength * 1e3,
            detscat->ddscat.pars[idx].cases[nearest_idx].radius,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a1.x,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a1.y,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a1.z,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a2.x,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a2.y,
            detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a2.z,
            "Rel. Error",
            delta_w, delta_r, delta_a1, delta_a2,
            "Case ID",
            detscat->prt.particles[i].case_id.w,
            detscat->prt.particles[i].case_id.r,
            detscat->prt.particles[i].case_id.k,
            " ");

        const char *fml_dir = detscat->prt.types[idx].data_dir.data;

        DsStr fml_file_path = {0};
        if (!ds_str_init_fmt(
            &fml_file_path, "%s%sw%03dr%03dk%03d.fml", fml_dir,
            (fml_dir[0] && fml_dir[strlen(fml_dir) - 1] != '/') ? "/" : "",
            detscat->prt.particles[i].case_id.w,
            detscat->prt.particles[i].case_id.r,
            detscat->prt.particles[i].case_id.k)) {
            
            DS_SET_ERROR(err, DS_ERR_MEMORY,
                              "Could not allocate memory for .fml file path");
            ds_str_free(&fml_file_path);
            goto cleanup_ddscat;
        }

        // check cache
        // for each particle, check if type_id and case_id were cached
        // retrieve corresponding fml file --> pointer to fml struct
        DsDdscatFml *cached_fml = ds_get_cached_fml(
            &fml_cache, &detscat->prt.particles[i].type_id,
            &detscat->prt.particles[i].case_id);

        if (cached_fml) {
            ds_fml_acquire(cached_fml);
            // reuse cached fml
            detscat->ddscat.fmls[i] = cached_fml; // cache was wrongly copied before
        } else {
            // allocate fml struct on demand
            DsDdscatFml *new_fml = calloc(1, sizeof(*new_fml));
            if (!new_fml) {
                DS_SET_ERROR(err, DS_ERR_MEMORY,
                                  "Could not allocate memory for temporary fml handle");
                ds_str_free(&fml_file_path);
                goto cleanup_ddscat;
            }

            if (!ds_ddscat_fml_load(fml_file_path.data,
                                         new_fml,
                                         &detscat->ddscat.pars[idx], err)) {
                free(new_fml);
                ds_str_free(&fml_file_path);
                goto cleanup_ddscat;
            }

            // The file must have the orientation of the selected case (header: 3 decimals).
            const DsDdscatOrientation *selected_orientation =
                &detscat->ddscat.pars[idx].cases[nearest_idx].orientation;
            if (!(fabs(new_fml->beta - selected_orientation->beta) <= 1e-3) ||
                !(fabs(new_fml->theta - selected_orientation->theta) <= 1e-3) ||
                !(fabs(new_fml->phi - selected_orientation->phi) <= 1e-3)) {
                DS_SET_ERROR(err, DS_ERR_PARSE,
                             "'%s': header has (BETA, THETA, PHI) = (%g, %g, %g) deg, "
                             "but ddscat.par gives (%g, %g, %g)",
                             fml_file_path.data,
                             new_fml->beta, new_fml->theta, new_fml->phi,
                             selected_orientation->beta,
                             selected_orientation->theta,
                             selected_orientation->phi);
                ds_ddscat_fml_free(new_fml);  // also frees new_fml itself
                ds_str_free(&fml_file_path);
                goto cleanup_ddscat;
            }

            // sort fmls by azimuthal plane phi
            qsort(new_fml->fmats, new_fml->n_fmats, sizeof(*new_fml->fmats), cmp_phi);

            // The phi lookup (ds_math_bracket_value) needs strictly increasing planes.
            for (size_t j = 1; j < new_fml->n_fmats; ++j) {
                if (new_fml->fmats[j].phi <= new_fml->fmats[j - 1].phi) {
                    DS_SET_ERROR(err, DS_ERR_PARSE,
                                 "'%s': scattering plane phi = %g appears twice",
                                 fml_file_path.data, new_fml->fmats[j].phi);
                    ds_ddscat_fml_free(new_fml);  // also frees new_fml itself
                    ds_str_free(&fml_file_path);
                    goto cleanup_ddscat;
                }
            }

            // store in cache for future reuse
            ds_cache_fml(&fml_cache, &detscat->prt.particles[i].type_id,
                              &detscat->prt.particles[i].case_id,
                              new_fml);
            detscat->ddscat.fmls[i] = new_fml;
        }

        ds_str_free(&fml_file_path);
    }

    ds_cache_free_fml(&fml_cache);
    ds_log(DS_INFO, "Successfully loaded simulation data");
    return true;

cleanup_ddscat:
    ds_cache_free_fml(&fml_cache);
    ds_ddscat_free(&detscat->ddscat);
cleanup:
    ds_prt_free(&detscat->prt);
    return false;
}

bool ds_setup_camera(DsContext *detscat, DsError *err) {

    if (!ds_camera_init(&detscat->cam, &detscat->cfg, &detscat->transform, err)) return false;

    return true;

}














void ds_print_cfg(const DsContext *detscat) {
    if (!detscat) return;

    printf("\n");
    printf("        Parsed CFG Data:\n");
    printf("        ----------------\n");

    // For strings, use         %-25s to left-align within 25 chars
    printf("        %-25s: \"%s\"\n", "particles_file_path",
           detscat->cfg.particles_file_path.data);

    // Align doubles
    printf("        %-25s: %10.6f\n", "wavelength_nm",
           detscat->cfg.wavelength_nm);
    printf("        %-25s: %10.6f\n", "pulse_energy_mj",
           detscat->cfg.pulse_energy_J / DS_CONST_MJ2J);
    printf("        %-25s: %10.6f\n", "pulse_width_ns",
           detscat->cfg.pulse_width_s / DS_CONST_NS2S);
    printf("        %-25s: %10.6f\n", "beam_diameter_mm",
           detscat->cfg.beam_diameter_m / DS_CONST_MM2M);

    // DsVec3
    printf("        %-25s: ", "polarization_vector");
    vec3_print(&detscat->cfg.polarization_vector);
    printf("\n");
    printf("        %-25s: ", "polarization_vector_imag");
    vec3_print(&detscat->cfg.polarization_vector_imag);
    printf("\n");
    printf("        %-25s: ", "camera_center_position_m");
    vec3_print(&detscat->cfg.camera_center_position_m);
    printf("\n");
    printf("        %-25s: ", "camera_direction");
    vec3_print(&detscat->cfg.camera_direction);
    printf("\n");
    printf("        %-25s: ", "camera_up");
    vec3_print(&detscat->cfg.camera_up);
    printf("\n");

    // More doubles
    printf("        %-25s: %10.6f\n", "focal_length_mm",
           detscat->cfg.focal_length_m / DS_CONST_MM2M);
    printf("        %-25s: %10.6f\n", "focus_distance_m",
           detscat->cfg.focus_distance_m);
    printf("        %-25s: %10.6f\n", "sensor_width_mm",
           detscat->cfg.sensor_width_m / DS_CONST_MM2M);
    printf("        %-25s: %10.6f\n", "sensor_height_mm",
           detscat->cfg.sensor_height_m / DS_CONST_MM2M);

    // Integers
    printf("        %-25s: %6d\n", "camera_resolution_x_px",
           detscat->cfg.sensor_resolution_x_px);
    printf("        %-25s: %6d\n", "camera_resolution_y_px",
           detscat->cfg.sensor_resolution_y_px);

    printf("\n");
}

// TODO: expand
void ds_print_prt(const DsContext *detscat) {
    if (!detscat) return; 

    for (size_t i = 0; i < detscat->prt.n_particles; ++i) {
        printf("%s %d %d %d %lf %lf %lf\n",
               detscat->prt.particles[i].type_id.data,
               detscat->prt.particles[i].case_id.w,
               detscat->prt.particles[i].case_id.r,
               detscat->prt.particles[i].case_id.k,
               detscat->prt.particles[i].position.x,
               detscat->prt.particles[i].position.y,
               detscat->prt.particles[i].position.z);
    }
}

// TODO: expand
void ds_print_ddscat(const DsContext *detscat) {
    if (!detscat) return; 

    for (size_t i = 0; i < detscat->ddscat.n_pars; ++i) {
        printf("PAR %zu\n", i);
        printf("\n");
        printf("        %-25s: ", "e01");
        complexvec3_print(&detscat->ddscat.pars[i].e01);
        printf("\n");

        printf("        %-25s: %zu\n", "#Components",
               detscat->ddscat.pars[i].n_components);
        for (size_t j = 0; j < detscat->ddscat.pars[i].n_components; ++j) {
            printf("        %-25s  %s\n", "",
                   detscat->ddscat.pars[i].components[j].data);
        }

        printf("        %-25s: %zu\n", "#Scattering Planes",
               detscat->ddscat.pars[i].n_scat_planes);
        for (size_t j = 0; j < detscat->ddscat.pars[i].n_scat_planes; ++j) {
            printf("        %-25s  %lf %lf %lf %lf\n", "",
                   detscat->ddscat.pars[i].scat_planes[j][0],
                   detscat->ddscat.pars[i].scat_planes[j][1],
                   detscat->ddscat.pars[i].scat_planes[j][2],
                   detscat->ddscat.pars[i].scat_planes[j][3]);
        }
    }

    for (size_t i = 0; i < detscat->ddscat.n_fmls; ++i) {
        for (size_t j = 0; j < detscat->ddscat.fmls[i]->n_fmats; ++j) {
            for (size_t k = 0; k < detscat->ddscat.fmls[i]->fmats[j].n_theta;
                 ++k) {
                printf(
                    "%.1lf %.1lf %10.3e %10.3e %10.3e %10.3e %10.3e %10.3e "
                    "%10.3e %10.3e\n",
                    detscat->ddscat.fmls[i]->fmats[j].theta[k],
                    detscat->ddscat.fmls[i]->fmats[j].phi,
                    creal(detscat->ddscat.fmls[i]->fmats[j].f11[k]),
                    cimag(detscat->ddscat.fmls[i]->fmats[j].f11[k]),
                    creal(detscat->ddscat.fmls[i]->fmats[j].f21[k]),
                    cimag(detscat->ddscat.fmls[i]->fmats[j].f21[k]),
                    creal(detscat->ddscat.fmls[i]->fmats[j].f12[k]),
                    cimag(detscat->ddscat.fmls[i]->fmats[j].f12[k]),
                    creal(detscat->ddscat.fmls[i]->fmats[j].f22[k]),
                    cimag(detscat->ddscat.fmls[i]->fmats[j].f22[k]));
            }
        }
    }
}

static int ds_pupil(double x, double y, double R) {
    if (x * x + y * y <= R * R)
        return 1;
    else
        return 0;
}




static void ds_fftshift2D(fftw_complex* data, int N_x, int N_y) {
    fftw_complex* tmp = calloc(N_x * N_y, sizeof(fftw_complex));
    for (int y = 0; y < N_y; ++y) {
        int y_new = (y + N_y / 2) % N_y;
        for (int x = 0; x < N_x; ++x) {
            int x_new = (x + N_x / 2) % N_x;
            tmp[y_new * N_x + x_new] = data[y * N_x + x];
        }
    }
    for (int i = 0; i < N_x * N_y; ++i) {
        data[i] = tmp[i];
    }
    free(tmp);
}

/* Gray values of a PGM file */
typedef enum {
    DS_PGM_LINEAR,  // proportional to the light, like the raw image of a scientific camera
    DS_PGM_SQRT     // square root: brightens faint light (rings, blurred particles)
} DsPgmScale;

/* Write values (N_x per row, N_y rows) as an 8-bit PGM. The brightest value becomes 255, so
 * brightness cannot be compared between files. rotate turns the picture by 180 degrees: the light on
 * the sensor is upside down, and turned it looks like a real photo, seen from behind the camera. */
static bool save_pgm(const char *filename, const double *values, int N_x, int N_y, bool rotate,
                     DsPgmScale scale) {
    // Find maximum for normalization
    double max = 0.0;
    for (int i = 0; i < N_x * N_y; ++i)
        if (values[i] > max) max = values[i];

    FILE *f = fopen(filename, "wb");
    if (!f) return false;

    // PGM header
    fprintf(f, "P5\n%d %d\n255\n", N_x, N_y);

    // j, i: row from the top and column from the left in the file
    for (int j = 0; j < N_y; ++j) {
        for (int i = 0; i < N_x; ++i) {
            int idx = rotate ? (N_y - 1 - j) * N_x + (N_x - 1 - i) : j * N_x + i;
            uint8_t val = 0;  // black if there is no light at all
            if (max > 0.0) {
                const double share = values[idx] / max;
                val = (uint8_t)(255.0 * (scale == DS_PGM_SQRT ? sqrt(share) : share));
            }
            fwrite(&val, 1, 1, f);
        }
    }

    // A failed write, e.g. on a full disk, may only show up in fclose. Close the file in any case.
    bool ok = !ferror(f);
    if (fclose(f) != 0) ok = false;
    return ok;
}

/* Write values as the preview <output folder>/<name>, see save_pgm. Sets err if it fails. */
static bool ds_write_preview(const DsContext *detscat, const char *name, const double *values,
                             int N_x, int N_y, bool rotate, DsPgmScale scale, DsError *err) {
    DsStr path;
    if (!ds_output_path(&path, detscat, name, err)) return false;

    bool ok = save_pgm(path.data, values, N_x, N_y, rotate, scale);
    if (!ok) DS_SET_ERROR(err, DS_ERR_IO, "Could not write '%s'", path.data);

    ds_str_free(&path);
    return ok;
}

/* Field components along (theta_hat, phi_hat) to x, y, z. Angles in radians. */
static void ds_scattered_to_cartesian(DsCVec3 *out, const DsCVec2 *E, double theta,
                                      double phi) {
    double st = sin(theta);
    double ct = cos(theta);
    double sp = sin(phi);
    double cp = cos(phi);

    out->x = E->x * -st;
    out->y = E->x * (ct * cp) + E->y * -sp;
    out->z = E->x * (ct * sp) + E->y * cp;
}

/* Direction from a particle to a point on the lens (calculation frame, m) as angles of the DDSCAT
 * table, in radians: theta from +x (laser), phi = atan2(z, y), Eq. (5). Returns the distance. */
static double ds_scattering_direction(const DsVec3 *particle, const DsVec3 *point, double *theta,
                                      double *phi) {
    DsVec3 rho_vec;
    ds_vec3_sub(&rho_vec, point, particle);

    /* atan2 instead of acos(x / rho): no NaN from round-off, accurate near forward and backward
     * scattering */
    *phi = atan2(rho_vec.z, rho_vec.y);
    *theta = atan2(hypot(rho_vec.y, rho_vec.z), rho_vec.x);
    return ds_vec3_norm(&rho_vec);
}

/* Scattered field on the aperture, Eq. (11), of all particles in view, in camera axes: E_a[i + kk * M_tot] is component
 * kk at (XI[i], ETA[i]). Zero outside the pupil. False if a direction is outside its table. */
static bool ds_aperture_field(double complex *E_a, const double *XI, const double *ETA,
                              size_t M_tot, const DsContext *detscat, DsError *err) {
    const double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;
    const double D_a = detscat->cam.intrinsics.f / detscat->cam.f_number;

    // Incident wave
    const double E0 = ds_model_calculate_field_strength(
        detscat->cfg.beam_diameter_m,
        detscat->cfg.pulse_energy_J,
        detscat->cfg.pulse_width_s);

    const double k = 2.0 * DS_PI / lam;

    const DsVec3 k_i = {k, 0, 0};

    // A failed table lookup cannot leave the parallel loop (no return/break in an omp
    // for): record it and stop after the loop. The smallest (i, j) is kept, so the
    // message does not depend on thread scheduling.
    bool lookup_failed = false;
    size_t fail_i = 0, fail_j = 0;
    double fail_theta = 0.0, fail_phi = 0.0;

    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < M_tot; ++i) {
        // Outside the pupil the field is zero: no table lookup there, so a
        // direction outside the DDSCAT table in an unused grid corner is harmless.
        if (!ds_pupil(XI[i], ETA[i], D_a / 2.0)) {
            for (size_t kk = 0; kk < 3; ++kk) {
                size_t idx = i + kk * M_tot;
                E_a[idx] = 0.0;
            }
            continue;
        }

        DsVec3 r_aperture;
        ds_transform_point_inv(&r_aperture, &detscat->cam.extrinsics,
                               &(DsVec3){XI[i], ETA[i], 0.0});

        /* Eq. (11): sum over particles, each with its own distance rho and direction */
        DsCVec3 E_s = {0};
        for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
            if (!detscat->prt.particles[j].in_view) continue;

            DsVec3 r_particle = detscat->prt.particles[j].position;

            double theta, phi;
            double rho = ds_scattering_direction(&r_particle, &r_aperture, &theta, &phi);
            double phi_deg = phi * 180.0 / DS_PI;
            double theta_deg = theta * 180.0 / DS_PI;

            DsCMat2 fmatrix;
            if (!ds_ddscat_get_fmatrix(detscat->ddscat.fmls[j], phi_deg, theta_deg,
                                       &fmatrix)) {
                #pragma omp critical(ds_lookup_error)
                {
                    if (!lookup_failed || i < fail_i ||
                        (i == fail_i && j < fail_j)) {
                        lookup_failed = true;
                        fail_i = i;
                        fail_j = j;
                        fail_theta = theta_deg;
                        fail_phi = phi_deg;
                    }
                }
                continue;  // the run fails after the loop
            }

            // Laser to particle, then particle to aperture point
            double phase = ds_vec3_dot(&k_i, &r_particle) + k * rho;
            double complex exp_phase = cexp(CMPLX(0.0, phase));

            DsCVec2 fp;
            ds_cmat2_mul_cvec2(&fp, &fmatrix, &detscat->p_hat);
            ds_cvec2_scale(&fp, &fp, exp_phase);
            ds_cvec2_scale(&fp, &fp, E0 / (k * rho));

            // theta_hat and phi_hat depend on the direction: add the fields in x, y, z
            DsCVec3 fp_cart;
            ds_scattered_to_cartesian(&fp_cart, &fp, theta, phi);
            ds_cvec3_add(&E_s, &E_s, &fp_cart);
        }

        // Rotate to camera frame (a field is only rotated, never translated)
        DsCVec3 cE_s;
        ds_transform_cvec(&cE_s, &detscat->cam.extrinsics, &E_s);

        double complex E[3] = {cE_s.x, cE_s.y, cE_s.z};
        for (size_t kk = 0; kk < 3; ++kk) {
            size_t idx = i + kk * M_tot;
            E_a[idx] = E[kk];
        }
    }

    if (lookup_failed) {
        const DsDdscatFml *fml = detscat->ddscat.fmls[fail_j];
        const DsDdscatFmatrix *first = &fml->fmats[0];
        DS_SET_ERROR(err, DS_ERR_RANGE,
                          "Direction (theta, phi) = (%.6f, %.6f) deg, particle "
                          "%zu, aperture point (%.4e, %.4e) m: outside its DDSCAT "
                          "table (theta %g..%g, phi %g..%g deg, phi modulo 360)",
                          fail_theta, fail_phi, fail_j + 1, XI[fail_i],
                          ETA[fail_i], first->theta[0],
                          first->theta[first->n_theta - 1], first->phi,
                          fml->fmats[fml->n_fmats - 1].phi);
        return false;
    }

    return true;
}


/* Sets in_view for every particle: false if its image misses the sensor completely. With the
 * particle at (X, Y, Z) in the camera frame, the sensor W x H at the image distance z (in m), the
 * focus distance s and R = D_a/2, it is in view if
 *     z |X|/Z <= W/2 + b  and  z |Y|/Z <= H/2 + b,  b = R z |1/Z - 1/s| + margin,
 * where b is the radius of its (blurred) image. False with an error if a particle is behind the
 * lens. */
static bool ds_mark_particles_in_view(double z, DsContext *detscat, DsError *err) {
    const double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;
    const double D_a = detscat->cam.intrinsics.f / detscat->cam.f_number;
    const double R = D_a / 2.0;
    const double s = detscat->cfg.focus_distance_m;
    const double W = detscat->cfg.sensor_width_m;
    const double H = detscat->cfg.sensor_height_m;

    const double margin = DS_AIRY_MARGIN * lam * z / D_a;  // diffraction, in m on the sensor

    size_t n_out = 0;
    for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
        DsVec3 p;
        ds_transform_point(&p, &detscat->cam.extrinsics, &detscat->prt.particles[j].position);
        if (p.z <= 0) {
            DS_SET_ERROR(err, DS_ERR_RANGE,
                         "Particle %zu is behind the camera lens, at (%g, %g, %g) m in the "
                         "camera frame",
                         j + 1, p.x, p.y, p.z);
            return false;
        }

        const double b = R * z * fabs(1.0 / p.z - 1.0 / s) + margin;

        if (z * fabs(p.x) / p.z <= W / 2.0 + b &&
            z * fabs(p.y) / p.z <= H / 2.0 + b) {
            detscat->prt.particles[j].in_view = true;
        } else {
            detscat->prt.particles[j].in_view = false;
            n_out++;
            ds_log(DS_DEBUG,
                   "Particle %zu is outside the camera's view, at (%g, %g, %g) m in the camera "
                   "frame",
                   j + 1, p.x, p.y, p.z);
        }
    }

    if (n_out == detscat->prt.n_particles) {
        ds_log(DS_WARNING, "All particles are outside the camera's view: the image will be black");
    } else if (n_out != 0) {
        ds_log(DS_INFO, "%zu of %zu particles are outside the camera's view and were left out",
               n_out, detscat->prt.n_particles);
    }

    return true;
}

/* The phase that goes into the FFT (particle + lens + Fresnel) may change by at most pi between
 * neighboring aperture points; otherwise the particle's image appears in a wrong place (aliasing).
 * With the particle at (X, Y, Z) in the camera frame, R = D_a/2 and the focus distance s:
 *     alpha = max(|X|, |Y|)/Z + R |1/Z - 1/s| + margin <= lam/(2 dxi)
 * margin: for the diffraction rings around the image, see DS_AIRY_MARGIN.
 * dxi: spacing of the aperture grid in m. Particles out of view are skipped. */
static bool ds_check_aperture_sampling(double dxi, const DsContext *detscat, DsError *err) {
    const double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;
    const double D_a = detscat->cam.intrinsics.f / detscat->cam.f_number;
    const double R = D_a / 2.0;
    const double s = detscat->cfg.focus_distance_m;
    const double margin = DS_AIRY_MARGIN * lam / D_a;  // diffraction, as an angle
    const double alpha_max = lam / (2.0 * dxi);

    double alpha_worst = 0.0;
    size_t j_worst = 0;
    DsVec3 p_worst = {0};

    for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
        if (!detscat->prt.particles[j].in_view) continue;

        DsVec3 p;
        ds_transform_point(&p, &detscat->cam.extrinsics, &detscat->prt.particles[j].position);

        double alpha = fmax(fabs(p.x), fabs(p.y)) / p.z + R * fabs(1.0 / p.z - 1.0 / s) +
                       margin;
        if (alpha > alpha_worst) {
            alpha_worst = alpha;
            j_worst = j;
            p_worst = p;
        }
    }

    if (alpha_worst > alpha_max) {
        /* alpha <= lam/(2 dxi) with dxi = D_a/(M - 1), solved for M */
        const double M_min = ceil(2.0 * D_a * alpha_worst / lam) + 1.0;
        DS_SET_ERROR(err, DS_ERR_RANGE,
                     "Aperture grid too coarse for particle %zu at (%g, %g, %g) m in the "
                     "camera frame: use aperture_grid_size >= %.0f (now %.0f)",
                     j_worst + 1, p_worst.x, p_worst.y, p_worst.z, M_min, round(D_a / dxi) + 1.0);
        return false;
    }

    return true;
}

/* From the field at the aperture to the intensity on the sensor plane: lens, Fresnel phase, FFT
 * (Goodman's Fresnel transform, applied to each field component separately).
 * E_a: 3 * M_tot values in V/m (camera axes); XI, ETA: aperture points in m.
 * lam: wavelength, s: distance from the lens to the plane in focus, along the camera axis,
 * z: distance from the lens to the sensor, all in m.
 * intensity: N_tot values, sum of |E|^2 over the components in V^2/m^2. */
static bool ds_optics_propagate(double *intensity, const double complex *E_a,
                                const double *XI, const double *ETA, const DsGrid *grid,
                                double lam, double s, double z, DsError *err) {
    const size_t M_x = grid->M_x, M_y = grid->M_y;
    const size_t N_x = grid->N_x, N_y = grid->N_y;
    const double dxi = grid->dxi, deta = grid->deta;
    const size_t M_tot = M_x * M_y;
    const size_t N_tot = N_x * N_y;

    bool exit_code = true;

    double complex *prod = NULL, *prod_pad = NULL;
    fftw_complex *in = NULL, *out = NULL;
    fftw_plan p = NULL;

    prod = calloc(3 * M_tot, sizeof(double complex));
    prod_pad = calloc(3 * N_tot, sizeof(double complex));
    in = fftw_malloc(sizeof(fftw_complex) * N_tot * 3);
    out = fftw_malloc(sizeof(fftw_complex) * N_tot * 3);
    if (!prod || !prod_pad || !in || !out) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for the image field");
        exit_code = false;
        goto cleanup;
    }

    /* Lens (lp), Eq. (14) of docs/notes/geometry_and_grids, and Fresnel phase to the sensor (qp).
     * Each side of the lens removes the curvature in the form in which the code has it:
     * - particle side: the full square root, because the incoming wave has it too (exact distances
     *   rho_j in Eq. (11)). Goodman's parabola, -k r^2/(2f), would leave spherical aberration.
     * - sensor side: the parabola, because the Fresnel phase qp is one. The two cancel; both are
     *   kept so that each line is one physical step. */
    const double k = 2.0 * DS_PI / lam;
    for (size_t i = 0; i < M_tot; ++i) {
        const double r2 = XI[i] * XI[i] + ETA[i] * ETA[i];
        const double lp_particle = -k * (sqrt(s * s + r2) - s);
        const double lp_sensor = -k * r2 / (2.0 * z);
        const double lp = lp_particle + lp_sensor;
        const double qp = k * r2 / (2.0 * z);
        double complex exp_qp = cexp(CMPLX(0.0, qp));
        double complex exp_lp = cexp(CMPLX(0.0, lp));
        for (size_t kk = 0; kk < 3; ++kk) {
            size_t idx = i + kk * M_tot;
            double complex lprod = E_a[idx] * exp_lp;
            prod[idx] = lprod * exp_qp;
        }
    }

    // PADDING
    size_t offset_x = (N_x - M_x) / 2;
    size_t offset_y = (N_y - M_y) / 2;
    for (size_t kk = 0; kk < 3; ++kk) {
        size_t offset_in = kk * M_tot;
        size_t offset_out = kk * N_tot;

        for (size_t idx = 0; idx < M_tot; ++idx) {
            size_t i = idx % M_x;
            size_t j = idx / M_x;

            size_t idx_in = offset_in + idx;
            size_t idx_out = offset_out + (j + offset_y) * N_x + (i + offset_x);
            prod_pad[idx_out] = prod[idx_in];
        }
    }

    for (size_t i = 0; i < N_tot; ++i) {
        for (size_t kk = 0; kk < 3; ++kk) {
            size_t idx = i + kk * N_tot;
            in[idx] = prod_pad[idx];
        }
    }

    int rank = 2;
    int n[] = {(int)N_y, (int)N_x};  /* FFTW takes int sizes */
    int howmany = 3;
    const int *inembed = n;
    int istride = 1;
    int idist = n[0] * n[1];
    const int *onembed = n;
    int ostride = 1;
    int odist = n[0] * n[1];
    p = fftw_plan_many_dft(rank, n, howmany, 
                           in, inembed, istride, idist,
                           out, onembed, ostride, odist,
                           FFTW_FORWARD, FFTW_ESTIMATE);
    fftw_execute(p);
    
    for (int kk = 0; kk < 3; ++kk) {
        ds_fftshift2D(out + kk * N_tot, N_x, N_y);
    }

    const double scale = (dxi * dxi * deta * deta) /
                         (lam * lam * z * z);

    /* All three components: the one along the camera axis is small (0.02 % of the light at
     * f/8), but without it the sum would miss part of the light that enters the lens. */
    for (size_t i = 0; i < N_tot; ++i) {
        double Ex_re = creal(out[i + 0 * N_tot]);
        double Ex_im = cimag(out[i + 0 * N_tot]);
        double Ey_re = creal(out[i + 1 * N_tot]);
        double Ey_im = cimag(out[i + 1 * N_tot]);
        double Ez_re = creal(out[i + 2 * N_tot]);
        double Ez_im = cimag(out[i + 2 * N_tot]);

        intensity[i] = scale * (
            (Ex_re * Ex_re + Ex_im * Ex_im) +
            (Ey_re * Ey_re + Ey_im * Ey_im) +
            (Ez_re * Ez_re + Ez_im * Ez_im)
        );
    }

cleanup:
    free(prod); free(prod_pad);
    fftw_free(in); fftw_free(out);
    fftw_destroy_plan(p);
    return exit_code;
}

/* Length of the overlap of the intervals [a0, a1] and [b0, b1]; 0 if they do not overlap */
static double ds_interval_overlap(double a0, double a1, double b0, double b1) {
    double overlap = fmin(a1, b1) - fmax(a0, b0);
    return (overlap < 0) ? 0.0 : overlap;
}

/* Convert value to an array index, limited to 0 ... n - 1 (n = number of elements, must be > 0).
 * The limits are applied before the conversion, because converting a negative double to size_t is
 * undefined. */
static size_t ds_clamp_index(double value, size_t n) {
    if (value < 0) {
        return 0;
    } else if (value > n - 1) {
        return n - 1;
    } else {
        return (size_t)value;
    }
}

/* Energy in J on every sensor pixel, upright like a photo: image[v * width + u], v = 0 at the top.
 *
 * intensity is |E|^2 in V^2/m^2 on the FFT grid with spacing dx, dy (m), upside down as on the real
 * sensor. It is taken as constant within an FFT point, and its light is divided among the pixels by
 * the area they share. Light outside the sensor is left out; pixels outside the FFT grid stay 0.
 * image must hold width * height zeros on entry. */
static void ds_sensor_image(double *image, const double *intensity, const DsGrid *grid,
                            double dx, double dy, const DsContext *detscat) {
    const double p_x = detscat->cam.intrinsics.p_x;
    const double p_y = detscat->cam.intrinsics.p_y;
    const double c_x = detscat->cam.intrinsics.c_x;
    const double c_y = detscat->cam.intrinsics.c_y;
    const size_t width = (size_t)detscat->cam.image.width;
    const size_t height = (size_t)detscat->cam.image.height;

    /* |E|^2 (V^2/m^2) to energy per area (J/m^2): 1/2 c eps0 |E|^2 is the power per area, times the
     * pulse length. Reverses ds_model_calculate_field_strength, so the pulse length cancels out. */
    const double to_J_per_m2 = 0.5 * DS_CONST_C_M_S * DS_CONST_EPS0_F_M *
                               detscat->cfg.pulse_width_s;

    for (size_t j = 0; j < grid->N_y; ++j) {
        /* Edges of the FFT point in y (m), and the first and last pixel row it touches */
        const double y0 = ((double)j - grid->N_y / 2) * dy - dy / 2.0;
        const double y1 = y0 + dy;
        const size_t row_first = ds_clamp_index(floor(y0 / p_y + c_y + 0.5), height);
        const size_t row_last = ds_clamp_index(floor(y1 / p_y + c_y + 0.5), height);

        for (size_t i = 0; i < grid->N_x; ++i) {
            /* The same in x: edges of the FFT point, first and last pixel column */
            const double x0 = ((double)i - grid->N_x / 2) * dx - dx / 2.0;
            const double x1 = x0 + dx;
            const size_t col_first = ds_clamp_index(floor(x0 / p_x + c_x + 0.5), width);
            const size_t col_last = ds_clamp_index(floor(x1 / p_x + c_x + 0.5), width);

            const double energy_per_area = intensity[j * grid->N_x + i] * to_J_per_m2;

            for (size_t v = row_first; v <= row_last; ++v) {
                /* Edges of pixel row v (m), and its overlap with the FFT point */
                const double v0 = (v - c_y - 0.5) * p_y;
                const double v1 = (v - c_y + 0.5) * p_y;
                const double overlap_y = ds_interval_overlap(y0, y1, v0, v1);

                for (size_t u = col_first; u <= col_last; ++u) {
                    /* The same for pixel column u */
                    const double u0 = (u - c_x - 0.5) * p_x;
                    const double u1 = (u - c_x + 0.5) * p_x;
                    const double overlap_x = ds_interval_overlap(x0, x1, u0, u1);

                    /* Turn by 180 degrees: first and last swap in both directions */
                    const size_t idx = (height - 1 - v) * width + (width - 1 - u);
                    image[idx] += energy_per_area * overlap_x * overlap_y;
                }
            }
        }
    }
}

/* Log the size of the FFT image and of the camera image, and warn if the FFT points (dx, dy in m) are
 * larger than the sensor pixels */
static void ds_log_image_sizes(const DsGrid *grid, double dx, double dy, const DsContext *detscat) {
    const double p_x = detscat->cam.intrinsics.p_x;
    const double p_y = detscat->cam.intrinsics.p_y;
    const int width = detscat->cam.image.width;
    const int height = detscat->cam.image.height;

    ds_log(DS_INFO, "FFT image: %.4g mm x %.4g mm, %zu x %zu points of %.4g um x %.4g um",
           grid->N_x * dx * 1e3, grid->N_y * dy * 1e3, grid->N_x, grid->N_y, dx * 1e6, dy * 1e6);
    ds_log(DS_INFO, "Camera image: %.4g mm x %.4g mm, %d x %d pixels of %.4g um x %.4g um",
           width * p_x * 1e3, height * p_y * 1e3, width, height, p_x * 1e6, p_y * 1e6);

    /* dx and dy are proportional to 1 / fft_grid_size */
    const double ratio = fmax(dx / p_x, dy / p_y);
    if (ratio > 1.0) {
        ds_log(DS_WARNING,
               "The FFT points are larger than the sensor pixels, so the camera image is coarser than "
               "its pixels: use fft_grid_size >= %.0f (now %zu)", ceil(ratio * grid->N_x), grid->N_x);
    }
}

/* Largest gap between neighboring angles in a DDSCAT table, in degrees: dtheta over all planes, dphi
 * between the planes. 0 if there is only one angle, because nothing is interpolated then. The
 * angles must be sorted in increasing order. */
static void ds_table_max_spacing(const DsDdscatFml *fml, double *dtheta, double *dphi) {
    *dphi = 0.0;
    for (size_t i = 1; i < fml->n_fmats; ++i) {
        *dphi = fmax(*dphi, fml->fmats[i].phi - fml->fmats[i - 1].phi);
    }

    *dtheta = 0.0;
    for (size_t i = 0; i < fml->n_fmats; ++i) {
        const double *theta = fml->fmats[i].theta;
        for (size_t j = 1; j < fml->fmats[i].n_theta; ++j) {
            *dtheta = fmax(*dtheta, theta[j] - theta[j - 1]);
        }
    }
}

/* Logs how well the angles of the DDSCAT tables resolve the scattered light: the largest x * delta of
 * all particles in view, with the size parameter x = 2 pi a / lam and the largest gap delta of the
 * particle's table (rad). Warns above DS_TABLE_SPACING_MAX. Only a warning, because the image is less
 * accurate, but not meaningless. */
static void ds_check_table_spacing(const DsContext *detscat) {
    const double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;

    double dphi_worst = 0.0, dtheta_worst = 0.0;
    double xdelta_worst = 0.0;
    size_t j_worst = 0;
    size_t n_in_view = 0, n_coarse = 0;

    for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
        if (!detscat->prt.particles[j].in_view) continue;

        n_in_view++;

        double dphi, dtheta;
        ds_table_max_spacing(detscat->ddscat.fmls[j], &dtheta, &dphi);

        const double a = detscat->prt.particles[j].eff_radius_um * DS_CONST_UM2M;
        const double x = 2.0 * DS_PI * a / lam;

        // At least 1: the polarization pattern of a tiny particle still changes over about 1 rad
        const double xdelta = fmax(x, 1.0) * fmax(dtheta, dphi) * DS_PI / 180.0;
        if (xdelta > DS_TABLE_SPACING_MAX) n_coarse++;
        if (xdelta > xdelta_worst) {
            xdelta_worst = xdelta;
            dphi_worst = dphi;
            dtheta_worst = dtheta;
            j_worst = j;
        }
    }

    // No particle in view, or nothing to interpolate (tables with a single angle)
    if (xdelta_worst == 0.0) return;

    ds_log(DS_INFO,
           "DDSCAT table spacing: x * delta <= %.3g (particle %zu, largest gaps %g deg in theta, "
           "%g deg in phi)",
           xdelta_worst, j_worst + 1, dtheta_worst, dphi_worst);

    if (n_coarse > 0) {
        const double delta_max =
            fmax(dtheta_worst, dphi_worst) * DS_TABLE_SPACING_MAX / xdelta_worst;
        ds_log(DS_WARNING,
               "%zu of %zu particles in view have a DDSCAT table with angles too far apart for "
               "their size, so their light is inaccurate. The worst is particle %zu: use steps of at "
               "most %.2g deg in theta and phi",
               n_coarse, n_in_view, j_worst + 1, delta_max);
    }
}

/* Checks before the long calculation that the DDSCAT tables contain the directions from every
 * particle in view to the lens. Only the edge of the lens is checked: the directions to all other
 * points lie between those to the edge, unless the laser axis passes through the lens (theta = 0 or
 * 180 deg inside it). ds_aperture_field checks every direction it uses and catches that case.
 * False with an error that gives the angles needed, for all particles with the same table as the
 * first one that fails. */
static bool ds_check_table_coverage(const DsContext *detscat, DsError *err) {
    enum { N_EDGE = 360 };
    const double R = detscat->cam.intrinsics.f / detscat->cam.f_number / 2.0;
    const double to_deg = 180.0 / DS_PI;

    DsVec3 edge[N_EDGE];
    for (size_t i = 0; i < N_EDGE; ++i) {
        const double angle = 2.0 * DS_PI * (double)i / N_EDGE;
        ds_transform_point_inv(&edge[i], &detscat->cam.extrinsics,
                               &(DsVec3){R * cos(angle), R * sin(angle), 0.0});
    }

    // phi jumps by 360 deg at +-180: count it from the middle of the lens, seen from the origin
    DsVec3 center;
    ds_transform_point_inv(&center, &detscat->cam.extrinsics, &(DsVec3){0.0, 0.0, 0.0});
    double theta_ref, phi_ref;
    ds_scattering_direction(&(DsVec3){0.0, 0.0, 0.0}, &center, &theta_ref, &phi_ref);

    const DsDdscatFml *bad = NULL;  // table of the first particle that fails
    size_t j_first = 0, n_in_view = 0, n_bad = 0;
    double theta_min = INFINITY, theta_max = -INFINITY;
    double phi_min = INFINITY, phi_max = -INFINITY;

    for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
        if (!detscat->prt.particles[j].in_view) continue;
        n_in_view++;

        const DsDdscatFml *fml = detscat->ddscat.fmls[j];
        double th_lo = INFINITY, th_hi = -INFINITY, ph_lo = INFINITY, ph_hi = -INFINITY;
        bool covered = true;
        for (size_t i = 0; i < N_EDGE; ++i) {
            double theta, phi;
            ds_scattering_direction(&detscat->prt.particles[j].position, &edge[i], &theta, &phi);

            DsCMat2 unused;
            if (!ds_ddscat_get_fmatrix(fml, phi * to_deg, theta * to_deg, &unused)) covered = false;

            const double phi_near = phi_ref + remainder(phi - phi_ref, 2.0 * DS_PI);
            th_lo = fmin(th_lo, theta);
            th_hi = fmax(th_hi, theta);
            ph_lo = fmin(ph_lo, phi_near);
            ph_hi = fmax(ph_hi, phi_near);
        }
        if (covered) continue;

        n_bad++;
        if (!bad) {
            bad = fml;
            j_first = j;
        }
        if (fml == bad) {
            theta_min = fmin(theta_min, th_lo);
            theta_max = fmax(theta_max, th_hi);
            phi_min = fmin(phi_min, ph_lo);
            phi_max = fmax(phi_max, ph_hi);
        }
    }

    if (bad) {
        const DsDdscatFmatrix *first = &bad->fmats[0];
        DS_SET_ERROR(err, DS_ERR_RANGE,
                     "Directions to the lens outside the DDSCAT table for %zu of %zu particles in "
                     "view. Table of particle %zu: needs theta %.1f..%.1f, phi %.1f..%.1f deg, has "
                     "theta %g..%g, phi %g..%g deg (phi modulo 360)",
                     n_bad, n_in_view, j_first + 1, theta_min * to_deg, theta_max * to_deg,
                     phi_min * to_deg, phi_max * to_deg, first->theta[0],
                     first->theta[first->n_theta - 1], first->phi,
                     bad->fmats[bad->n_fmats - 1].phi);
        return false;
    }

    return true;
}

bool ds_simulation_run(DsContext *detscat, DsError *err) {
    assert(detscat);

    bool exit_code = true;

    const double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;

    double z;
    if (!ds_camera_image_distance(&z, detscat->cam.intrinsics.f, detscat->cfg.focus_distance_m)) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "focus_distance_m (%g m) must be finite and larger than "
                          "focal_length_mm (%g mm), which must be positive",
                          detscat->cfg.focus_distance_m, detscat->cfg.focal_length_m / DS_CONST_MM2M);
        return false;
    }

    ds_log(DS_INFO, "Image distance: %g m", z);

    if (!ds_mark_particles_in_view(z, detscat, err)) return false;
    ds_check_table_spacing(detscat);
    if (!ds_check_table_coverage(detscat, err)) return false;

    const double D_a = detscat->cam.intrinsics.f / detscat->cam.f_number;

    const int M_cfg = detscat->cfg.aperture_grid_size;
    const int N_cfg = detscat->cfg.fft_grid_size;
    if (M_cfg < 2 || N_cfg < M_cfg) {
        DS_SET_ERROR(err, DS_ERR_RANGE,
                          "Grid sizes must satisfy 2 <= aperture_grid_size "
                          "(%d) <= fft_grid_size (%d)", M_cfg, N_cfg);
        return false;
    }

    const size_t M_x = (size_t)M_cfg;
    const size_t M_y = (size_t)M_cfg;

    const size_t N_x = (size_t)N_cfg;
    const size_t N_y = (size_t)N_cfg;

    const double dxi = D_a / (M_x - 1);
    ds_log(DS_INFO, "dxi = %lf", dxi);
    const double deta = D_a / (M_y - 1);

    const DsGrid grid = {.M_x = M_x, .M_y = M_y, .N_x = N_x, .N_y = N_y,
                         .dxi = dxi, .deta = deta};

    if (!ds_check_aperture_sampling(dxi, detscat, err)) return false;

    /* Goodman, Eq. (5-27) */
    const double dx = lam * z / (N_x * dxi);
    const double dy = lam * z / (N_y * deta);
    ds_log(DS_INFO, "Image spacing: dx = %g m, dy = %g m", dx, dy);
    ds_log_image_sizes(&grid, dx, dy, detscat);

    const size_t M_tot = M_x * M_y;
    const size_t N_tot = N_x * N_y;

    const double N_F = (D_a / 2.0) * (D_a / 2.0) / (lam * z);
    ds_log(DS_INFO, "Fresnel Number, N_F = %lf", N_F);

    double *XI = NULL, *ETA = NULL;
    double complex *E_a = NULL;
    double *intensity = NULL;
    double *image = NULL;

    XI = calloc(M_tot, sizeof(double));
    ETA = calloc(M_tot, sizeof(double));
    if (!XI || !ETA) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for aperture mesh");
        exit_code = false;
        goto cleanup;
    }

    E_a = calloc(3 * M_tot, sizeof(double complex));
    if (!E_a) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for aperture field");
        exit_code = false;
        goto cleanup;
    }

    intensity = calloc(N_tot, sizeof(double));
    if (!intensity) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for the image-plane intensity");
        exit_code = false;
        goto cleanup;
    }

    image = calloc((size_t)detscat->cam.image.width * detscat->cam.image.height, sizeof(double));
    if (!image) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for the sensor image");
        exit_code = false;
        goto cleanup;
    }

    // Aperture grid
    for (size_t i = 0; i < M_tot; ++i) {
        XI[i] = -D_a / 2.0 + (i % M_x) * dxi;
        ETA[i] = -D_a / 2.0 + (i / M_x) * deta;
    }

    if (!ds_aperture_field(E_a, XI, ETA, M_tot, detscat, err)) {
        exit_code = false;
        goto cleanup;
    }

    if (!ds_optics_propagate(intensity, E_a, XI, ETA, &grid, lam,
                             detscat->cfg.focus_distance_m, z, err)) {
        exit_code = false;
        goto cleanup;
    }

    // Energy on every sensor pixel, upright
    ds_sensor_image(image, intensity, &grid, dx, dy, detscat);

    if (detscat->cfg.write_fields) {
        DsStr path;
        if (!ds_output_path(&path, detscat, "aperture_field.npy", err)) {
            exit_code = false;
            goto cleanup;
        }
        bool ok = ds_npy_write(path.data, DS_NPY_C128, 3,
                               (size_t[]){3, M_y, M_x}, E_a, err);
        ds_str_free(&path);
        if (!ok) {
            exit_code = false;
            goto cleanup;
        }

        if (!ds_output_path(&path, detscat, "intensity.npy", err)) {
            exit_code = false;
            goto cleanup;
        }
        ok = ds_npy_write(path.data, DS_NPY_F64, 2, (size_t[]){N_y, N_x},
                          intensity, err);
        ds_str_free(&path);
        if (!ok) {
            exit_code = false;
            goto cleanup;
        }

        if (!ds_output_path(&path, detscat, "image.npy", err)) {
            exit_code = false;
            goto cleanup;
        }
        ok = ds_npy_write(path.data, DS_NPY_F64, 2,
                          (size_t[]){detscat->cam.image.height, detscat->cam.image.width},
                          image, err);
        ds_str_free(&path);
        if (!ok) {
            exit_code = false;
            goto cleanup;
        }
    }

    // Previews, all upright; stop at the first one that cannot be written
    const int width = detscat->cam.image.width;
    const int height = detscat->cam.image.height;
    if (!ds_write_preview(detscat, "intensity.pgm", intensity, N_x, N_y, true, DS_PGM_SQRT, err) ||
        !ds_write_preview(detscat, "image.pgm", image, width, height, false, DS_PGM_LINEAR, err) ||
        !ds_write_preview(detscat, "image_sqrt.pgm", image, width, height, false, DS_PGM_SQRT,
                          err)) {
        exit_code = false;
        goto cleanup;
    }

    goto cleanup;

cleanup:
    free(XI); free(ETA);
    free(E_a);
    free(intensity);
    free(image);
    return exit_code;
}
