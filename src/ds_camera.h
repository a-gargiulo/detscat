#ifndef DS_CAMERA_H
#define DS_CAMERA_H

#include "detscat.h"

#include "ds_cfg.h"
#include "ds_math.h"
#include "ds_transform.h"


#include <stdbool.h>

typedef struct {
    unsigned char *pixels;
    double *intensities;
    int width;
    int height;
} DsImage;

typedef struct {
    double f;
    double p_x;
    double p_y;
    double c_x;
    double c_y;
} DsCameraIntrinsic;

typedef struct {
    DsVec3 translation;
    DsMat3 rotation;
} DsCameraExtrinsic;

typedef struct {
    DsVec3 r;
    DsVec3 u;
    DsVec3 n;
} DsCameraAxes;


typedef struct {
    DsImage image;
    DsCameraAxes axes;
    DsCameraIntrinsic intrinsics;
    DsCameraExtrinsic extrinsics;
    double f_number;
} DsCamera;

bool ds_camera_init(DsCamera *cam, const DsConfig *cfg, const DsTransform *glob_t, DsError *err);

void ds_camera_free(DsCamera *cam);

int ds_camera_get_pixel_index(int u, int v, const DsImage *img);


void ds_camera_w2c(DsVec3 *pc, const DsVec3 *pw, const DsCamera *cam);
void ds_camera_c2w(DsVec3 *pw, const DsVec3 *pc, const DsCamera *cam); 

// void ds_camera_pixel_coordinate_to_world(DsVec3 *p, int u, int v, const DsCamera *cam);

// void ds_camera_pixel_observation_direction(const DsCamera *camera,
//                                                 DsVec3 *d, int u, int v);

#endif  // DS_CAMERA_H
