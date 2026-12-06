#include <stdio.h>

#include "detscat.h"

int main(int argc, char **argv) {
    int exit_code = 0;

    if (argc < 2 || !*argv[1]) {
        printf("[\033[91mERROR\033[0m]: "
                "\033[93mUsage\033[0m: "
                "\033[90m%s <path_to_cfg_file>\033[0m\n", argv[0]);
        return 1;
    }
    const char *cfg_file_path = argv[1];

    DsError *err = ds_error_create();
    DsContext *detscat = NULL;

    if (!ds_init(err)) {
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }
    ds_log(DS_INFO, "DetScat initialized successfully");

    detscat = ds_create(cfg_file_path, err);
    if (!detscat) {
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }

    if (!ds_load_data(detscat, err)) {
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }

    if (!ds_setup_camera(detscat, err)) {
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }

    if (!ds_simulation_run(detscat, err)) {
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }

   if (!ds_construct_image(detscat, err)) { 
        ds_log_error(err);
        exit_code = 1;
        goto cleanup;
    }

cleanup:
    ds_destroy(&detscat);
    ds_error_destroy(&err);

    if (exit_code == 0)
        ds_log(DS_INFO, "DetScat terminated successfully");

    ds_shutdown();
    return exit_code;
}
