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
#include <stdlib.h>
#include <stdio.h>

// --- Public API ---
bool ds_camera_init(DsCamera *cam, const DsConfig *cfg, const DsTransform *glob_t, DsError *err) {
    assert(cam && cfg && glob_t);

    // Forward (view direction) in CALC frame
    ds_transform_vec(&cam->axes.n, glob_t, &cfg->camera_direction);

    // Build right and up axes from "preferred up" direction 
    DsVec3 preferred_up_global = (DsVec3){0, -1, 0};
    DsVec3 preferred_up_calc;

    ds_transform_vec(&preferred_up_calc, glob_t, &preferred_up_global);
    
    if(!ds_vec3_basis_from_dir(&cam->axes.r, &cam->axes.u, &cam->axes.n, &cam->axes.n, &preferred_up_calc, DS_AXIS_Z, DS_AXIS_Y)) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                     "camera_direction=(%g, %g, %g) is zero, non-finite, or within 0.06 degrees of the reference +/-(0,-1,0)", cfg->camera_direction.x, cfg->camera_direction.y, cfg->camera_direction.z);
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

// void ds_camera_pixel_coordinate_to_world(DsVec3 *p, int u, int v, const DsCamera *cam) {
//     // p->x = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m11 +
//     //        cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m21 +
//     //        cam->intrinsics.f * cam->extrinsics.rotation.m31 -
//     //        cam->extrinsics.translation.x;
//     // p->y = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m12 +
//     //        cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m22 +
//     //        cam->intrinsics.f * cam->extrinsics.rotation.m32 -
//     //        cam->extrinsics.translation.y;
//     // p->z = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m13 +
//     //        cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m23 +
//     //        cam->intrinsics.f * cam->extrinsics.rotation.m33 -
//     //        cam->extrinsics.translation.z;
//     p->x = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m11 +
//            cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m21 +
//            cam->intrinsics.f * cam->extrinsics.rotation.m31 -
//            cam->extrinsics.translation.x * cam->extrinsics.rotation.m11 -
//            cam->extrinsics.translation.y * cam->extrinsics.rotation.m21 -
//            cam->extrinsics.translation.z * cam->extrinsics.rotation.m31;
//     p->y = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m12 +
//            cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m22 +
//            cam->intrinsics.f * cam->extrinsics.rotation.m32 -
//            cam->extrinsics.translation.x * cam->extrinsics.rotation.m12 -
//            cam->extrinsics.translation.y * cam->extrinsics.rotation.m22 -
//            cam->extrinsics.translation.z * cam->extrinsics.rotation.m32;
//     p->z = cam->intrinsics.p_x * (u - cam->intrinsics.c_x) * cam->extrinsics.rotation.m13 +
//            cam->intrinsics.p_y * (v - cam->intrinsics.c_y) * cam->extrinsics.rotation.m23 +
//            cam->intrinsics.f * cam->extrinsics.rotation.m33 -
//            cam->extrinsics.translation.x * cam->extrinsics.rotation.m13 -
//            cam->extrinsics.translation.y * cam->extrinsics.rotation.m23 -
//            cam->extrinsics.translation.z * cam->extrinsics.rotation.m33;
// }


// void ds_camera_pixel_observation_direction(const DsCamera *camera, DsVec3 *d, int u, int v) {
//     DsVec3 dir;

//     dir.x = camera->p_x * (u - camera->c_x) * camera->r.x +
//             camera->p_y * (v - camera->c_y) * camera->u.x +
//             camera->f * camera->n.x;
//     dir.y = camera->p_x * (u - camera->c_x) * camera->r.y +
//             camera->p_y * (v - camera->c_y) * camera->u.y +
//             camera->f * camera->n.y;
//     dir.z = camera->p_x * (u - camera->c_x) * camera->r.z +
//             camera->p_y * (v - camera->c_y) * camera->u.z +
//             camera->f * camera->n.z;

//     double dir_norm = mymath_vec3_abs(&dir);

//     d->x = dir.x / dir_norm;
//     d->y = dir.y / dir_norm;
//     d->z = dir.z / dir_norm;
// }


int ds_camera_get_pixel_index(int u, int v, const DsImage* img) {
    // Row-major
    return v * img->width + u;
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
