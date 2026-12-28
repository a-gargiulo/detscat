/**
 * @file ds_base.h
 * @brief Base definitions shared by all DetScat sources
 *
 * @details
 * Lowest-level internal header of DetScat. It holds only what many files need
 * and what does not depend on anything else in the project.
 *
 * Rules for this header:
 * - It includes no other `ds_*` header, so it can never take part in an
 *   include cycle.
 * - It is internal: it lives in `src/` and is never included from the public
 *   `detscat.h`.
 * - It holds no physics or domain content. Physical constants and unit
 *   conversions belong in ds_const.h; types belong in their own headers.
 * - Every file that uses a definition from this header includes it directly
 *   (include what you use); other headers do not forward it.
 *
 * @par Platform requirement
 * DetScat requires a 64-bit platform: `size_t` and pointers must be at least
 * 8 bytes, so that grid sizes and indices (for example 3 × N_x × N_y field
 * components) cannot overflow. The requirement is enforced at compile time by
 * the static assertions in this header. One failing file stops the whole
 * build, and every file in a build shares the same target, so it is enough
 * that one always-compiled library source includes this header; `ds_core.c`
 * does so for this reason. With CMake, `CMakeLists.txt` performs the same
 * check at configure time and reports it earlier. Users of the library are
 * protected without a check in `detscat.h`: the public API exposes no
 * platform-dependent types, and a linker does not mix 32-bit and 64-bit
 * objects.
 *
 * @see docs/notes/C_CODE_PLAN.md, platform policy.
 */
#ifndef DS_BASE_H
#define DS_BASE_H

#include <stddef.h>

/* Platform requirement: 64-bit (see "Platform requirement" above). */
_Static_assert(sizeof(size_t) >= 8, "detscat requires a 64-bit platform");
_Static_assert(sizeof(void *) >= 8, "detscat requires a 64-bit platform");

/**
 * @brief The constant π, as a `double` literal.
 *
 * Use it instead of `M_PI`, which is not part of ISO C and is hidden under
 * strict `-std=c11` unless feature macros such as `_GNU_SOURCE` are defined.
 * The value is the same as glibc's `M_PI` (enough digits to round correctly
 * to the nearest `double`).
 *
 * Units: dimensionless (radians per half turn).
 */
#define DS_PI 3.14159265358979323846

/**
 * @brief Let the compiler check the arguments of a printf-like function.
 *
 * Put it after the declaration: `fmt_idx` is the position of the format string,
 * `arg_idx` that of the first value (both counted from 1). GCC and Clang then warn
 * about missing values and wrong types, as for `printf`. No effect elsewhere.
 */
#if defined(__GNUC__)
#define DS_PRINTF_FORMAT(fmt_idx, arg_idx) \
    __attribute__((format(printf, fmt_idx, arg_idx)))
#else
#define DS_PRINTF_FORMAT(fmt_idx, arg_idx)
#endif

#endif  // DS_BASE_H
