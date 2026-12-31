#include "ds_cfg.h"

#include "detscat.h"

#include "ds_error.h"
#include "ds_limits.h"
#include "ds_str.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>

// --- Internal helpers (SHARED) ---
bool ds_cfg_init(DsConfig *cfg, DsError *err) {
    assert(cfg);

    cfg->camera_up = (DsVec3){0.0, 1.0, 0.0};
    cfg->aperture_grid_size = DS_CFG_APERTURE_GRID_SIZE_DEFAULT;
    cfg->fft_grid_size = DS_CFG_FFT_GRID_SIZE_DEFAULT;

    if (!ds_str_init(&cfg->particles_file_path) ||
        !ds_str_reserve(&cfg->particles_file_path, DS_CFG_PATH_INIT)) {
        ds_cfg_free(cfg);
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Failed to allocate memory for cfg data");
        return false;
    }

    return true;
}

void ds_cfg_free(DsConfig *cfg) {
    if (!cfg) return;
    ds_str_free(&cfg->particles_file_path);
}
