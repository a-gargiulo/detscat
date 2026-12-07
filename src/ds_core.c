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

#include "stb_image_write.h"
#include "fftw3.h"

#include <assert.h>
#include <omp.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

struct DsContext {
    const char *cfg_file_path;
    DsConfig cfg;
    DsPrt prt;
    DsDdscat ddscat;
    DsCamera cam;
    DsTransform transform;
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

static void complexvec3_print(const ComplexVec3 *v) {
    printf("[%.6f+%.6fi, %.6f+%.6fi, %.6f+%.6fi]", v->x.re, v->x.im, v->y.re,
           v->y.im, v->z.re, v->z.im);
}

static void str_print(const DsStr *s) {
    printf("\"%s\"", s->data);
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
    for(size_t i = 0; i < 8; ++i){
        out[i] = (std[i] == 0.0) ? 0.0 : (coords[i] - mean[i]) / std[i];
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

// static ComplexVec2 ds_form_input_pol(const DsContext *detscat) {
//     assert(detscat);

//     DsVec3 eps_inc;

//     DsVec3 a_pol;
//     if (strcmp(detscat->cfg.polarization_axis.data, "auto") == 0) {

//         eps_inc = (DsVec3){0.0, 1.0, 0.0};
//     } else {
        
//     }


// }


// --- Public API ---
bool ds_init(DsError *err) {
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

    if (!ds_cfg_init(&detscat->cfg, err)) goto error_cleanup;

    if (!ds_cfg_load(cfg_file_path, &detscat->cfg, err))
        goto error_cleanup;

    return detscat;

error_cleanup:
    ds_cfg_free(&detscat->cfg);
    free(detscat);
    return NULL;
}

void ds_destroy(DsContext **detscat) {
    if (!detscat || !*detscat) return;

    DsContext *d = *detscat;

    ds_cfg_free(&d->cfg);
    ds_prt_free(&d->prt);
    ds_ddscat_free(&d->ddscat);
    ds_camera_free(&d->cam);

    *d = (DsContext){0};

    free(d);
    *detscat = NULL;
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
    ds_math_v3centroid(&centroid,
                               detscat->prt.particles,
                               detscat->prt.n_particles,
                               sizeof(DsPrtParticle),
                               offsetof(DsPrtParticle, position));

    // TEST
    // ---
    FILE *fp = fopen("positions.txt", "w");

    for (size_t i = 0; i < detscat->prt.n_particles; ++i) {
        fprintf(fp, "%lf %lf %lf\n",
                detscat->prt.particles[i].position.x,
                detscat->prt.particles[i].position.y,
                detscat->prt.particles[i].position.z);
    }
    fprintf(fp, "%lf %lf %lf\n",
            centroid.x,
            centroid.y,
            centroid.z);
    fclose(fp);
    //---


    DsVec3 xprime, yprime, zprime;
    ds_math_v3basis_from_dir(&xprime, &yprime, &zprime,
                             &detscat->cfg.light_source_direction,
                             &(DsVec3){0, 1, 0},
                             DS_AXIS_X);

    ds_math_mat3_basis_to_rotmat(&detscat->transform.rotation, 
                                      &xprime, &yprime, &zprime);
    ds_math_mat3_vec3_mult(&detscat->transform.translation, &detscat->transform.rotation, &centroid);
    ds_math_v3scale(&detscat->transform.translation, &detscat->transform.translation, -1);

    ds_prt_transform(detscat->prt.particles,
                          detscat->prt.n_particles,
                          &detscat->transform.translation,
                          &detscat->transform.rotation);

    // TEST ROTATIONS

    DsVec3 tunnel_basis[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    DsVec3 world_basis[3];

    FILE *fb = fopen("basis.txt", "w");
    for (size_t i = 0; i < 3; ++i) {
        fprintf(fb, "%lf %lf %lf\n", tunnel_basis[i].x, tunnel_basis[i].y, tunnel_basis[i].z);
    }
    DsMat3 test_rotmat;
    ds_math_mat3_transpose(&test_rotmat, &detscat->transform.rotation);
    for (size_t i = 0; i < 3; ++i) {
        // ds_math_v3sub(&world_basis[i], &tunnel_basis[i], &detscat->transform.translation)
        ds_math_mat3_vec3_mult(&world_basis[i], &test_rotmat, &tunnel_basis[i]);
        ds_math_v3normalize(&world_basis[i], &world_basis[i]);
        fprintf(fb, "%lf %lf %lf\n", world_basis[i].x, world_basis[i].y, world_basis[i].z);
    }
    fprintf(fb, "%lf %lf %lf\n%lf %lf %lf\n%lf %lf %lf\n",
            detscat->transform.rotation.m11, detscat->transform.rotation.m12, detscat->transform.rotation.m13,
            detscat->transform.rotation.m21, detscat->transform.rotation.m22, detscat->transform.rotation.m23,
            detscat->transform.rotation.m31, detscat->transform.rotation.m32, detscat->transform.rotation.m33);
    fprintf(fb, "%lf %lf %lf\n", detscat->transform.translation.x, detscat->transform.translation.y, detscat->transform.translation.z);
    fclose(fb);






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
        double delta_a1 = 100.0 * ds_math_vec3_diff(
            &detscat->prt.particles[i].orientation.a1,
            &detscat->ddscat.pars[idx].cases[nearest_idx].orientation.a1);  
        double delta_a2 = 100.0 * ds_math_vec3_diff(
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
            
            // sort fmls by azimuthal plane phi
            qsort(new_fml->fmats, new_fml->n_fmats, sizeof(*new_fml->fmats), cmp_phi);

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
           detscat->cfg.pulse_energy_mj);
    printf("        %-25s: %10.6f\n", "pulse_width_ns",
           detscat->cfg.pulse_width_ns);
    printf("        %-25s: %10.6f\n", "beam_diameter_mm",
           detscat->cfg.beam_diameter_mm);

    // DsVec3
    printf("        %-25s: ", "camera_center_position_m");
    vec3_print(&detscat->cfg.camera_center_position_m);
    printf("\n");
    printf("        %-25s: ", "camera_direction");
    vec3_print(&detscat->cfg.camera_direction);
    printf("\n");

    // More doubles
    printf("        %-25s: %10.6f\n", "focal_length_mm",
           detscat->cfg.focal_length_mm);
    printf("        %-25s: %10.6f\n", "sensor_width_mm",
           detscat->cfg.sensor_width_mm);
    printf("        %-25s: %10.6f\n", "sensor_height_mm",
           detscat->cfg.sensor_height_mm);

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
                    detscat->ddscat.fmls[i]->fmats[j].f11[k].re,
                    detscat->ddscat.fmls[i]->fmats[j].f11[k].im,
                    detscat->ddscat.fmls[i]->fmats[j].f21[k].re,
                    detscat->ddscat.fmls[i]->fmats[j].f21[k].im,
                    detscat->ddscat.fmls[i]->fmats[j].f12[k].re,
                    detscat->ddscat.fmls[i]->fmats[j].f12[k].im,
                    detscat->ddscat.fmls[i]->fmats[j].f22[k].re,
                    detscat->ddscat.fmls[i]->fmats[j].f22[k].im);
            }
        }
    }
}

