#ifndef DS_DDSCAT_H
#define DS_DDSCAT_H

#include <complex.h>
#include <stdbool.h>
#include <stddef.h>

#include "detscat.h"
#include "ds_math.h"
#include "ds_str.h"

struct DsPrt;

typedef double DsPlane[4];

typedef struct {
    double beta, theta, phi;
    DsVec3 a1, a2;
} DsDdscatOrientation;

typedef struct {
    double min;
    double max;
    size_t n;
    char method[8];
} DsDdscatSamplingParams;

typedef struct {
    int w;
    int r;
    int k;
    double wavelength;
    double radius;
    DsDdscatOrientation orientation;
} DsDdscatCase;

typedef struct {
    DsCVec3 e01;
    DsStr *components;
    DsPlane *scat_planes;
    DsDdscatOrientation *orientations;
    double *wavelengths;
    DsDdscatCase *cases;
    double *radii;
    size_t n_cases;
    size_t n_orientations;
    size_t n_wavelengths;
    size_t n_radii;
    size_t n_components;
    size_t n_scat_planes;
} DsDdscatParams;

typedef struct {
    double phi;
    double *theta;
    double complex *f11;
    double complex *f21;
    double complex *f12;
    double complex *f22;
    size_t n_theta;
} DsDdscatFmatrix;

typedef struct {
    size_t refcount;  // for safe freeing after caching
    DsDdscatFmatrix *fmats;
    size_t n_fmats;
} DsDdscatFml;

typedef struct {
    size_t n_pars;
    size_t n_fmls;
    size_t n_par_idxs;
    DsDdscatParams *pars;
    DsDdscatFml **fmls;  // "array of pointers to fml structs", double pointer due to caching
    size_t *par_idxs;
} DsDdscat;

bool ds_ddscat_init(DsDdscat *ddscat, size_t n_pars, size_t n_fmls,
                         size_t n_par_idxs, DsError *err);
void ds_ddscat_free(DsDdscat *ddscat);
void ds_ddscat_par_free(DsDdscatParams *par);
void ds_ddscat_par_free_subset(DsDdscatParams *par, size_t count);
void ds_ddscat_fml_free(DsDdscatFml *fml);
void ds_ddscat_fml_free_subset(DsDdscatFml *fml, size_t count);
bool ds_ddscat_par_load(const char *par_file_path,
                             DsDdscatParams *par, DsError *err);
bool ds_ddscat_fml_load(const char *fml_file_path, DsDdscatFml *fml,
                             DsDdscatParams *par, DsError *err);

DsCMat2 ds_ddscat_get_fmatrix(const DsDdscatFml *fml, double phi, double theta);

#endif  // DS_DDSCAT_H
