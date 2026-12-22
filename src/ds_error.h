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

/* DS_SET_ERROR(err, status, fmt, args...): the format string is the first variadic argument,
 * so a message without arguments is valid ISO C (no GNU ##__VA_ARGS__ needed). */
#define DS_SET_ERROR(err, status, ...)                                         \
    do {                                                                       \
        if ((err)) {                                                           \
            ds_error_set((err), __FILE__, __func__, __LINE__, (status),        \
                         __VA_ARGS__);                                         \
        }                                                                      \
    } while (0)

const char *ds_error_status_to_str(DsStatus status);

#endif  // DS_ERROR_H