// working
  // void ds_simulation_run(DsContext *detscat) {
  //     assert(detscat);

  //     double k = 2.0 * DS_PI / (detscat->cfg.wavelength_nm * DS_CONST_NM2M);
  //     DsVec3 k_i = {k, 0, 0};

  //     ComplexVec2 inc_pol = {detscat->cfg.e01_coeff, detscat->cfg.e02_coeff};
  //     ds_math_cplx_vec2_normalize(&inc_pol, &inc_pol, ds_math_cplx_vec2_abs(&inc_pol));

  //     double Dsq = (detscat->cfg.beam_diameter_mm * DS_CONST_MM2M) * 
  //                  (detscat->cfg.beam_diameter_mm * DS_CONST_MM2M); 
  //     double A = Dsq * DS_PI / 4.0;
  //     double Ep = detscat->cfg.pulse_energy_mj * DS_CONST_MJ2J;
  //     double taup = detscat->cfg.pulse_width_ns * DS_CONST_NS2S;
  //     double E0 = sqrt(2 * Ep / taup / A / DS_CONST_C_M_S / DS_CONST_EPS0_F_M);

  //     DsVec3 cam_center;
  //     ds_math_mat3_vec3_mult(&cam_center, &detscat->transform.rotation, &detscat->cfg.camera_center_position_m);
  //     ds_math_v3add(&cam_center, &cam_center, &detscat->transform.translation);

  //     #pragma omp parallel for schedule(static)
  //     for (int v = 0; v < detscat->cam.image.height; ++v) {
  //         for (int u = 0; u < detscat->cam.image.width; ++u) {
  //             int idx = ds_camera_get_pixel_index(u, v, &detscat->cam.image);

  //             // Compute pixel direction in camera frame
  //             double c_x = detscat->cam.intrinsics.c_x; 
  //             double c_y = detscat->cam.intrinsics.c_y; 
  //             double p_x = detscat->cam.intrinsics.p_x; 
  //             double p_y = detscat->cam.intrinsics.p_y; 
  //             double f   = detscat->cam.intrinsics.f; 

  //             DsVec3 d_cam = {(u - c_x) * p_x / f, (v - c_y) * p_y / f, 1.0};

  //             // Rotate to world frame
  //             DsVec3 d_world;
  //             ds_math_mat3_vec3_mult(&d_world, &detscat->cam.extrinsics.rotation, &d_cam);
  //             ds_math_v3normalize(&d_world, &d_world);

  //             ComplexVec2 sum = {0};

  //             for (size_t i = 0; i < detscat->prt.n_particles; ++i) {
  //                 DsVec3 r_particle = detscat->prt.particles[i].position;

  //                 // Particle-to-pixel vector
  //                 DsVec3 r_pixel;
  //                 DsVec3 d_world_scaled;
  //                 ds_math_v3scale(&d_world_scaled, &d_world, 1.0);
  //                 ds_math_v3add(&r_pixel, &cam_center, &d_world_scaled); // choose distance 1 m, normalized later

  //                 DsVec3 particle_to_pixel;
  //                 ds_math_v3sub(&particle_to_pixel, &r_pixel, &r_particle);
  //                 double dist = ds_math_v3norm(&particle_to_pixel);
  //                 ds_math_vec3_normalize(&particle_to_pixel, &particle_to_pixel, dist);

  //                 // Compute angle between particle-to-pixel vector and pixel direction
  //                 double cos_angle = ds_math_v3dot(&particle_to_pixel, &d_world);
  //                 if (cos_angle <= 0) continue; // behind particle, skip

  //                 // Weight based on solid angle / angular proximity (simple Gaussian)
  //                 double sigma = 0.5 * DS_PI * p_x / f; // approximate angular pixel size
  //                 double w = exp(- (acos(cos_angle) * acos(cos_angle)) / (2.0 * sigma * sigma));

  //                 // Scattering matrix from DDScat
  //                 // DsVec3 k_s = {k * particle_to_pixel.x, k * particle_to_pixel.y, k * particle_to_pixel.z};
  //                 DsVec3 particle_to_cam;
  //                 ds_math_v3sub(&particle_to_cam, &cam_center, &r_particle);
  //                 ds_math_v3normalize(&particle_to_cam, &particle_to_cam);
  //                 DsVec3 k_s = {k * particle_to_cam.x, k * particle_to_cam.y, k * particle_to_cam.z};
  //                 double phi   = atan2(k_s.z, k_s.y) * 180.0 / DS_PI;
  //                 double theta = acos(k_s.x / k) * 180.0 / DS_PI;

  //                 ComplexMat2 fmatrix = ds_ddscat_get_fmatrix(detscat->ddscat.fmls[i], phi, theta);

  //                 double phase = ds_math_v3dot(&k_i, &r_particle) - ds_math_v3dot(&k_s, &r_particle);
  //                 Complex exp_phase = ds_math_cexp((Complex){0.0, phase});

  //                 ComplexVec2 fp;
  //                 ds_math_cplx_mat2_cplx_vec2_mult(&fp, &fmatrix, &inc_pol);
  //                 ds_math_cplx_vec2_scale(&fp, &fp, exp_phase);

  //                 // Prefactor: distance decay
  //                 double dist2 = ds_math_v3norm(&particle_to_cam);
  //                 Complex prefac = (Complex){E0 / (k * dist2) * w, 0.0};
  //                 ds_math_cplx_vec2_scale(&fp, &fp, prefac);

  //                 ds_math_cplx_vec2_add(&sum, &sum, &fp);
  //             }

  //             double Es_abs = ds_math_cplx_vec2_abs(&sum);
  //             double n = 1;
  //             double I = 0.5 * DS_CONST_C_M_S * DS_CONST_EPS0_F_M * Es_abs * Es_abs * n;

  //             detscat->cam.image.intensities[idx] = I;
  //         }
  //     }
  // }
  //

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
            tmp[y_new * N_x + x_new][0] = data[y * N_x + x][0];
            tmp[y_new * N_x + x_new][1] = data[y * N_x + x][1];
        }
    }
    for (int i = 0; i < N_x * N_y; ++i) {
        data[i][0] = tmp[i][0];
        data[i][1] = tmp[i][1];
    }
    free(tmp);
}


