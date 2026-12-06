#include "ds_camera.h"

#include "detscat.h"

#include "ds_cfg.h"
#include "ds_error.h"
#include "ds_const.h"
#include "ds_transform.h"
#include "ds_math.h"


#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>

// --- Public API ---
bool ds_camera_init(DsCamera *cam, const DsConfig *cfg, const DsTransform *glob_t, DsError *err) {
    assert(cam && cfg);


    // Forward (view direction) in CALC frame
    ds_math_mat3_vec3_mult(&cam->axes.n, &glob_t->rotation, &cfg->camera_direction);
    ds_math_v3normalize(&cam->axes.n, &cam->axes.n);


    // Build right and up axes from "preferred up" direction 
    DsVec3 preferred_up_global = (DsVec3){0, -1, 0};
    DsVec3 preferred_up_calc;
    ds_math_mat3_vec3_mult(&preferred_up_calc, &glob_t->rotation, &preferred_up_global);
    
    ds_math_v3basis_from_dir(&cam->axes.r, &cam->axes.u, &cam->axes.n, &cam->axes.n, &preferred_up_calc, DS_AXIS_CAMERA);

    // Rotation matrix CALC -> CAMERA
    ds_math_mat3_basis_to_rotmat(&cam->extrinsics.rotation, &cam->axes.r, &cam->axes.u, &cam->axes.n);


    // Translation vector - Camera center in CAMERA frame 
    DsVec3 cam_cntr_rot1;
    DsVec3 cam_cntr_rot2;
    DsVec3 cam_cntr_t1;
    // camera center expressed in CALC frame
    ds_math_mat3_vec3_mult(&cam_cntr_rot1, &glob_t->rotation, &cfg->camera_center_position_m); 
    ds_math_v3add(&cam_cntr_t1, &cam_cntr_rot1, &glob_t->translation);
    // find translation in CAMERA frame
    ds_math_mat3_vec3_mult(&cam_cntr_rot2, &cam->extrinsics.rotation, &cam_cntr_t1);
    ds_math_v3scale(&cam->extrinsics.translation, &cam_cntr_rot2, -1);


    // TEST
    FILE *fb = fopen("basis.txt", "a");
    fprintf(fb, "%lf %lf %lf\n%lf %lf %lf\n%lf %lf %lf\n",
            cam->extrinsics.rotation.m11, cam->extrinsics.rotation.m12, cam->extrinsics.rotation.m13,
            cam->extrinsics.rotation.m21, cam->extrinsics.rotation.m22, cam->extrinsics.rotation.m23,
            cam->extrinsics.rotation.m31, cam->extrinsics.rotation.m32, cam->extrinsics.rotation.m33);
    fprintf(fb, "%lf %lf %lf\n", cam->extrinsics.translation.x, cam->extrinsics.translation.y, cam->extrinsics.translation.z);
    fclose(fb);




    // Camera intrinsics
    cam->intrinsics.f = cfg->focal_length_mm * DS_CONST_MM2M;
    cam->intrinsics.p_x = cfg->sensor_width_mm * DS_CONST_MM2M / cfg->sensor_resolution_x_px;
    cam->intrinsics.p_y = cfg->sensor_height_mm * DS_CONST_MM2M / cfg->sensor_resolution_y_px;

    cam->intrinsics.c_x = (cfg->sensor_resolution_x_px - 1.0) / 2.0;
    cam->intrinsics.c_y = (cfg->sensor_resolution_y_px - 1.0) / 2.0;

    cam->f_number = cfg->f_number;

    cam->image.width = cfg->sensor_resolution_x_px;
    cam->image.height= cfg->sensor_resolution_y_px;

    size_t size = (size_t)(cam->image.width) * (size_t)(cam->image.height);
    // Check for overflow
    if (size / (size_t)(cam->image.width) != (size_t)(cam->image.height)) {
        DS_SET_ERROR(err, DS_ERR_OVERFLOW,
                          "Image size computation overflow");
        return false;
    }

    cam->image.pixels = calloc(size, sizeof(unsigned char));
    if (!cam->image.pixels) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for image");
        return false;
    }

    cam->image.intensities = calloc(size, sizeof(double));
    if (!cam->image.intensities) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for intensities");
        return false;
    }

    return true;
}

void ds_camera_free(DsCamera *cam) {
    if (!cam) return;

    if (cam->image.pixels) {
        free(cam->image.pixels);
        cam->image.pixels = NULL;
    }

    if (cam->image.intensities) {
        free(cam->image.intensities);
        cam->image.intensities = NULL;
    }

    cam->axes = (DsCameraAxes){0};
    cam->intrinsics = (DsCameraIntrinsic){0};
    cam->extrinsics = (DsCameraExtrinsic){0};
    cam->image.width = 0;
    cam->image.height = 0;
}

void ds_camera_w2c(DsVec3 *pc, const DsVec3 *pw, const DsCamera *cam) {
    assert(pc && pw && cam);

    ds_math_mat3_vec3_mult(pc, &cam->extrinsics.rotation, pw);
    ds_math_v3add(pc, pc, &cam->extrinsics.translation);
}

void ds_camera_c2w(DsVec3 *pw, const DsVec3 *pc, const DsCamera *cam) {
    assert(pc && pw && cam);

    DsMat3 rotmat;

    ds_math_v3sub(pw, pc, &cam->extrinsics.translation);
    ds_math_mat3_transpose(&rotmat, &cam->extrinsics.rotation);
    ds_math_mat3_vec3_mult(pw, &rotmat, pw);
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
