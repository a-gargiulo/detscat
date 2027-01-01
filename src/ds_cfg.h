#ifndef DS_CFG_H
#define DS_CFG_H

#include "detscat.h"

#include "ds_math.h"
#include "ds_str.h"

#include <stdbool.h>

#define DS_CFG_APERTURE_GRID_SIZE_DEFAULT 501
#define DS_CFG_FFT_GRID_SIZE_DEFAULT 2000

// SI units (except wavelength_nm), lab frame. Directions: any nonzero length.
typedef struct {
    // Light source
    DsVec3 light_source_direction;    // direction the light travels in
    DsVec3 polarization_vector;       // real part of E
    DsVec3 polarization_vector_imag;  // imaginary part (optional, default 0)
    double wavelength_nm;
    double pulse_energy_J;
    double pulse_width_s;
    double beam_diameter_m;

    // Particles
    DsStr particles_file_path;

    // Camera
    DsVec3 camera_center_position_m;  // center of the lens
    DsVec3 camera_direction;          // from the lens to the scene
    DsVec3 camera_up;  // top of the picture (optional, default (0,1,0))
    double focal_length_m;
    double f_number;
    double focus_distance_m;  // lens to sharp plane, along camera_direction
    double sensor_width_m;
    double sensor_height_m;
    int sensor_resolution_x_px;
    int sensor_resolution_y_px;

    // Grids (samples per side; optional, defaults above)
    int aperture_grid_size;  // aperture field, M_x = M_y
    int fft_grid_size;       // zero-padded FFT grid, N_x = N_y

    // Output
    bool write_fields;  // aperture_field.npy, intensity.npy, image.npy
} DsConfig;

bool ds_cfg_init(DsConfig *cfg, DsError *err);  // cfg must be zeroed
bool ds_cfg_load(const char *path, DsConfig *cfg, DsError *err);
void ds_cfg_free(DsConfig *cfg);

#endif  // DS_CFG_H