// static void save_pgm(const char* filename, double* I, int N_x, int N_y) {
//     double I_max = 0.0;
//     for (int i = 0; i < N_x*N_y; ++i) if (I[i] > I_max) I_max = I[i];

//     FILE *f = fopen(filename, "wb");
//     fprintf(f, "P5\n%d %d\n255\n", N_x, N_y);
//     for (int i = 0; i < N_x*N_y; ++i) {
//         uint8_t val = (uint8_t)(255.0 * sqrt(I[i]/I_max)); // sqrt for better dynamic range
//         fwrite(&val, 1, 1, f);
//     }
//     fclose(f);
// }



static void save_pgm(const char* filename, double* I, int N_x, int N_y) {
    // Find maximum intensity for normalization
    double I_max = 0.0;
    for (int i = 0; i < N_x * N_y; ++i)
        if (I[i] > I_max) I_max = I[i];

    FILE *f = fopen(filename, "wb");
    if (!f) return;

    // PGM header
    fprintf(f, "P5\n%d %d\n255\n", N_x, N_y);

    // Write pixels bottom-to-top (flip Y-axis)
    for (int j = N_y - 1; j >= 0; --j) {
        for (int i = 0; i < N_x; ++i) {
            int idx = j * N_x + i;
            uint8_t val = (uint8_t)(255.0 * sqrt(I[idx] / I_max)); // sqrt for better dynamic range
            fwrite(&val, 1, 1, f);
        }
    }

    fclose(f);
}



