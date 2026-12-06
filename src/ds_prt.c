#include "ds_prt.h"

#include "detscat.h"

#include "ds_error.h"
#include "ds_str.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>


// --- Internal helpers (PRIVATE) ---
static void ds_prt_clear_types(DsPrt *prt, size_t count) {
    if (!prt || !prt->types) return;

    for (size_t i = 0; i < count; ++i) {
        ds_str_free(&prt->types[i].type_id);
        ds_str_free(&prt->types[i].data_dir);
    }

    free(prt->types);
    prt->types = NULL;
}

static void ds_prt_clear_particles(DsPrt *prt, size_t count) {
    if (!prt || !prt->particles) return;

    for (size_t i = 0; i < count; ++i) {
        ds_str_free(&prt->particles[i].type_id);

        memset(&prt->particles[i], 0, sizeof(prt->particles[i]));
    }

    free(prt->particles);
    prt->particles = NULL;
}

// --- Internal helpers (SHARED) ---
void ds_prt_free(DsPrt *prt) {
    if (!prt) return;

    ds_prt_clear_types(prt, prt->n_types);
    ds_prt_clear_particles(prt, prt->n_particles);

    prt->n_types = 0;
    prt->n_particles = 0;
}

void ds_prt_free_subset(DsPrt *prt, size_t types_count,
                             size_t particles_count) {
    if (!prt) return;

    ds_prt_clear_types(prt, types_count);
    ds_prt_clear_particles(prt, particles_count);

    prt->n_types = 0;
    prt->n_particles = 0;
}
