#include "ds_str.h"

#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static bool ds_str_grow(DsStr *s, size_t min_capacity) {
    if (!s || min_capacity == 0) return false;
    if (min_capacity > STR_MAX_CAP) return false;

    if (s->capacity >= min_capacity) return true;

    size_t new_cap = s->capacity ? s->capacity : STR_INIT_CAP;
    while (new_cap < min_capacity) {
        if (new_cap > STR_MAX_CAP / 2) {
            new_cap = STR_MAX_CAP;
            break;
        }
        new_cap *= 2;
    }

    char *new_data = realloc(s->data, new_cap);
    if (!new_data) return false;

    s->data = new_data;
    s->capacity = new_cap;

    return true;
}

char *ds_str_raw_trim(char *s) {
    if (s == NULL) return NULL;

    char *start = s;
    while (isspace((unsigned char)*start)) start++;

    if (*start == '\0') {
        *s = '\0';
        return s;
    }

    // use 'dst' to shift the trimmed sing to the start of 's',
    // preserving 's' as the original base pointer.
    char *dst = s;
    if (start != s) {
        while ((*dst++ = *start++));
    }

    char *end;
    end = s;
    while (*end) end++;
    end--;

    while (end >= s && isspace((unsigned char)*end)) *end-- = '\0';

    return s;
}

int ds_str_raw_strcasecmp(const char *s1, const char *s2) {
    unsigned char c1, c2;
    while (*s1 || *s2) {
        c1 = (unsigned char)*s1;
        c2 = (unsigned char)*s2;
        c1 = (unsigned char)tolower(c1);
        c2 = (unsigned char)tolower(c2);
        if (c1 != c2) return c1 - c2;
        if (*s1) s1++;
        if (*s2) s2++;
    }
    return 0;
}

char *ds_str_raw_normpath(char *path) {
    if (path == NULL) return NULL;

    char *p = path;
    while (*p) {
        if (*p == '\\') *p = '/';
        p++;
    }

    return path;
}

char *ds_str_raw_strdup(const char *s) {
    if (!s) return NULL;

    size_t n_s = strlen(s);
    char *buf = malloc(n_s + 1);
    if (!buf) return NULL;

    memcpy(buf, s, n_s + 1);
    return buf;
}

bool ds_str_init(DsStr *s) {
    if (!s) return false;
    s->data = malloc(STR_INIT_CAP);
    if (!s->data) return false;
    s->data[0] = '\0';
    s->length = 0;
    s->capacity = STR_INIT_CAP;
    return true;
}

bool ds_str_init_fmt(DsStr *s, const char *fmt, ...) {
    if (!s || !fmt) return false;

    va_list args;
    va_start(args, fmt);
    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    if (needed < 0) return false;

    if (!ds_str_grow(s, (size_t)needed + 1)) return false;

    va_start(args, fmt);
    vsnprintf(s->data, s->capacity, fmt, args);
    va_end(args);

    s->length = (size_t)needed;
    return true;
}

void ds_str_free(DsStr *s) {
    if (!s) return;
    free(s->data);
    s->data = NULL;
    s->length = 0;
    s->capacity = 0;
}

bool ds_str_reserve(DsStr *s, size_t needed_cap) {
    if (!s || needed_cap == 0) return false;
    return ds_str_grow(s, needed_cap);
}

bool ds_str_set(DsStr *s, const char *src) {
    if (!s || !src) return false;
    size_t n = strlen(src);
    if (!ds_str_grow(s, n + 1)) return false;
    memcpy(s->data, src, n + 1);
    s->length = n;
    return true;
}

bool ds_str_copy(DsStr *dst, const DsStr *src) {
    if (!dst || !src) return false;
    if (!ds_str_grow(dst, src->length + 1)) return false;
    memcpy(dst->data, src->data, src->length + 1);
    dst->length = src->length;
    return true;
}

bool ds_str_append_cstr(DsStr *s, const char *cstr) {
    if (!s || !cstr) return false;
    size_t slen = strlen(cstr);
    if (!ds_str_grow(s, s->length + slen + 1)) return false;
    memcpy(s->data + s->length, cstr, slen + 1);
    s->length += slen;
    return true;
}

bool ds_str_append_str(DsStr *s, const DsStr *other) {
    if (!s || !other || !other->data) return false;
    if (!ds_str_grow(s, s->length + other->length + 1)) return false;
    memcpy(s->data + s->length, other->data, other->length + 1);
    s->length += other->length;
    return true;
}

bool ds_str_append_char(DsStr *s, char c) {
    if (!s) return false;
    if (!ds_str_grow(s, s->length + 2)) return false;
    s->data[s->length++] = c;
    s->data[s->length] = '\0';
    return true;
}

bool ds_str_is_valid(const DsStr *s) {
    if (!s || !s->data) return false;
    if (s->capacity == 0 || s->length > s->capacity) return false;
    if (s->capacity > STR_MAX_CAP) return false;
    if (s->data[s->length] != '\0') return false;
    return true;
}
