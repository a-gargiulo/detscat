#ifndef DS_DA
#define DS_DA

#include <stddef.h>
#include <stdbool.h>

#define DS_DA_MAX_CAP (1UL << 30)

typedef struct {
    void *data;
    size_t element_size;
    size_t length;
    size_t capacity;
} DsDa;

bool ds_da_init(DsDa *da, size_t element_size, size_t initial_capacity);

bool ds_da_append(DsDa *da, const void* value); 

void* ds_da_get(DsDa *da, size_t index); 

bool ds_da_set(DsDa *da, size_t index, const void *value);

bool ds_da_reserve(DsDa *da, size_t needed_cap); 

void ds_da_free(DsDa *da);

#endif  // DS_DA
