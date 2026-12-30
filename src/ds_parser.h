#ifndef DS_PARSER_H
#define DS_PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ds_cfg.h"
#include "ds_ddscat.h"
#include "ds_prt.h"
#include "ds_str.h"



/* ==========================================================================
 * Type-specific parser signatures 
 * ========================================================================== */
#define DS_CFG_MAGIC 0x43464778  // CFGx
#define DS_PRT_MAGIC 0x50525478  // PRTx
#define DS_PAR_MAGIC 0x50415278  // PARx
#define DS_FML_MAGIC 0x464D4C78  // FMLx


/* ==========================================================================
 * Parser types 
 * ========================================================================== */
#define DS_PARSER_TYPE_LIST \
    X(CFG, "CFG parser type")    \
    X(PRT, "PRT parser type")    \
    X(PAR, "PAR parser type")    \
    X(FML, "FML parser type")

typedef enum {
#define X(name, str) DS_PARSER_##name,
    DS_PARSER_TYPE_LIST
#undef X
    DS_PARSER_TYPE_COUNT
} DsParserType;



/* ==========================================================================
 * Parser status codes 
 * ========================================================================== */
typedef enum {
    DS_PARSER_OK = 0,
    DS_PARSER_EOF,
    DS_PARSER_ERR_INVALID_ARG,
    DS_PARSER_ERR_CONTEXT,
    DS_PARSER_ERR_FILE,
    DS_PARSER_ERR_FORMAT,
    DS_PARSER_ERR_MEMORY,
    DS_PARSER_ERR_OVERFLOW,
    DS_PARSER_ERR_RANGE,
    DS_PARSER_ERR_STREAM,
    DS_PARSER_ERR_SYNTAX,
    DS_PARSER_ERR_TYPE,
    DS_PARSER_ERR_UNDERFLOW,
    DS_PARSER_ERR_UNKNOWN_KEY,
    DS_PARSER_ERR_UNKNOWN,
    DS_PARSER_STATUS_COUNT
} DsParserStatus;



/* ==========================================================================
 * Type-specific parser states 
 * ========================================================================== */
typedef enum {
    DS_PRT_STATE_INITIAL = 0,
    DS_PRT_STATE_WAIT_SECTION,
    DS_PRT_STATE_PARSE_TYPES_META,
    DS_PRT_STATE_PARSE_TYPES_DEF,
    DS_PRT_STATE_PARSE_PARTICLES_META,
    DS_PRT_STATE_PARSE_PARTICLES_DEF,
    DS_PRT_STATE_ERROR
} DsParserPrtState;

typedef enum {
    DS_PAR_STATE_INITIAL = 0,
    DS_PAR_STATE_PARSE_COMPONENTS,
    DS_PAR_STATE_PARSE_SCAT_PLANES,
    DS_PAR_STATE_PARSE_ORIENTATIONS,
    DS_PAR_STATE_PARSE_WAVELENGTHS,
    DS_PAR_STATE_PARSE_RADII
} DsParserParState;

typedef enum {
    DS_FML_STATE_INITIAL = 0,
    DS_FML_STATE_FIND_HEADER,
    DS_FML_STATE_ALLOC_FMATS,
    DS_FML_STATE_ALLOC_SCAT_PLANE,
    DS_FML_STATE_READ_VALUES,
    DS_FML_STATE_DONE
} DsParserFmlState;



/* ==========================================================================
 * Type-specific parser contexts 
 * ========================================================================== */
typedef struct {
    uint32_t magic;
    DsConfig *cfg;
} DsParserCfgContext;

typedef struct {
    uint32_t magic;
    DsPrt *prt;
    DsParserPrtState state;
    size_t types_allocated;
    size_t particles_allocated;
    bool particles_parsed;
    bool types_parsed;
} DsParserPrtContext;

typedef struct {
    uint32_t magic;
    DsDdscatParams *par;
    DsParserParState state;
    DsDdscatSamplingParams beta_params;
    DsDdscatSamplingParams theta_params;
    DsDdscatSamplingParams phi_params;
    DsDdscatSamplingParams radius_params;
    DsDdscatSamplingParams wavelength_params;
    size_t angles_parsed;
    size_t components_allocated;
    size_t scat_planes_parsed;
    bool cmdfrm_found;
    bool iorth_found;
    bool nambient_found;
} DsParserParContext;

typedef struct {
    uint32_t magic;
    DsDdscatFml *fml;
    DsDdscatParams *par;
    DsParserFmlState state;
    size_t current_plane;
    size_t current_theta;
    bool data_header_found;
} DsParserFmlContext;



/* ==========================================================================
 * Parser 
 * ========================================================================== */
typedef struct {
    FILE *stream;
    void *context;
    DsStr current_line;
    int line_number;
    DsParserStatus status;
    DsParserType type;
    bool eof;
    char error_message[256];
} DsParser;



/* ==========================================================================
 * API
 * ========================================================================== */

/* --------------------------------------------------------------------------
 * Lifecycle management
 * -------------------------------------------------------------------------- */
DsParser *ds_parser_create(DsParserType type);
bool ds_parser_init(DsParser *parser, const char *file_path,
                         void *ctx);
void ds_parser_destroy(DsParser **parser);

/* --------------------------------------------------------------------------
 * Core operation
 * -------------------------------------------------------------------------- */
bool ds_parser_next_line(DsParser *parser);
bool ds_parser_parse_line(DsParser *parser);

/* --------------------------------------------------------------------------
 * Validation / finalization
 * -------------------------------------------------------------------------- */
bool ds_parser_check_final_state_prt(DsParser *parser,
                                          const char *file_path, void *ctx);

bool ds_parser_check_final_state_par(DsParser *parser,
                                          const char *file_path, void *ctx);

bool ds_parser_check_final_state_fml(DsParser *parser,
                                          const char *file_path, void *ctx);

/* --------------------------------------------------------------------------
 * Utilities
 * -------------------------------------------------------------------------- */
const char *ds_parser_type_repr(DsParserType type);

/* DS_PARSER_SET_ERROR(parser, status, fmt, args...): the format string is the first variadic
 * argument (ISO C, no GNU ##__VA_ARGS__). */
#define DS_PARSER_SET_ERROR(parser, sts, ...)                                  \
    do {                                                                   \
        (parser)->status = (sts);                                          \
        snprintf((parser)->error_message, sizeof((parser)->error_message), \
                 __VA_ARGS__);                                             \
    } while (0)

#endif  // DS_PARSER_H
