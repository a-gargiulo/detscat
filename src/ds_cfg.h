#ifndef DS_CFG_H
#define DS_CFG_H

#include "detscat.h"

#include "ds_math.h"
#include "ds_str.h"

#include <stdbool.h>

typedef struct {

    // Light source
    double         wavelength_nm;
    double         pulse_energy_mj;
    double         pulse_width_ns;
    double         beam_diameter_mm;
    DsVec3           polarization_vector;       // real part of E, lab frame, any length
    DsVec3           polarization_vector_imag;  // imaginary part (optional, default 0)
    DsVec3           light_source_direction;

    // Particles
    DsStr            particles_file_path;

    // Camera
    DsVec3           camera_center_position_m;
    DsVec3           camera_direction;
    DsVec3           camera_up;        // lab direction at the top of the picture (optional)
    double         focal_length_mm;
    double         focus_distance_m; // lens to sharp plane, along camera_direction
    double         f_number;
    double         sensor_width_mm;
    double         sensor_height_mm;
    int            sensor_resolution_x_px;
    int            sensor_resolution_y_px;

    // Grids (samples per side; optional, defaults in ds_cfg_init)
    int            aperture_grid_size;  // aperture field, M_x = M_y
    int            fft_grid_size;       // zero-padded FFT grid, N_x = N_y

    // Output
    bool           write_fields;  // aperture_field.npy, intensity.npy, image.npy

} DsConfig;

#define DS_CFG_APERTURE_GRID_SIZE_DEFAULT 501
#define DS_CFG_FFT_GRID_SIZE_DEFAULT 2000

bool ds_cfg_init(DsConfig *cfg, DsError *err);
void ds_cfg_free(DsConfig *cfg);
bool ds_cfg_load(const char *cfg_file_path, DsConfig *cfg,
                      DsError *err);

#endif  // DS_CFG_H
