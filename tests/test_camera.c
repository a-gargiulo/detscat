#include "ds_test.h"

#include "ds_camera.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

static void test_image_distance_known_values(void);
static void test_image_distance_rejects_invalid(void);

int main(void) {
    DS_RUN(test_image_distance_known_values);
    DS_RUN(test_image_distance_rejects_invalid);
    return DS_TEST_RESULT();
}

static void test_image_distance_known_values(void) {
    double z = 0.0;

    DS_CHECK(ds_camera_image_distance(&z, 0.3, 0.6)); /* 2f: 1:1 image */
    DS_CHECK_NEAR(z, 0.6, 1e-12);

    DS_CHECK(ds_camera_image_distance(&z, 0.3, 0.9));
    DS_CHECK_NEAR(z, 0.45, 1e-12);

    /* Focus far away: the image moves to the focal plane */
    DS_CHECK(ds_camera_image_distance(&z, 0.3, 1e12));
    DS_CHECK_NEAR(z, 0.3, 1e-12);

    /* Just above f: far away, but still finite and positive */
    DS_CHECK(ds_camera_image_distance(&z, 0.3, nextafter(0.3, 1.0)));
    DS_CHECK(isfinite(z) && z > 0.0);
}

static void test_image_distance_rejects_invalid(void) {
    const struct {
        double f, focus_distance;
    } cases[] = {
        {0.3, 0.3},      {0.3, 0.2998},   {0.3, 0.0}, /* missing key */
        {0.3, -1.0},     {0.0, 0.6},      {-0.3, 0.6},
        {NAN, 0.6},      {0.3, NAN},      {0.3, INFINITY},
        {-INFINITY, 0.6}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        double z = -1.0;
        bool ok = ds_camera_image_distance(&z, cases[i].f,
                                           cases[i].focus_distance);
        DS_CHECK(!ok);
        DS_CHECK_NEAR(z, -1.0, 0); /* output untouched */
        if (ok) fprintf(stderr, "  in case %zu\n", i);
    }
}
