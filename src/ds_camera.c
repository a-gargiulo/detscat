#include "ds_camera.h"

#include "detscat.h"

#include "ds_cfg.h"
#include "ds_error.h"
#include "ds_const.h"
#include "ds_transform.h"
#include "ds_math.h"


#include <assert.h>
#include <stdbool.h>
#include <math.h>

// --- Public API ---
bool ds_camera_init(DsCamera *cam, const DsConfig *cfg, const DsTransform *glob_t, DsError *err) {
    assert(cam && cfg && glob_t);

    // Forward (view direction) in CALC frame
    ds_transform_vec(&cam->axes.n, glob_t, &cfg->camera_direction);

    // The camera's y axis points down in the picture (x right, y down, z forward), so it is built
    // from the opposite of camera_up. Only the part perpendicular to the view direction counts.
    DsVec3 down_global, down_calc;
    ds_vec3_scale(&down_global, &cfg->camera_up, -1.0);
    ds_transform_vec(&down_calc, glob_t, &down_global);

    if (!ds_vec3_basis_from_dir(&cam->axes.r, &cam->axes.u, &cam->axes.n, &cam->axes.n, &down_calc,
                                DS_AXIS_Z, DS_AXIS_Y)) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                     "camera_direction=(%g, %g, %g) and camera_up=(%g, %g, %g) must be finite, not "
                     "zero, and not parallel (at least 0.06 degrees apart)",
                     cfg->camera_direction.x, cfg->camera_direction.y, cfg->camera_direction.z,
                     cfg->camera_up.x, cfg->camera_up.y, cfg->camera_up.z);
        return false;
    }

    // Rotation matrix CALC -> CAMERA
    DsMat3 R_tmp;
    ds_mat3_from_rows(&R_tmp, &cam->axes.r, &cam->axes.u, &cam->axes.n);

    // Camera center (origin of the CAMERA frame) in CALC frame
    DsVec3 center_calc;
    ds_transform_point(&center_calc, glob_t, &cfg->camera_center_position_m);

    // Transform CALC -> CAMERA
    ds_transform_from_origin(&cam->extrinsics, &R_tmp, &center_calc);

    // Camera intrinsics
    cam->intrinsics.f = cfg->focal_length_mm * DS_CONST_MM2M;

    if (cfg->sensor_resolution_x_px <= 0 || cfg->sensor_resolution_y_px <= 0) {
        DS_SET_ERROR(err, DS_ERR_RANGE,
                     "sensor_resolution_x_px (%d) and sensor_resolution_y_px (%d) must be "
                     "larger than 0",
                     cfg->sensor_resolution_x_px, cfg->sensor_resolution_y_px);
        return false;
    }

    if (!isfinite(cfg->sensor_width_mm) || !isfinite(cfg->sensor_height_mm) ||
        cfg->sensor_width_mm <= 0 || cfg->sensor_height_mm <= 0) {
        DS_SET_ERROR(err, DS_ERR_RANGE,
                     "sensor_width_mm (%g) and sensor_height_mm (%g) must be finite and larger "
                     "than 0",
                     cfg->sensor_width_mm, cfg->sensor_height_mm);
        return false;
    }

    cam->intrinsics.p_x = cfg->sensor_width_mm * DS_CONST_MM2M / cfg->sensor_resolution_x_px;
    cam->intrinsics.p_y = cfg->sensor_height_mm * DS_CONST_MM2M / cfg->sensor_resolution_y_px;

    cam->intrinsics.c_x = (cfg->sensor_resolution_x_px - 1.0) / 2.0;
    cam->intrinsics.c_y = (cfg->sensor_resolution_y_px - 1.0) / 2.0;

    cam->f_number = cfg->f_number;

    cam->image.width = cfg->sensor_resolution_x_px;
    cam->image.height= cfg->sensor_resolution_y_px;

    return true;
}

void ds_camera_free(DsCamera *cam) {
    if (!cam) return;

    cam->axes = (DsCameraAxes){0};
    cam->intrinsics = (DsCameraIntrinsic){0};
    cam->extrinsics = (DsTransform){0};
    cam->image.width = 0;
    cam->image.height = 0;
}

bool ds_camera_image_distance(double *out, double f, double focus_distance) {
    assert(out);
    if (!(isfinite(f) && isfinite(focus_distance)) ||
        (f <= 0.0) ||
        (focus_distance <= f)) {
        return false;
    }

    *out = f * focus_distance / (focus_distance - f);

    return true;
}