bool ds_simulation_run(DsContext *detscat, DsError *err) {
    assert(detscat);

    bool exit_code = true;

    double lam = detscat->cfg.wavelength_nm * DS_CONST_NM2M;


    double zcam = ds_math_v3norm(&detscat->cfg.camera_center_position_m);

    // const double z = detscat->cam.intrinsics.f;
    const double z = 1/((1/detscat->cam.intrinsics.f) - (1/zcam));
    ds_log(DS_INFO, "Distance: %lf", z);

    const double D_a = detscat->cam.intrinsics.f / detscat->cam.f_number;

    const size_t M_x = 501;
    const size_t M_y = 501;
 
    const size_t N_x = 2001;
    const size_t N_y = 2001;


    const double dxi = D_a / (M_x - 1);
    ds_log(DS_INFO, "dxi = %lf", dxi);
    const double deta = D_a / (M_y - 1);

    const double dx = lam * z / ((N_x - 1) * dxi); 
    const double dy = lam * z / ((N_y - 1) * deta); 
    const double L_x = dx * (N_x - 1);
    const double L_y = dy * (N_y - 1);

    const int M_tot = M_x * M_y;
    const int N_tot = N_x * N_y;

    double N_F = (D_a / 2.0) * (D_a / 2.0) / (lam * z);
    ds_log(DS_INFO, "Fresnel Number, N_F = %lf", N_F);


    double *XI = NULL, *ETA = NULL;
    double *X = NULL, *Y = NULL;
    Complex *E_a = NULL, *prod = NULL, *prod_pad = NULL;
    double *I = NULL;
    fftw_complex *in = NULL, *out = NULL;
    fftw_plan p = NULL;


    XI = calloc(M_tot, sizeof(double));
    ETA = calloc(M_tot, sizeof(double));
    if (!XI || !ETA) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for aperture mesh");
        exit_code = false;
        goto cleanup;
    }


    E_a = calloc(3 * M_tot, sizeof(Complex));
    prod = calloc(3 * M_tot, sizeof(Complex));
    prod_pad = calloc(3 * N_tot, sizeof(Complex));
    if (!E_a || !prod || !prod_pad) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for aperture field");
        exit_code = false;
        goto cleanup;
    }

    X = calloc(N_tot, sizeof(double));
    Y = calloc(N_tot, sizeof(double));
    I = calloc(N_tot, sizeof(double));
    in = fftw_malloc(sizeof(fftw_complex) * N_tot * 3);
    out = fftw_malloc(sizeof(fftw_complex) * N_tot * 3);
    if (!X || !Y || !I || !in || !out) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for image field");
        exit_code = false;
        goto cleanup;
    }


    // Incident wave
    double E0 = ds_model_calculate_field_strength(
        detscat->cfg.beam_diameter_mm,
        detscat->cfg.pulse_energy_mj,
        detscat->cfg.pulse_width_ns);

    ComplexVec2 p_hat = {detscat->cfg.e01_coeff, detscat->cfg.e02_coeff};
    ds_math_cplx_vec2_normalize(&p_hat, &p_hat, 
                                     ds_math_cplx_vec2_abs(&p_hat));

    double k = 2.0 * DS_PI / lam;

    DsVec3 k_i = {k, 0, 0};

    // Calculate aperture field 
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < M_tot; ++i) {
        XI[i] = -D_a / 2.0 + (i % M_x) * dxi;
        ETA[i] = -D_a / 2.0 + (i / M_x) * deta;

        DsVec3 r_aperture;
        ds_camera_c2w(&r_aperture, &(DsVec3){XI[i], ETA[i], 0.0}, 
                           &detscat->cam);

        DsVec3 k_s;
        ds_math_v3normalize(&k_s, &r_aperture);
        ds_math_v3scale(&k_s, &k_s, k);

        double phi = atan2(k_s.z, k_s.y) * 180.0 / DS_PI;
        double theta = acos(k_s.x / k) * 180.0 / DS_PI;

        if (i == 0) {
            printf("Sample point\n");
            printf("%lf %lf %lf\n", XI[i], ETA[i], 0.0);
            printf("%lf %lf %lf\n", r_aperture.x, r_aperture.y, r_aperture.z);
            printf("%lf %lf\n", theta * DS_PI / 180.0, phi * DS_PI / 180.0);
        }







        // Sum over particles 
        ComplexVec2 E_s = {0};
        for (size_t j = 0; j < detscat->prt.n_particles; ++j) {
            DsVec3 r_particle = detscat->prt.particles[j].position;
            
            ComplexMat2 fmatrix = ds_ddscat_get_fmatrix(
                detscat->ddscat.fmls[j], phi, theta);

            double rel_phase = ds_math_v3dot(&k_i, &r_particle) - 
                               ds_math_v3dot(&k_s, &r_particle);
            Complex exp_rel_phase = ds_math_cexp(
                (Complex){0.0, rel_phase}
            );

            ComplexVec2 fp;
            ds_math_cplx_mat2_cplx_vec2_mult(&fp, &fmatrix, &p_hat);
            ds_math_cplx_vec2_scale(&fp, &fp, exp_rel_phase);
            ds_math_cplx_vec2_scale(&fp, &fp, (Complex){E0, 0.0});
            ds_math_cplx_vec2_add(&E_s, &E_s, &fp);
        }

        double r = ds_math_v3norm(&r_aperture);
        double glob_phase = ds_math_v3dot(&k_s, &r_aperture);
        Complex exp_glob_phase = ds_math_cexp(
            (Complex){0.0, glob_phase});
        ds_math_cplx_vec2_scale(&E_s, &E_s, exp_glob_phase);
        ds_math_cplx_vec2_scale(&E_s, &E_s, (Complex){1 / (k * r), 0.0});

        // Rotate to camera frame 
        double theta_rad = theta * DS_PI / 180.0;
        double phi_rad = phi * DS_PI / 180.0;

        Complex wE_s_x = ds_math_cmul_real(E_s.x, -sin(theta_rad)); 
        Complex wE_s_y = ds_math_cadd(
            ds_math_cmul_real(E_s.x, cos(theta_rad) * cos(phi_rad)),
            ds_math_cmul_real(E_s.y, -sin(phi_rad)));
        Complex wE_s_z = ds_math_cadd(
            ds_math_cmul_real(E_s.x, cos(theta_rad) * sin(phi_rad)),
            ds_math_cmul_real(E_s.y, cos(phi_rad)));
        ComplexVec3 wE_s = {wE_s_x, wE_s_y, wE_s_z};

        ComplexVec3 cE_s;
        ds_math_mat3_cplx_vec3_mult(&cE_s,
                                         &detscat->cam.extrinsics.rotation,
                                         &wE_s);
        ds_math_cplx_vec3_add_real(&cE_s, &cE_s,
                                        &detscat->cam.extrinsics.translation);


        
        // Populate aperture fields 
        if (ds_pupil(XI[i], ETA[i], D_a / 2.0)) {

            Complex E[3] = {cE_s.x, cE_s.y, cE_s.z};


            double qp = DS_PI  * (XI[i] * XI[i] + ETA[i] * ETA[i]) /
                        (lam * z);
            Complex exp_qp = ds_math_cexp((Complex){0.0, qp});

            // Lens
            double lp = - DS_PI  * (XI[i] * XI[i] + ETA[i] * ETA[i]) /
                        (lam * detscat->cam.intrinsics.f);
            Complex exp_lp = ds_math_cexp((Complex){0.0, lp});

            for (size_t kk = 0; kk < 3; ++kk) {
                size_t idx = i + kk * M_tot;
                E_a[idx] = E[kk];
                Complex lprod = ds_math_cmul(E_a[idx], exp_lp);
                prod[idx] = ds_math_cmul(lprod, exp_qp);
            }
        } else {
            for (size_t kk = 0; kk < 3; ++kk) {
                size_t idx = i + kk * M_tot;
                E_a[idx] = (Complex){0.0, 0.0};
                prod[idx] = (Complex){0.0, 0.0};
            }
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
        X[i] = -L_x / 2.0 + (i % N_x) * dx;
        Y[i] = -L_y / 2.0 + (i / N_x) * dy;
        for (size_t kk = 0; kk < 3; ++kk) {
            size_t idx = i + kk * N_tot;
            in[idx][0] = prod_pad[idx].re;
            in[idx][1] = prod_pad[idx].im;
        }
    }

    int rank = 2;
    int n[] = {N_y, N_x};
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

    for (size_t i = 0; i < N_tot; ++i) {
        double Ex_re = out[i + 0 * N_tot][0];
        double Ex_im = out[i + 0 * N_tot][1];
        double Ey_re = out[i + 1 * N_tot][0];
        double Ey_im = out[i + 1 * N_tot][1];
        double Ez_re = out[i + 2 * N_tot][0];
        double Ez_im = out[i + 2 * N_tot][1];

        I[i] = scale * (
            (Ex_re * Ex_re + Ex_im * Ex_im) +
            (Ey_re * Ey_re + Ey_im * Ey_im) +
            (Ez_re * Ez_re + Ez_im * Ez_im)
        );
    }

    // obtain pixels

    // quick check
    save_pgm("test.pgm", I, N_x, N_y);

    goto cleanup;

cleanup:
    free(XI); free(ETA);
    free(X); free(Y);
    free(E_a); free(prod); free(prod_pad);
    free(I);
    fftw_free(in); fftw_free(out);
    fftw_destroy_plan(p);
    return exit_code;
}














