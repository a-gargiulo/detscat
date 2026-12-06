#ifndef DS_BASE_H
#define DS_BASE_H

#include <stddef.h>

/* Platform requirement: 64-bit (see docs/notes/C_CODE_PLAN.md, platform policy). */
_Static_assert(sizeof(size_t) >= 8, "detscat requires a 64-bit platform");
_Static_assert(sizeof(void *) >= 8, "detscat requires a 64-bit platform");

/* M_PI is not ISO C; same value as glibc's M_PI. */
#define DS_PI 3.14159265358979323846

#endif  // DS_BASE_H
