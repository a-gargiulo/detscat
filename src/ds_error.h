#ifndef DS_ERROR_H
#define DS_ERROR_H


#include "detscat.h"


struct DsError {
    const char *file_name;
    const char *function_name;
    int line_number;
    DsStatus status;
    char message[256];
};


void ds_error_set(DsError *err, const char *src, const char *func,
                  int lineno, DsStatus status, const char *fmt, ...);

#define DS_SET_ERROR(err, status, fmt, ...)                                    \
    do {                                                                       \
        if ((err)) {                                                           \
            ds_error_set((err), __FILE__, __func__, __LINE__, (status), (fmt), \
                         ##__VA_ARGS__);                                       \
        }                                                                      \
    } while (0)

const char *ds_error_status_to_str(DsStatus status);

#endif  // DS_ERROR_H
