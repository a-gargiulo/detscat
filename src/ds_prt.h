#ifndef DS_PRT_H
#define DS_PRT_H

#include <stdbool.h>
#include <stddef.h>

#include "detscat.h"
#include "ds_math.h"
#include "ds_str.h"

typedef struct {
    int w;  // W from DDSCAT file name wxxxryyykzzz.*
    int r;  // R from DDSCAT file name wxxxryyykzzz.*
    int k;  // K from DDSCAT file name wxxxryyykzzz.*
} DsPrtCaseId;

typedef struct {
    DsVec3 a1;
    DsVec3 a2;
    double theta;
    double phi;
    double beta;
} DsPrtOrientation;

typedef struct {
    DsStr type_id;
    double wavelength_nm;
    double eff_radius_um;
    DsPrtOrientation orientation;
    DsVec3 position;
    DsPrtCaseId case_id;
} DsPrtParticle;

typedef struct {
    DsStr type_id;
    DsStr data_dir;
} DsPrtType;

typedef struct DsPrt {
    DsPrtType *types;
    DsPrtParticle *particles;
    size_t n_types;
    size_t n_particles;
} DsPrt;

void ds_prt_free(DsPrt *prt);
bool ds_prt_load(const char *prt_file_path, DsPrt *prt, DsError *err);
void ds_prt_free_subset(DsPrt *prt, size_t types_count,
                             size_t particles_count);
void ds_prt_transform(DsPrtParticle *particles, size_t n, const DsVec3 *origin, const DsMat3 *rotmat);
void ds_prt_orientation_vec_to_angles(DsPrt *prt);

#endif  // DS_PRT_H
