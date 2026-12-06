#include "ds_da.h"

#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>


static bool ds_da_grow(DsDa *da, size_t min_capacity) {
    if (!da || min_capacity == 0) return false;
    if (min_capacity > DS_DA_MAX_CAP) return false;

    if (da->capacity >= min_capacity) return true;

    size_t new_capacity = da->capacity ? da->capacity : 1;
    while (new_capacity < min_capacity) {
        if (new_capacity > DS_DA_MAX_CAP / 2) {
            new_capacity = DS_DA_MAX_CAP;
            break;
        }
        new_capacity *= 2;
    }

    void *new_data = realloc(da->data, new_capacity * da->element_size);
    if (!new_data) return false;

    da->data = new_data;
    da->capacity = new_capacity;

    return true;
}

bool ds_da_init(DsDa *da, size_t element_size, size_t initial_capacity) {
    if (!da || element_size == 0 || initial_capacity == 0) return false;

    da->data = malloc(initial_capacity * element_size);
    if (!da->data) {
        da->capacity = 0;
        da->length = 0;
        da->element_size = 0;
        return false;
    }

    da->element_size = element_size;
    da->length = 0;
    da->capacity = initial_capacity;

    return true;
}

bool ds_da_append(DsDa *da, const void* value) {
    if (!da || !value) return false;
    if (!ds_da_grow(da, da->length + 1)) return false;
    memcpy((unsigned char*)da->data + da->length * da->element_size, value, da->element_size);
    da->length++;
    return true;
}

void* ds_da_get(DsDa *da, size_t index) {
    if (!da || index >= da->length) return NULL;
    return (unsigned char*)da->data + index * da->element_size;
}

bool ds_da_set(DsDa *da, size_t index, const void *value) {
    if (!da || !value || index >= da->length) return false;
    memcpy((unsigned char*)da->data + index * da->element_size, value, da->element_size);
    return true;
}

bool ds_da_reserve(DsDa *da, size_t needed_cap) {
    if (!da || needed_cap == 0) return false;
    return ds_da_grow(da, needed_cap);
}

void ds_da_free(DsDa *da) {
    if (!da) return;
    free(da->data);
    da->data = NULL;
    da->length = da->capacity = da->element_size = 0;
}