bool ds_construct_image(DsContext *detscat, DsError *err) {
    assert(detscat);

    size_t n = (size_t)(detscat->cam.image.width) * (size_t)(detscat->cam.image.height);
    assert(n / (size_t)(detscat->cam.image.width) == (size_t)(detscat->cam.image.height));

    double max = detscat->cam.image.intensities[0];
    for (size_t i = 1; i < n; ++i) {
        if (detscat->cam.image.intensities[i] > max) {
            max = detscat->cam.image.intensities[i];
        }
    }

    // double min = detscat->cam.image.intensities[0];
    // for (size_t i = 1; i < n; ++i) {
    //     if (detscat->cam.image.intensities[i] < min) {
    //         min = detscat->cam.image.intensities[i];
    //     }
    // }

    for (size_t i = 0; i < n; ++i) {
        // detscat->cam.image.pixels[i] = (unsigned char)((detscat->cam.image.intensities[i] - min) / (max - min) * 255.0); 
        detscat->cam.image.pixels[i] = (unsigned char)(detscat->cam.image.intensities[i] / max * 255.0); 
    }

    if (!stbi_write_png("output.png", detscat->cam.image.width, detscat->cam.image.height,1, detscat->cam.image.pixels, detscat->cam.image.width)) {
        DS_SET_ERROR(err, DS_ERR_IMAGE,
                          "Could not write the particle image.");
        return false;
    }

    return true;
}
