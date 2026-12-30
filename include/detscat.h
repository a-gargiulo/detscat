#ifndef DETSCAT_H
#define DETSCAT_H


#include <stdbool.h>


/* ==========================================================================
 * Enums
 * ========================================================================== */
/* Log levels */
#define DS_LOG_LEVEL_LIST                                                      \
    X(DEBUG)                                                                   \
    X(INFO)                                                                    \
    X(WARNING)                                                                 \
    X(ERROR)

typedef enum {
#define X(name) DS_##name,
    DS_LOG_LEVEL_LIST 
#undef X
} DsLogLevel;

/* Status codes */
#define DS_STATUS_LIST                                                         \
    X(OK, "OK")                                                                \
    X(ERR_CMD_ARG, "Invalid or missing command-line argument")                 \
    X(ERR_IMAGE, "Image generation error")                                     \
    X(ERR_INVALID_ARG, "Invalid argument")                                     \
    X(ERR_IO, "File input/output error")                                       \
    X(ERR_KEY_LOOKUP, "Key lookup error")                                      \
    X(ERR_MEMORY, "Memory allocation error")                                   \
    X(ERR_MSG_ENCODE, "Message encoding error")                                \
    X(ERR_OVERFLOW, "Overflow error")                                          \
    X(ERR_PARSE, "Parsing error")                                              \
    X(ERR_RANGE, "Argument out of range")                                      \
    X(ERR_UNDERFLOW, "Underflow error")                                        \
    X(UNKNOWN, "Unknown status")

typedef enum {
#define X(name, msg) DS_##name,
    DS_STATUS_LIST
#undef X
} DsStatus;


/* ==========================================================================
 * Structs (opaque)
 * ========================================================================== */
typedef struct DsContext DsContext;
typedef struct DsError DsError;


/* ==========================================================================
 * Core
 * ========================================================================== */
/* Detscat context lifecycle */
DsContext *ds_create(const char *cfg_file_path, DsError *err);
void ds_destroy(DsContext **detscat);

/**
 * Set the folder that all output files are written to (default: the current folder).
 * The folder must already exist; writing fails with DS_ERR_IO otherwise.
 */
bool ds_set_output_dir(DsContext *detscat, const char *dir, DsError *err);

/* Load simulation data */
bool ds_load_data(DsContext *detscat, DsError *err);

bool ds_setup_camera(DsContext *detscat, DsError *err);

bool ds_simulation_run(DsContext *detscat, DsError *err);


/* Inspect data */
void ds_print_cfg(const DsContext *detscat);
void ds_print_prt(const DsContext *detscat);
void ds_print_ddscat(const DsContext *detscat);


/* ==========================================================================
 * System level functions
 * ========================================================================== */
bool ds_init(DsError *err);
void ds_shutdown(void);


/* ==========================================================================
 * Error tracking
 * ========================================================================== */
/* Lifetime */
DsError *ds_error_create(void);
void ds_error_destroy(DsError **err);

/* Getters */
DsStatus ds_error_status(const DsError *err);
const char *ds_error_message(const DsError *err);


/* ==========================================================================
 * Logging
 * ========================================================================== */
/* GCC and Clang check the values against the format string, as for printf */
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
void ds_log(DsLogLevel level, const char *fmt, ...);
void ds_log_error(const DsError *err);


#endif  //  DETSCAT_H
