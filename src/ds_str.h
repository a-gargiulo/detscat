#ifndef DS_STR_H
#define DS_STR_H

#include "ds_base.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>

#define STR_INIT_CAP 16
#define STR_MAX_CAP (1UL << 30)

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
} DsStr;

char *ds_str_raw_trim(char *s);
char *ds_str_raw_normpath(char *path);
char *ds_str_raw_strdup(const char *s);
int ds_str_raw_strcasecmp(const char *s1, const char *s2);

bool ds_str_init(DsStr *s);
bool ds_str_init_fmt(DsStr *s, const char *fmt, ...) DS_PRINTF_FORMAT(2, 3);
void ds_str_free(DsStr *s);
bool ds_str_reserve(DsStr *s, size_t needed_cap);
bool ds_str_set(DsStr *s, const char *src);
bool ds_str_copy(DsStr *dst, const DsStr *src);
bool ds_str_append_str(DsStr *s, const DsStr *other);
bool ds_str_append_cstr(DsStr *s, const char *cstr);
bool ds_str_append_char(DsStr *s, char c);
bool ds_str_is_valid(const DsStr *s);

#define STR_ASSERT_VALID(s)                     \
    do {                                        \
        assert((s) != NULL);                    \
        assert((s)->capacity > 0);              \
        assert((s)->capacity <= STR_MAX_CAP);   \
        assert((s)->length < (s)->capacity);    \
        assert((s)->data != NULL);              \
        assert((s)->data[(s)->length] == '\0'); \
    } while (0)

#endif  // DS_STR_H
