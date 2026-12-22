#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "detscat.h"

int main(int argc, char **argv) {
    int exit_code = 0;

    /* Usage: detscat [-o|--output-dir <folder>] <path_to_cfg_file> */
    const char *cfg_file_path = NULL;
    const char *output_dir = NULL;
    bool usage_error = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output-dir") == 0) {
            if (i + 1 >= argc || !*argv[i + 1]) {
                usage_error = true;
                break;
            }
            output_dir = argv[++i];
        } else if (!cfg_file_path && *argv[i] && argv[i][0] != '-') {
            cfg_file_path = argv[i];
        } else {
            usage_error = true;
            break;
        }
    }
    if (usage_error || !cfg_file_path) {
        printf("[\033[91mERROR\033[0m]: "
                "\033[93mUsage\033[0m: "
                "\033[90m%s [-o|--output-dir <folder>] <path_to_cfg_file>\033[0m\n",
                argv[0]);
        return 1;
    }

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

    if (output_dir && !ds_set_output_dir(detscat, output_dir, err)) {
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
