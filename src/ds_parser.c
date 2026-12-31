/* ds_parser.c
 *
 * FUNCTIONS NAVIGATION:
 * ---------------------
 *
 * Internal helpers (PRIVATE)
 * --------------------------
 *
 *    // CFG
 *    - ds_parser_parse_bool_cfg
 *    - ds_parser_parse_double_cfg
 *    - ds_parser_parse_int_cfg
 *    - ds_parser_parse_vec3_cfg
 *    - ds_parser_parse_cplx_cfg
 *    - ds_parser_parse_str_cfg
 *    - ds_parser_split_key_value_cfg
 *    - ds_parser_handle_key_cfg
 *    - ds_parser_parse_line_cfg
 *
 *    // PRT
 *    - ds_parser_parse_double_prt
 *    - ds_parser_parse_type_prt
 *    - ds_parser_parse_particle_prt
 *    - ds_parser_wait_prt
 *    - ds_parser_types_meta_prt
 *    - ds_parser_types_def_prt
 *    - ds_parser_particles_meta_prt
 *    - ds_parser_particles_prt
 *    - ds_parser_parse_line_prt
 *
 *    // PAR
 *    - ds_parser_parse_component_par
 *    - ds_parser_get_params_by_name_par
 *    - ds_parser_parse_sampling_params_par
 *    - ds_parser_initial_par
 *    - ds_parser_parse_components_par
 *    - ds_parser_parse_orientations_par
 *    - ds_parser_parse_wavelengths_par
 *    - ds_parser_parse_radii_par
 *    - ds_parser_parse_scat_planes_par
 *    - ds_parser_parse_line_par
 *
 *    // FML
 *    - ds_parser_initial_fml
 *    - ds_parser_find_header_fml
 *    - ds_parser_alloc_fmats_fml
 *    - ds_parser_alloc_scat_plane_fml
 *    - ds_parser_read_values_fml
 *    - ds_parser_next_scat_plane_fml
 *    - ds_parser_check_final_state_fml
 *    - ds_parser_parse_line_fml
 *
 *
 * Internal helpers (SHARED)
 * --------------------------
 *
 *    - ds_parser_create
 *    - ds_parser_destroy
 *    - ds_parser_init
 *    - ds_parser_next_line
 *    - ds_parser_parse_line
 *    - ds_parser_check_final_state_prt
 *    - ds_parser_check_final_state_par
 *    - ds_parser_type_repr
 *
 */
#include "ds_parser.h"

#include "ds_base.h"

#include "ds_cfg.h"
#include "ds_ddscat.h"
#include "ds_limits.h"
#include "ds_math.h"
#include "ds_prt.h"
#include "ds_str.h"
#include "ds_const.h"

#include <assert.h>
#include <complex.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// --- Expected parser context signatures  ---
static const uint32_t expected_magic[] = {[DS_PARSER_CFG] = DS_CFG_MAGIC,
                                          [DS_PARSER_PRT] = DS_PRT_MAGIC,
                                          [DS_PARSER_PAR] = DS_PAR_MAGIC,
                                          [DS_PARSER_FML] = DS_FML_MAGIC};

// --- Internal helpers (PRIVATE) ---
//------------------------------------------------------------------------------
// CFG Parser
//------------------------------------------------------------------------------
static bool ds_parser_parse_bool_cfg(const char *value, bool *out,
                                          DsParser *parser,
                                          const char *key) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);
        return false;
    }

    if (ds_str_raw_strcasecmp(value, "true") == 0) {
        *out = true;
    } else if (ds_str_raw_strcasecmp(value, "false") == 0) {
        *out = false;
    } else {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Invalid format for '%s' at line %d: expected a boolean", key,
            parser->line_number);
        return false;
    }

    return true;
}

static bool ds_parser_parse_double_cfg(const char *value, double *out,
                                            DsParser *parser,
                                            const char *key) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);
        return false;
    }

    errno = 0;
    char *endptr = NULL;
    double val = strtod(value, &endptr);

    if (errno == ERANGE) {
        if (val == HUGE_VAL || val == -HUGE_VAL) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_OVERFLOW,
                             "Overflow parsing '%s' at line %d", key,
                             parser->line_number);
            return false;
        } else {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_UNDERFLOW,
                             "Underflow parsing '%s' at line %d", key,
                             parser->line_number);
            return false;
        }
    }

    if (endptr == value || *endptr != '\0') {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Invalid format for '%s' at line %d: expected a double", key,
            parser->line_number);
        return false;
    }

    *out = val;

    return true;
}

static bool ds_parser_parse_int_cfg(const char *value, int *out,
                                         DsParser *parser,
                                         const char *key) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);

        return false;
    }

    errno = 0;
    char *endptr = NULL;
    long val = strtol(value, &endptr, 10);

    if ((val == LONG_MAX || val == LONG_MIN) && errno == ERANGE) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_RANGE,
                         "Overflow/underflow parsing '%s' at line %d", key,
                         parser->line_number);
        return false;
    }

    if (endptr == value || *endptr != '\0') {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Invalid format for '%s' at line %d: expected an integer", key,
            parser->line_number);
        return false;
    }

    // safety check for casting long to int
    if (val < INT_MIN || val > INT_MAX) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_RANGE,
                         "Integer value out of range for '%s' at line %d", key,
                         parser->line_number);
        return false;
    }

    *out = (int)val;

    return true;
}

static bool ds_parser_parse_vec3_cfg(const char *value, DsVec3 *out,
                                          DsParser *parser,
                                          const char *key) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);

        return false;
    }

    int matched =
        sscanf(value, "[ %lf , %lf , %lf ]", &out->x, &out->y, &out->z);
    if (matched != 3) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid format for '%s' at line %d: expectec vec3",
                         key, parser->line_number);
        return false;
    }

    return true;
}

static bool ds_parser_parse_cplx_cfg(const char *value,
                                          double complex *out,
                                          DsParser *parser,
                                          const char *key) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);

        return false;
    }

    double re, im;
    int matched = sscanf(value, " [ %lf , %lf ] ", &re, &im);
    if (matched != 2) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Invalid format for '%s' at line %d: expected a complex number",
            key, parser->line_number);
        return false;
    }

    *out = CMPLX(re, im);

    return true;
}

static bool ds_parser_parse_str_cfg(const char *value, DsStr *out,
                                         DsParser *parser, const char *key,
                                         size_t maxlen) {
    assert(parser && out);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);

        return false;
    }

    if (strlen(value) >= maxlen) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Path too long for '%s' at line %d (max %zu chars)",
                         key, parser->line_number, DS_CFG_PATH_MAX - 1);
        return false;
    }

    if (!ds_str_set(out, value)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Could not assign string for '%s' at line %d", key,
                         parser->line_number);
        return false;
    }

    return true;
}

static bool ds_parser_split_key_value_cfg(char *line, char **key,
                                               char **value) {
    assert(key && value);

    if (!line || !*line) return false;

    char *equals = strchr(line, '=');
    if (!equals) return false;

    *equals = '\0';

    *key = ds_str_raw_trim(line);
    *value = ds_str_raw_trim(equals + 1);

    if (!**key || !**value) {
        *key = NULL;
        *value = NULL;
        return false;
    }

    return true;
}

static bool ds_parser_handle_key_cfg(const char *key, const char *value,
                                          DsConfig *cfg,
                                          DsParser *parser) {
    assert(parser && cfg);

    if (!value || !*value || !key || !*key) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty key/value provided at line %d",
                         parser->line_number);
        return false;
    }

    if (strcmp(key, "e01_coefficient") == 0) {
        return ds_parser_parse_cplx_cfg(value, &cfg->e01_coeff, parser,
                                             key);
    } else if (strcmp(key, "e02_coefficient") == 0) {
        return ds_parser_parse_cplx_cfg(value, &cfg->e02_coeff, parser,
                                             key);
    } else if (strcmp(key, "light_source_direction") == 0) {
        return ds_parser_parse_vec3_cfg(
            value, &cfg->light_source_direction, parser, key);
    } else if (strcmp(key, "wavelength_nm") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->wavelength_nm,
                                               parser, key);
    } else if (strcmp(key, "pulse_energy_mj") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->pulse_energy_mj,
                                               parser, key);
    } else if (strcmp(key, "pulse_width_ns") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->pulse_width_ns,
                                               parser, key);
    } else if (strcmp(key, "beam_diameter_mm") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->beam_diameter_mm,
                                               parser, key);
    } else if (strcmp(key, "particles_definition_file") == 0) {
        return ds_parser_parse_str_cfg(value, &cfg->particles_file_path,
                                            parser, key, DS_CFG_PATH_MAX);
    } else if (strcmp(key, "camera_center_position_m") == 0) {
        return ds_parser_parse_vec3_cfg(
            value, &cfg->camera_center_position_m, parser, key);
    } else if (strcmp(key, "camera_direction") == 0) {
        return ds_parser_parse_vec3_cfg(value, &cfg->camera_direction,
                                             parser, key);
    } else if (strcmp(key, "camera_up") == 0) {
        return ds_parser_parse_vec3_cfg(value, &cfg->camera_up, parser, key);
    } else if (strcmp(key, "sensor_width_mm") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->sensor_width_mm,
                                               parser, key);
    } else if (strcmp(key, "sensor_height_mm") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->sensor_height_mm,
                                               parser, key);
    } else if (strcmp(key, "focal_length_mm") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->focal_length_mm,
                                               parser, key);
    } else if (strcmp(key, "focus_distance_m") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->focus_distance_m,
                                               parser, key);
    } else if (strcmp(key, "f_number") == 0) {
        return ds_parser_parse_double_cfg(value, &cfg->f_number,
                                               parser, key);
    } else if (strcmp(key, "sensor_resolution_x_px") == 0) {
        return ds_parser_parse_int_cfg(value, &cfg->sensor_resolution_x_px,
                                            parser, key);
    } else if (strcmp(key, "sensor_resolution_y_px") == 0) {
        return ds_parser_parse_int_cfg(value, &cfg->sensor_resolution_y_px,
                                            parser, key);
    } else if (strcmp(key, "aperture_grid_size") == 0) {
        return ds_parser_parse_int_cfg(value, &cfg->aperture_grid_size,
                                            parser, key);
    } else if (strcmp(key, "fft_grid_size") == 0) {
        return ds_parser_parse_int_cfg(value, &cfg->fft_grid_size, parser,
                                            key);
    } else if (strcmp(key, "write_fields") == 0) {
        return ds_parser_parse_bool_cfg(value, &cfg->write_fields, parser,
                                             key);
    } else {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_UNKNOWN_KEY,
                         "Unknown key '%s' at line %d", key,
                         parser->line_number);
        return false;
    }
}

static bool ds_parser_parse_line_cfg(DsParserCfgContext *ctx,
                                          DsParser *parser) {
    assert(parser && ctx);

    char *trimmed = ds_str_raw_trim(parser->current_line.data);
    if (trimmed[0] == '\0' || trimmed[0] == '#') return true;

    char *key = NULL, *value = NULL;
    if (!ds_parser_split_key_value_cfg(trimmed, &key, &value)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_SYNTAX,
                         "Could not obtain key-value pair at line %d",
                         parser->line_number);
        return false;
    }

    if (!ds_parser_handle_key_cfg(key, value, ctx->cfg, parser))
        return false;

    return true;
}

//------------------------------------------------------------------------------
// PRT Parser
//------------------------------------------------------------------------------
static bool ds_parser_parse_double_prt(const char *str, double *out,
                                            DsParser *parser) {
    assert(parser && out);

    if (!str || !*str) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid or empty value string provided at line %d",
                         parser->line_number);
        return false;
    }

    char *endptr;
    errno = 0;
    double val = strtod(str, &endptr);

    if (errno == ERANGE) {
        if (val == HUGE_VAL || val == -HUGE_VAL) {
            DS_PARSER_SET_ERROR(
                parser, DS_PARSER_ERR_OVERFLOW,
                "Numeric value at line %d is out of range (overflow)",
                parser->line_number);
            return false;
        } else {
            DS_PARSER_SET_ERROR(
                parser, DS_PARSER_ERR_UNDERFLOW,
                "Numeric value at line %d is too small (underflow)",
                parser->line_number);
            return false;
        }
    }

    if (endptr == str || *endptr != '\0') {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid format at line %d: expected a double",
                         parser->line_number);
        return false;
    }

    *out = val;

    return true;
}

static bool ds_parser_parse_type_prt(const char *line,
                                          DsPrtType *type,
                                          DsParser *parser) {
    assert(parser && type);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Expected a particle type definition at line %d "
                         "(empty or null input)",
                         parser->line_number);
        return false;
    }

    char *copy = ds_str_raw_strdup(line);
    if (!copy) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate temporary memory for buffer copy at line %d",
            parser->line_number);
        return false;
    }

    char *token1 = strtok(copy, " \t");
    char *token2 = strtok(NULL, " \t");
    char *token3 = strtok(NULL, " \t");

    if (!token1 || !token2 || token3) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_SYNTAX,
                         "Invalid particle type definition at line %d",
                         parser->line_number);
        goto error_cleanup;
    }

    if (strlen(token1) >= DS_PRT_TYPEID_MAX ||
        strlen(token2) >= DS_PRT_PATH_MAX) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_RANGE,
                         "Particle type ID or data path too long at line %d",
                         parser->line_number);
        goto error_cleanup;
    }

    if (!ds_str_set(&type->type_id, token1) ||
        !ds_str_set(&type->data_dir, token2)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not set particle type data at line %d",
                         parser->line_number);
        goto error_cleanup;
    }
    ds_str_raw_normpath(type->data_dir.data);

    free(copy);
    return true;

error_cleanup:
    free(copy);
    return false;
}

static bool ds_parser_parse_particle_prt(const char *line,
                                              DsPrtParticle *particle,
                                              DsParser *parser) {
    assert(parser && particle);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Expected a particle definition at line %d (empty or null input)",
            parser->line_number);
        return false;
    }

    char *copy = ds_str_raw_strdup(line);
    if (!copy) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Could not allocate temporary memory for buffer copy at line %d",
            parser->line_number);
        return false;
    }

    double a1[3];
    double a2[3];
    double xyz[3];

    // type id
    char *tok = strtok(copy, " \t");

    if (!tok) {
        free(copy);
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_SYNTAX,
                         "Invalid particle definition at line %d",
                         parser->line_number);
        return false;
    }

    if (strlen(tok) >= DS_PRT_TYPEID_MAX) {
        free(copy);
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Particle type ID too long at line %d",
                         parser->line_number);
        return false;
    }

    char *type_id = ds_str_raw_strdup(tok);


    // wavelength
    tok = strtok(NULL, " \t");
    if (!tok) goto error_cleanup;
    if (!ds_parser_parse_double_prt(tok, &particle->wavelength_nm, parser))
        goto error_cleanup;

    // eff_raidus
    tok = strtok(NULL, " \t");
    if (!tok) goto error_cleanup;
    if (!ds_parser_parse_double_prt(tok, &particle->eff_radius_um, parser))
        goto error_cleanup;

    // a1
    for (size_t i = 0; i < 3; ++i) {
        tok = strtok(NULL, " \t");
        if (!tok) goto error_cleanup;
        if (!ds_parser_parse_double_prt(tok, &a1[i], parser))
            goto error_cleanup;
    }

    // a2
    for (size_t i = 0; i < 3; ++i) {
        tok = strtok(NULL, " \t");
        if (!tok) goto error_cleanup;
        if (!ds_parser_parse_double_prt(tok, &a2[i], parser))
            goto error_cleanup;
    }

    // position - xyz
    for (size_t i = 0; i < 3; ++i) {
        tok = strtok(NULL, " \t");
        if (!tok) goto error_cleanup;
        if (!ds_parser_parse_double_prt(tok, &xyz[i], parser))
            goto error_cleanup;
    }

    tok = strtok(NULL, " \t");
    if (tok) goto error_cleanup;

    if (!ds_str_set(&particle->type_id, type_id)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not set particle type ID at line %d",
                         parser->line_number);
        goto error_cleanup;
    }

    particle->orientation.a1.x = a1[0];
    particle->orientation.a1.y = a1[1];
    particle->orientation.a1.z = a1[2];

    particle->orientation.a2.x = a2[0];
    particle->orientation.a2.y = a2[1];
    particle->orientation.a2.z = a2[2];

    // scale => um to m
    particle->position.x = xyz[0] * DS_CONST_UM2M;
    particle->position.y = xyz[1] * DS_CONST_UM2M;
    particle->position.z = xyz[2] * DS_CONST_UM2M;

    free(copy);
    free(type_id);
    return true;

error_cleanup:
    DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_SYNTAX,
                     "Invalid particle definition at line %d",
                     parser->line_number);
    free(copy);
    free(type_id);
    return false;
}

static bool ds_parser_wait_prt(const char *line,
                                    DsParserPrtContext *ctx,
                                    DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (strcmp(line, "$(StartTypes)") == 0) {
        if (ctx->types_parsed) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Duplicate $(StartTypes) at line %d",
                             parser->line_number);
            ctx->state = DS_PRT_STATE_ERROR;
            return false;
        }
        ctx->state = DS_PRT_STATE_PARSE_TYPES_META;
        return true;
    } else if (strcmp(line, "$(StartParticles)") == 0) {
        if (ctx->particles_parsed) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Duplicate $(StartParticles) at line %d",
                             parser->line_number);
            ctx->state = DS_PRT_STATE_ERROR;
            return false;
        }
        ctx->state = DS_PRT_STATE_PARSE_PARTICLES_META;
        return true;
    }
    return true;
}

static bool ds_parser_types_meta_prt(const char *line,
                                          DsParserPrtContext *ctx,
                                          DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (sscanf(line, " %zu ", &ctx->prt->n_types) != 1 ||
        ctx->prt->n_types == 0) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_SYNTAX,
            "Invalid or missing number of particle types at line %d",
            parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    ctx->prt->types = calloc(ctx->prt->n_types, sizeof(*(ctx->prt->types)));
    if (!ctx->prt->types) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for particle types");
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    ctx->state = DS_PRT_STATE_PARSE_TYPES_DEF;
    return true;
}

static bool ds_parser_types_def_prt(const char *line,
                                         DsParserPrtContext *ctx,
                                         DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (strcmp(line, "$(StartParticles)") == 0) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Missing $(EndTypes) before $(StartParticles) at line %d",
            parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (strcmp(line, "$(EndTypes)") == 0) {
        if (ctx->types_allocated != ctx->prt->n_types) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Expected %zu particle type definitions, got %zu",
                             ctx->prt->n_types, ctx->types_allocated);
            ctx->state = DS_PRT_STATE_ERROR;
            return false;
        }
        ctx->types_parsed = true;
        ctx->state = DS_PRT_STATE_WAIT_SECTION;
        return true;
    }

    if (ctx->types_allocated >= ctx->prt->n_types) {
        parser->status = DS_PARSER_ERR_FORMAT;
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Too many particle type definitions. Stopped at line %d",
            parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (!ds_str_init(&ctx->prt->types[ctx->types_allocated].type_id) ||
        !ds_str_init(&ctx->prt->types[ctx->types_allocated].data_dir) ||
        !ds_str_reserve(&ctx->prt->types[ctx->types_allocated].type_id,
                             DS_PRT_TYPEID_INIT) ||
        !ds_str_reserve(&ctx->prt->types[ctx->types_allocated].data_dir,
                             DS_PRT_PATH_INIT)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for particle type ID or "
                         "data path at line %d",
                         parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (!ds_parser_parse_type_prt(
            line, &ctx->prt->types[ctx->types_allocated], parser)) {
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    ctx->types_allocated++;

    return true;
}

static bool ds_parser_particles_meta_prt(const char *line,
                                              DsParserPrtContext *ctx,
                                              DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (sscanf(line, "%zu", &ctx->prt->n_particles) != 1 ||
        ctx->prt->n_particles == 0) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid or missing number of particles at line %d",
                         parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }
    ctx->prt->particles =
        calloc(ctx->prt->n_particles, sizeof(*(ctx->prt->particles)));
    if (!ctx->prt->particles) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for particles");
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }
    ctx->state = DS_PRT_STATE_PARSE_PARTICLES_DEF;
    return true;
}

static bool ds_parser_particles_prt(const char *line,
                                         DsParserPrtContext *ctx,
                                         DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (strcmp(line, "$(StartTypes)") == 0) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Missing $(EndParticles) before $(StartTypes) at line %d",
            parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (strcmp(line, "$(EndParticles)") == 0) {
        if (ctx->particles_allocated != ctx->prt->n_particles) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Expected %zu particles, got %zu",
                             ctx->prt->n_particles, ctx->particles_allocated);
            ctx->state = DS_PRT_STATE_ERROR;
            return false;
        }
        ctx->particles_parsed = true;
        ctx->state = DS_PRT_STATE_WAIT_SECTION;
        return true;
    }

    if (ctx->particles_allocated >= ctx->prt->n_particles) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Too many particles defined. Expected %zu, got %zu. "
                         "Stopped at line %d",
                         ctx->prt->n_particles, ctx->particles_allocated,
                         parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (!ds_str_init(
            &ctx->prt->particles[ctx->particles_allocated].type_id) ||
        !ds_str_reserve(
            &ctx->prt->particles[ctx->particles_allocated].type_id,
            DS_PRT_TYPEID_INIT)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for particle type ID "
                         "at line %d",
                         parser->line_number);
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    if (!ds_parser_parse_particle_prt(
            line, &ctx->prt->particles[ctx->particles_allocated], parser)) {
        ctx->state = DS_PRT_STATE_ERROR;
        return false;
    }

    ctx->particles_allocated++;
    return true;
}

static bool ds_parser_parse_line_prt(DsParserPrtContext *ctx,
                                          DsParser *parser) {
    assert(parser && ctx);

    char *trimmed = ds_str_raw_trim(parser->current_line.data);
    if (trimmed[0] == '\0' || trimmed[0] == '#') return true;

    switch (ctx->state) {
        case DS_PRT_STATE_INITIAL:
            ctx->state = DS_PRT_STATE_WAIT_SECTION;
            // fall through

        case DS_PRT_STATE_WAIT_SECTION:
            if (!ds_parser_wait_prt(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PRT_STATE_PARSE_TYPES_META:
            if (!ds_parser_types_meta_prt(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PRT_STATE_PARSE_TYPES_DEF:
            if (!ds_parser_types_def_prt(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PRT_STATE_PARSE_PARTICLES_META:
            if (!ds_parser_particles_meta_prt(trimmed, ctx, parser))
                goto error_cleanup;
            return true;
        case DS_PRT_STATE_PARSE_PARTICLES_DEF:
            if (!ds_parser_particles_prt(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PRT_STATE_ERROR:
            goto error_cleanup;

        default:
            return true;
    }

error_cleanup:
    ds_prt_free_subset(ctx->prt, ctx->types_allocated,
                            ctx->particles_allocated);
    return false;
}

//------------------------------------------------------------------------------
// PAR Parser
//------------------------------------------------------------------------------
static bool ds_parser_parse_component_par(const char *line, DsStr *component,
                                               DsParser *parser) {
    assert(parser && component);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    const char *start = strchr(line, '\'');
    if (!start) goto cleanup;
    start++;

    const char *end = strchr(start, '\'');
    if (!end) goto cleanup;

    size_t len = end - start;

    if (len >= DS_DDSCAT_PATH_MAX) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_RANGE,
                         "Component data path too long at line %d",
                         parser->line_number);
        return false;
    }

    char *path = malloc(len + 1);
    if (!path) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate temporary memory for data path at line %d",
            parser->line_number);
        return false;
    }
    memcpy(path, start, len);
    path[len] = '\0';

    if (!ds_str_set(component, path)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not set component data path at line %d",
                         parser->line_number);
        free(path);
        return false;
    }
    ds_str_raw_normpath(component->data);

    free(path);
    return true;

cleanup:
    DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                     "Invalid component data path at line %d",
                     parser->line_number);
    return false;
}



static DsDdscatSamplingParams *ds_parser_get_params_by_name_par(
    const char *name, DsParserParContext *ctx) 
{
    if (strcmp(name, "BETA") == 0) return &ctx->beta_params;
    if (strcmp(name, "THETA") == 0) return &ctx->theta_params;
    if (strcmp(name, "PHI") == 0) return &ctx->phi_params;
    if (strcmp(name, "RADIUS") == 0) return &ctx->radius_params;
    if (strcmp(name, "WAVELENGTH") == 0) return &ctx->wavelength_params;
    return NULL;
}

static bool ds_parser_parse_sampling_params_par(
    const char *line, const char *param_name, DsParserParContext *ctx,
    DsParser *parser, bool parse_method) {
    assert(parser && ctx && param_name);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }


    DsDdscatSamplingParams *params; 
    params = ds_parser_get_params_by_name_par(param_name, ctx);
    if (!params) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid parameter name '%s'", param_name);
        return false;
    }

    int match;
    if (parse_method) {
        match = sscanf(line, " %lf %lf %zu '%7[^']' ",
                       &params->min,
                       &params->max,
                       &params->n,
                       params->method);
    } else {
        match = sscanf(line, " %lf %lf %zu ",
                       &params->min,
                       &params->max,
                       &params->n);
    }

    if (match != (parse_method ? 4 : 3) || params->n == 0) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid format for %s at line %d",
                         param_name,
                         parser->line_number);
        return false;
    }

    return true;
}

static bool ds_parser_initial_par(const char *line,
                                       DsParserParContext *ctx,
                                       DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (strstr(line, "NCOMP")) {
        size_t n_components;
        if (sscanf(line, "%zu", &n_components) != 1 || n_components == 0) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid NCOMP format at line %d",
                             parser->line_number);
            return false;
        }

        ctx->par->n_components = n_components;
        ctx->par->components =
            calloc(n_components, sizeof(*ctx->par->components));
        if (!ctx->par->components) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                             "Could not allocate memory for components");
            return false;
        }

        ctx->state = DS_PAR_STATE_PARSE_COMPONENTS;
    } else if (strstr(line, "NPLANES")) {
        size_t n_scat_planes;
        if (sscanf(line, "%zu", &n_scat_planes) != 1 || n_scat_planes == 0) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid NPLANES format at line %d",
                             parser->line_number);
            return false;
        }

        ctx->par->n_scat_planes = n_scat_planes;
        ctx->par->scat_planes =
            calloc(n_scat_planes, sizeof(*ctx->par->scat_planes));
        if (!ctx->par->scat_planes) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                             "Could not allocate memory for scattering planes");
            return false;
        }

        ctx->state = DS_PAR_STATE_PARSE_SCAT_PLANES;
    } else if (strstr(line, "CMDFRM")) {
        char frame_type[8];
        if (sscanf(line, "'%7[^']", frame_type) != 1) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid CMDFRM format at line %d",
                             parser->line_number);
            return false;
        }

        /* Scattering angles must refer to the lab frame, Eq. (5) */
        if (strcmp(frame_type, "LFRAME") != 0) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "CMDFRM must be 'LFRAME', but got '%s' at line %d",
                             frame_type,
                             parser->line_number);
            return false;
        }

        ctx->cmdfrm_found = true;
    } else if (strstr(line, "IORTH")) {
        int iorth;
        if (sscanf(line, "%d", &iorth) != 1) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid IORTH format at line %d",
                             parser->line_number);
            return false;
        }

        /* 1 = only e01 computed: f_12 and f_22 would be missing */
        if (iorth != 2) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "IORTH must be 2, but got %d at line %d",
                             iorth,
                             parser->line_number);
            return false;
        }

        ctx->iorth_found = true;
    } else if (strstr(line, "NAMBIENT")) {
        double n;
        if (sscanf(line, "%lf", &n) != 1) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid NAMBIENT format at line %d",
                             parser->line_number);
            return false;
        }

        /* detscat's k = 2 pi / lambda has no refractive index of the surrounding gas */
        if (!(fabs(n - 1.0) < 1e-6)) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "NAMBIENT must be 1, but got %.10g at line %d",
                             n, parser->line_number);
            return false;
        }

        ctx->nambient_found = true;
    } else if (strstr(line, "NBETA")) {    
        if (!ds_parser_parse_sampling_params_par(
            line, "BETA", ctx, parser, false))
            return false;

        ctx->angles_parsed++;
        ctx->state = (ctx->angles_parsed == 3)
                        ? DS_PAR_STATE_PARSE_ORIENTATIONS
                        : DS_PAR_STATE_INITIAL;
    } else if (strstr(line, "NTHETA")) {
        if (!ds_parser_parse_sampling_params_par(
            line, "THETA", ctx, parser, false))
            return false;

        ctx->angles_parsed++;
        ctx->state = (ctx->angles_parsed == 3) 
                        ? DS_PAR_STATE_PARSE_ORIENTATIONS
                        : DS_PAR_STATE_INITIAL;
    } else if (strstr(line, "NPHI")) {
        if (!ds_parser_parse_sampling_params_par(
            line, "PHI", ctx, parser, false))
            return false;

        ctx->angles_parsed++;
        ctx->state = (ctx->angles_parsed == 3)
                        ? DS_PAR_STATE_PARSE_ORIENTATIONS
                        : DS_PAR_STATE_INITIAL;
    } else if (strstr(line, "Polarization state")) {
        double x_re, x_im, y_re, y_im, z_re, z_im;
        if (sscanf(line, "(%lf, %lf) (%lf, %lf) (%lf, %lf)",
                   &x_re, &x_im, &y_re, &y_im, &z_re, &z_im) != 6) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Invalid format for polarization state at line %d",
                             parser->line_number);
            return false;
        }
        ctx->par->e01 = (DsCVec3){CMPLX(x_re, x_im), CMPLX(y_re, y_im),
                                  CMPLX(z_re, z_im)};
        ctx->state = DS_PAR_STATE_INITIAL;
    } else if (strstr(line, "wavelengths")) {
        if (!ds_parser_parse_sampling_params_par(
            line, "WAVELENGTH", ctx, parser, true)) return false;
        ctx->state = DS_PAR_STATE_PARSE_WAVELENGTHS;
    } else if (strstr(line, "radii")) {
        if (!ds_parser_parse_sampling_params_par(
            line, "RADIUS", ctx, parser, true)) return false;
        ctx->state = DS_PAR_STATE_PARSE_RADII;
    }
    return true;
}

static bool ds_parser_parse_components_par(const char *line,
                                                DsParserParContext *ctx,
                                                DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (ctx->components_allocated >= ctx->par->n_components) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Too many components provided (expected %zu) at "
                         "line %d",
                         ctx->par->n_components, parser->line_number);
        return false;
    }

    if (!ds_str_init(&ctx->par->components[ctx->components_allocated]) ||
        !ds_str_reserve(&ctx->par->components[ctx->components_allocated],
                             DS_DDSCAT_PATH_INIT)) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate memory for component data path at line %d",
            parser->line_number);
        return false;
    }

    if (!ds_parser_parse_component_par(
            line, &ctx->par->components[ctx->components_allocated], parser)) {
        return false;
    }

    ctx->components_allocated++;
    if (ctx->components_allocated == ctx->par->n_components) {
        ctx->state = DS_PAR_STATE_INITIAL;
    }
    return true;
}


/* Number of intervals of a sampling grid with n values. A single value (n = 1) has no
 * step; its value is the first one, as in DDSCAT. Avoids (max - min)/0 = NaN. */
static double ds_parser_grid_intervals(size_t n) {
    return n > 1 ? (double)(n - 1) : 1.0;
}

static bool ds_parser_parse_orientations_par(const char *line,
                                                  DsParserParContext *ctx,
                                                  DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    ctx->par->n_orientations = ctx->beta_params.n *
                               ctx->theta_params.n *
                               ctx->phi_params.n;

    ctx->par->orientations = calloc(
        ctx->par->n_orientations, sizeof(*ctx->par->orientations));
    if (!ctx->par->orientations) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Failed to allocate memory for orientations at line %d",
            parser->line_number);
        return false;
    }

    double *beta = calloc(ctx->beta_params.n, sizeof(double));
    double *phi= calloc(ctx->phi_params.n, sizeof(double));
    double *theta= calloc(ctx->theta_params.n, sizeof(double));
    if (!beta || !phi || !theta) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate temporary memory for angles at line %d",
            parser->line_number);
        return false;
    }

    for (size_t i = 0; i < ctx->beta_params.n; i++) {
        double frac = (i + 0.5) / ctx->beta_params.n;
        beta[i] = ctx->beta_params.min +
                  frac * (ctx->beta_params.max - ctx->beta_params.min);
    }

    for (size_t i = 0; i < ctx->phi_params.n; i++) {
        double frac = (i + 0.5) / ctx->phi_params.n;
        phi[i] = ctx->phi_params.min +
                 frac * (ctx->phi_params.max - ctx->phi_params.min);
    }

    double cos_thetmi = cos(ctx->theta_params.min * DS_PI / 180.0);
    double cos_thetmx = cos(ctx->theta_params.max * DS_PI / 180.0);

    /* Theta is uniform in cos(theta), as in DDSCAT (orient.f90). */
    if (ctx->theta_params.n == 1) {
        // mean of both ends
        double cos_theta = (cos_thetmi + cos_thetmx) / 2.0;
        theta[0] = acos(cos_theta) * 180.0 / DS_PI;
    } else if (ctx->theta_params.n % 2 == 1) {
        // odd: n - 1 intervals, both ends included
        for (size_t i = 0; i < ctx->theta_params.n; i++) {
            double frac = (double)i / (ctx->theta_params.n - 1);
            double cos_theta = cos_thetmi + frac * (cos_thetmx - cos_thetmi);
            theta[i] = acos(cos_theta) * 180.0 / DS_PI;
        }
    } else {
        // even: midpoints of n intervals
        for (size_t i = 0; i < ctx->theta_params.n; i++) {
            double frac = (i + 0.5) / ctx->theta_params.n;
            double cos_theta = cos_thetmi + frac * (cos_thetmx - cos_thetmi);
            theta[i] = acos(cos_theta) * 180.0 / DS_PI;
        }
    }

    size_t c = 0;
    for (size_t i = 0; i < ctx->theta_params.n; ++i) {
        for (size_t j = 0; j < ctx->beta_params.n; ++j) {
            for (size_t k = 0; k < ctx->phi_params.n; ++k) {
                ctx->par->orientations[c].theta = theta[i];
                ctx->par->orientations[c].beta = beta[j];
                ctx->par->orientations[c].phi = phi[k];
                c++;
            }
        }
    }

    free(beta); free(theta); free(phi);

    ctx->state = DS_PAR_STATE_INITIAL;
    return true;
}

static bool ds_parser_parse_wavelengths_par(const char *line,
                                                 DsParserParContext *ctx,
                                                 DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }


    ctx->par->n_wavelengths = ctx->wavelength_params.n;

    ctx->par->wavelengths = calloc(ctx->par->n_wavelengths,
                                   sizeof(*ctx->par->wavelengths));
    if (!ctx->par->wavelengths) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate memory for wavelengths at line %d",
            parser->line_number);
        return false;
    }

    const char *method = ctx->wavelength_params.method;
    
    if (strcmp(method, "LIN") == 0) {
        double step = 
            (ctx->wavelength_params.max - ctx->wavelength_params.min) /
            ds_parser_grid_intervals(ctx->wavelength_params.n);
        for (size_t i = 0; i < ctx->wavelength_params.n; ++i) {
            ctx->par->wavelengths[i] = ctx->wavelength_params.min + i * step;
        }
    } else if (strcmp(method, "INV") == 0) {
        double inv_start = 1.0 / ctx->wavelength_params.min;
        double inv_end   = 1.0 / ctx->wavelength_params.max;
        double step = (inv_end - inv_start) / ds_parser_grid_intervals(ctx->wavelength_params.n);
        for (size_t i = 0; i < ctx->wavelength_params.n; ++i) {
            double inv_val = inv_start + i * step;
            ctx->par->wavelengths[i] = 1.0 / inv_val;
        }
    } else if (strcmp(method, "LOG") == 0) {
        double log_start = log10(ctx->wavelength_params.min);
        double log_end   = log10(ctx->wavelength_params.max);
        double step = (log_end - log_start) / ds_parser_grid_intervals(ctx->wavelength_params.n);
        for (size_t i = 0; i < ctx->wavelength_params.n; i++) {
            ctx->par->wavelengths[i] = pow(10.0, log_start + i * step);
        }
    } else {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_INVALID_ARG,
            "Invalid/unsupported sampling method '%s' provided on line %d",
            method, parser->line_number);
        return false;
    }
    if (ctx->par->n_wavelengths == 1) {
        ctx->par->wavelengths[0] = ctx->wavelength_params.min;
    }

    ctx->state = DS_PAR_STATE_INITIAL;
    return true;
}

static bool ds_parser_parse_radii_par(const char *line,
                                           DsParserParContext *ctx,
                                           DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }


    ctx->par->n_radii= ctx->radius_params.n;

    ctx->par->radii = calloc(ctx->par->n_radii, sizeof(*ctx->par->radii));
    if (!ctx->par->radii) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_MEMORY,
            "Could not allocate memory for radii at line %d",
            parser->line_number);
        return false;
    }

    const char *method = ctx->radius_params.method;
    if (strcmp(method, "LIN") == 0) {
        double step = 
            (ctx->radius_params.max - ctx->radius_params.min) /
            ds_parser_grid_intervals(ctx->radius_params.n);
        for (size_t i = 0; i < ctx->radius_params.n; ++i) {
            ctx->par->radii[i] = ctx->radius_params.min + i * step;
        }
    } else if (strcmp(method, "INV") == 0) {
        double inv_start = 1.0 / ctx->radius_params.min;
        double inv_end   = 1.0 / ctx->radius_params.max;
        double step = (inv_end - inv_start) / ds_parser_grid_intervals(ctx->radius_params.n);
        for (size_t i = 0; i < ctx->radius_params.n; ++i) {
            double inv_val = inv_start + i * step;
            ctx->par->radii[i] = 1.0 / inv_val;
        }
    } else if (strcmp(method, "LOG") == 0) {
        double log_start = log10(ctx->radius_params.min);
        double log_end   = log10(ctx->radius_params.max);
        double step = (log_end - log_start) / ds_parser_grid_intervals(ctx->radius_params.n);
        for (size_t i = 0; i < ctx->radius_params.n; i++) {
            ctx->par->radii[i] = pow(10.0, log_start + i * step);
        }
    } else {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_INVALID_ARG,
            "Invalid/unsupported sampling method '%s' provided on line %d",
            method, parser->line_number);
        return false;
    }

    if (ctx->par->n_radii == 1) {
        ctx->par->radii[0] = ctx->radius_params.min;
    }

    ctx->state = DS_PAR_STATE_INITIAL;
    return true;
}

static bool ds_parser_parse_scat_planes_par(const char *line,
                                             DsParserParContext *ctx,
                                             DsParser *parser) {
    assert(parser && ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    if (ctx->scat_planes_parsed >= ctx->par->n_scat_planes) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_FORMAT,
            "Too many scattering planes provided (expected %zu) at line %d",
            ctx->par->n_scat_planes, parser->line_number);
        return false;
    }

    if (sscanf(line, "%lf %lf %lf %lf",
               &ctx->par->scat_planes[ctx->scat_planes_parsed][0],
               &ctx->par->scat_planes[ctx->scat_planes_parsed][1],
               &ctx->par->scat_planes[ctx->scat_planes_parsed][2],
               &ctx->par->scat_planes[ctx->scat_planes_parsed][3]) != 4) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid format for scattering plane at line %d",
                         parser->line_number);
        return false;
    }

    ctx->scat_planes_parsed++;
    if (ctx->scat_planes_parsed == ctx->par->n_scat_planes) {
        ctx->state = DS_PAR_STATE_INITIAL;
    }
    return true;
}

static bool ds_parser_parse_line_par(DsParserParContext *ctx,
                                          DsParser *parser) {
    assert(parser && ctx);

    char *trimmed = ds_str_raw_trim(parser->current_line.data);

    switch (ctx->state) {
        case DS_PAR_STATE_INITIAL:
            if (!ds_parser_initial_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PAR_STATE_PARSE_COMPONENTS:
            if (!ds_parser_parse_components_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PAR_STATE_PARSE_SCAT_PLANES:
            if (!ds_parser_parse_scat_planes_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PAR_STATE_PARSE_ORIENTATIONS:
            if (!ds_parser_parse_orientations_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PAR_STATE_PARSE_WAVELENGTHS:
            if (!ds_parser_parse_wavelengths_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_PAR_STATE_PARSE_RADII:
            if (!ds_parser_parse_radii_par(trimmed, ctx, parser))
                goto error_cleanup;
            return true;
    }

error_cleanup:
    ds_ddscat_par_free_subset(ctx->par, ctx->components_allocated);
    return false;
}

//------------------------------------------------------------------------------
// FML Parser
//------------------------------------------------------------------------------
static bool ds_parser_initial_fml(DsParserFmlContext *ctx,
                                       DsParser *parser) {
    assert(parser && ctx);

    ctx->fml->n_fmats = ctx->par->n_scat_planes;
    if (ctx->fml->n_fmats == 0) {
        DS_PARSER_SET_ERROR(
            parser, DS_PARSER_ERR_RANGE,
            "Number of scattering planes must be larger than zero");
        return false;
    }

    ctx->fml->beta = NAN;
    ctx->fml->theta = NAN;
    ctx->fml->phi = NAN;

    ctx->state = DS_FML_STATE_FIND_HEADER;
    return true;
}

static bool ds_parser_find_header_fml(const char *line,
                                           DsParserFmlContext *ctx,
                                           DsParser *parser) {
    assert(ctx);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    sscanf(line, " BETA = %lf", &ctx->fml->beta);
    sscanf(line, " THETA = %lf", &ctx->fml->theta);
    sscanf(line, " PHI = %lf", &ctx->fml->phi);

    // Column header written by DDSCAT's writefml.f90 (format 9050):
    // " theta   phi  Re(f_11)   Im(f_11) ..."
    if (strncmp(line, "theta", 5) == 0 && strstr(line, "Re(f_11)")) {
        if (isnan(ctx->fml->beta) || isnan(ctx->fml->theta) || isnan(ctx->fml->phi)) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                                "Orientation angles BETA, THETA, or PHI are missing");
            return false;
        }
        ctx->data_header_found = true;
        ctx->state = DS_FML_STATE_ALLOC_FMATS;
    }
    return true;
}

static bool ds_parser_alloc_fmats_fml(DsParserFmlContext *ctx,
                                           DsParser *parser) {
    assert(ctx && parser);

    ctx->fml->fmats = calloc(ctx->fml->n_fmats, sizeof(*ctx->fml->fmats));
    if (!ctx->fml->fmats) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for fmats");
        return false;
    }

    ctx->fml->refcount = 1;
    ctx->current_plane = 0;
    ctx->current_theta = 0;
    ctx->state = DS_FML_STATE_ALLOC_SCAT_PLANE;
    return true;
}

static bool ds_parser_alloc_scat_plane_fml(DsParserFmlContext *ctx,
                                                DsParser *parser) {
    assert(ctx && parser);

    size_t i = ctx->current_plane;

    double range = ctx->par->scat_planes[i][2] - ctx->par->scat_planes[i][1];
    double step = ctx->par->scat_planes[i][3];

    if (step <= 0.0 || range < 0.0) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Invalid step/range for plane %zu", i + 1);
        return false;
    }

    // Round, do not truncate: range/step = 89.99999... must give 90 steps, not 89.
    double n_steps = round(range / step);
    if (fabs(range / step - n_steps) > 1e-9 * fmax(1.0, n_steps)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Plane %zu: theta range %g to %g is not a whole number "
                         "of steps %g",
                         i + 1, ctx->par->scat_planes[i][1],
                         ctx->par->scat_planes[i][2], step);
        return false;
    }
    // The table lookup brackets theta between two nodes (ds_math_bracket_value).
    if (n_steps < 1.0) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Plane %zu: at least two theta values are needed, "
                         "theta range is %g to %g",
                         i + 1, ctx->par->scat_planes[i][1],
                         ctx->par->scat_planes[i][2]);
        return false;
    }
    size_t n_theta = (size_t)n_steps + 1;

    ctx->fml->fmats[i].n_theta = n_theta;
    ctx->fml->fmats[i].phi = ctx->par->scat_planes[i][0];
    ctx->fml->fmats[i].theta = calloc(n_theta, sizeof(double));
    ctx->fml->fmats[i].f11 = calloc(n_theta, sizeof(double complex));
    ctx->fml->fmats[i].f12 = calloc(n_theta, sizeof(double complex));
    ctx->fml->fmats[i].f21 = calloc(n_theta, sizeof(double complex));
    ctx->fml->fmats[i].f22 = calloc(n_theta, sizeof(double complex));

    if (!ctx->fml->fmats[i].theta || !ctx->fml->fmats[i].f11 ||
        !ctx->fml->fmats[i].f12 || !ctx->fml->fmats[i].f21 ||
        !ctx->fml->fmats[i].f22) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Could not allocate memory for f-matrix of scattering "
                         "plane %zu",
                         i + 1);
        return false;
    }

    ctx->current_theta = 0;
    ctx->state = DS_FML_STATE_READ_VALUES;
    return true;
}

static bool ds_parser_next_scat_plane_fml(DsParserFmlContext *ctx) {
    assert(ctx);

    if (++ctx->current_plane < ctx->fml->n_fmats) {
        ctx->state = DS_FML_STATE_ALLOC_SCAT_PLANE;
    } else {
        ctx->state = DS_FML_STATE_DONE;
    }
    return true;
}

static bool ds_parser_read_values_fml(const char *line,
                                           DsParserFmlContext *ctx,
                                           DsParser *parser) {
    assert(ctx && parser);

    if (!line || !*line) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Empty or null input buffer at line %d",
                         parser->line_number);
        return false;
    }

    size_t i = ctx->current_plane;
    size_t j = ctx->current_theta;

    double theta, phi;
    double f11_re, f11_im, f21_re, f21_im, f12_re, f12_im, f22_re, f22_im;
    if (sscanf(line, "%lf %lf %lf %lf %lf %lf %lf %lf %lf %lf", &theta, &phi,
               &f11_re, &f11_im, &f21_re, &f21_im, &f12_re, &f12_im, &f22_re,
               &f22_im) != 10) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Could not parse line %d", parser->line_number);
        return false;
    }

    // Each row must be the one the .par file predicts: plane i, theta index j.
    // DDSCAT prints the angles with one decimal (writefml.f90, format 2F6.1),
    // so they can differ from the exact value by up to 0.05 deg.
    const double angle_tol = 0.05 + 1e-9;
    double theta_expected = ctx->par->scat_planes[i][1] +
                            (double)j * ctx->par->scat_planes[i][3];
    double phi_expected = ctx->fml->fmats[i].phi;
    if (fabs(theta - theta_expected) > angle_tol ||
        fabs(phi - phi_expected) > angle_tol) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Line %d: (theta, phi) = (%g, %g), expected (%g, %g) "
                         "from the .par file (plane %zu, row %zu)",
                         parser->line_number, theta, phi, theta_expected,
                         phi_expected, i + 1, j + 1);
        return false;
    }

    if (!isfinite(f11_re) || !isfinite(f11_im) || !isfinite(f21_re) ||
        !isfinite(f21_im) || !isfinite(f12_re) || !isfinite(f12_im) ||
        !isfinite(f22_re) || !isfinite(f22_im)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Line %d: non-finite amplitude", parser->line_number);
        return false;
    }

    // Store the exact angle, not the rounded one from the file.
    ctx->fml->fmats[i].theta[j] = theta_expected;
    ctx->fml->fmats[i].f11[j] = CMPLX(f11_re, f11_im);
    ctx->fml->fmats[i].f21[j] = CMPLX(f21_re, f21_im);
    ctx->fml->fmats[i].f12[j] = CMPLX(f12_re, f12_im);
    ctx->fml->fmats[i].f22[j] = CMPLX(f22_re, f22_im);

    // Plane full: move on now, so the next line is read as the next plane's
    // first row (it used to be consumed by a separate state and lost).
    if (++ctx->current_theta >= ctx->fml->fmats[i].n_theta) {
        ds_parser_next_scat_plane_fml(ctx);
    }

    return true;
}

static bool ds_parser_parse_line_fml(DsParserFmlContext *ctx,
                                          DsParser *parser) {
    assert(parser && ctx);

    char *trimmed = ds_str_raw_trim(parser->current_line.data);
    if (trimmed[0] == '\0') return true;

    switch (ctx->state) {
        case DS_FML_STATE_INITIAL:
            if (!ds_parser_initial_fml(ctx, parser)) goto error_cleanup;
            // fall through

        case DS_FML_STATE_FIND_HEADER:
            if (!ds_parser_find_header_fml(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_FML_STATE_ALLOC_FMATS:
            if (!ds_parser_alloc_fmats_fml(ctx, parser))
                goto error_cleanup;
            // fall through

        case DS_FML_STATE_ALLOC_SCAT_PLANE:
            if (!ds_parser_alloc_scat_plane_fml(ctx, parser))
                goto error_cleanup;
            // fall through

        case DS_FML_STATE_READ_VALUES:
            if (!ds_parser_read_values_fml(trimmed, ctx, parser))
                goto error_cleanup;
            return true;

        case DS_FML_STATE_DONE:
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Line %d: data after the last scattering plane "
                             "(%zu planes expected from the .par file)",
                             parser->line_number, ctx->fml->n_fmats);
            goto error_cleanup;
    }
    return false;  // should not reach

error_cleanup:
    // fmats is calloc'ed, so planes not reached yet hold NULL pointers: freeing
    // all n_fmats also frees a partly allocated or partly read plane.
    ds_ddscat_fml_free_subset(ctx->fml, ctx->fml->n_fmats);
    return false;
}

// --- Internal helpers (SHARED) ---
DsParser *ds_parser_create(DsParserType type) {
    DsParser *parser = calloc(1, sizeof(*parser));
    if (!parser) return NULL;

    if (!ds_str_init(&parser->current_line) ||
        !ds_str_reserve(&parser->current_line, DS_PARSER_LINE_INIT)) {
        ds_str_free(&parser->current_line);
        free(parser);
        return NULL;
    }

    assert(type >= 0 && type < DS_PARSER_TYPE_COUNT);
    parser->type = type;
    parser->status = DS_PARSER_OK;

    return parser;
}

void ds_parser_destroy(DsParser **parser) {
    if (!parser || !*parser) return;

    if ((*parser)->stream) {
        fclose((*parser)->stream);
    }

    ds_str_free(&(*parser)->current_line);

    free(*parser);
    *parser = NULL;
}

bool ds_parser_init(DsParser *parser, const char *file_path,
                         void *ctx) {
    assert(parser && ctx);

    if (!file_path || !*file_path) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid file path for parser initialization");
        return false;
    }

    errno = 0;
    parser->stream = fopen(file_path, "r");
    if (!parser->stream) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FILE,
                         "Could not open '%s': %s", file_path, strerror(errno));
        return false;
    }

    assert(parser->type >= 0 && parser->type < DS_PARSER_TYPE_COUNT);
    uint32_t expected = expected_magic[parser->type];
    uint32_t actual = ctx ? *(uint32_t *)ctx : 0;

    if (actual != expected) {
        fclose(parser->stream);
        parser->stream = NULL;
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Invalid context for %s",
                         ds_parser_type_repr(parser->type));
        return false;
    }
    parser->context = ctx;

    return true;
}

bool ds_parser_next_line(DsParser *parser) {
    assert(parser);

    if (!parser->stream) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_STREAM, "Invalid stream");
        return false;
    }

    if (!ds_str_is_valid(&parser->current_line)) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                         "Line buffer is invalid/uninitialized");
        return false;
    }

    if (parser->type < 0 || parser->type >= DS_PARSER_TYPE_COUNT) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_TYPE,
                         "Invalid parser type '%s'",
                         ds_parser_type_repr(parser->type));
        return false;
    }

    if (!parser->context ||
        expected_magic[parser->type] != *(uint32_t *)parser->context) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_CONTEXT,
                         "Invalid parser context for %s",
                         ds_parser_type_repr(parser->type));
        return false;
    }

    if (parser->eof) {
        parser->status = DS_PARSER_EOF;
        return false;
    }

    // reset buffer
    parser->current_line.length = 0;
    parser->current_line.data[0] = '\0';

    int ch;
    while ((ch = fgetc(parser->stream)) != EOF) {
        if (parser->current_line.length >= DS_PARSER_LINE_MAX) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_OVERFLOW,
                             "Line exceeds maximum allowed length (%zu bytes)",
                             DS_PARSER_LINE_MAX);
            return false;
        }

        if (!ds_str_append_char(&parser->current_line, (char)ch)) {
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_MEMORY,
                             "Failed to allocate memory for line buffer");
            return false;
        }

        if (ch == '\n') break;
    }

    if (ch == EOF) {
        if (parser->current_line.length == 0) {
            parser->eof = true;
            parser->status = DS_PARSER_EOF;
            return false;
        }
        parser->eof = true;
    }

    parser->line_number++;
    parser->status = DS_PARSER_OK;
    return true;
}

bool ds_parser_parse_line(DsParser *parser) {
    assert(parser);
    assert(parser->stream);
    assert(parser->context);
    STR_ASSERT_VALID(&parser->current_line);

    assert(parser->type >= 0 && parser->type < DS_PARSER_TYPE_COUNT);

    switch (parser->type) {
        case DS_PARSER_CFG: {
            assert(expected_magic[DS_PARSER_CFG] == *(uint32_t *)parser->context);
            DsParserCfgContext *ctx =
                (DsParserCfgContext *)(parser->context);
            return ds_parser_parse_line_cfg(ctx, parser);
        }

        case DS_PARSER_PRT: {
            assert(expected_magic[DS_PARSER_PRT] == *(uint32_t *)parser->context);
            DsParserPrtContext *ctx =
                (DsParserPrtContext *)(parser->context);
            return ds_parser_parse_line_prt(ctx, parser);
        }

        case DS_PARSER_PAR: {
            assert(expected_magic[DS_PARSER_PAR] == *(uint32_t *)parser->context);
            DsParserParContext *ctx =
                (DsParserParContext *)(parser->context);
            return ds_parser_parse_line_par(ctx, parser);
        }

        case DS_PARSER_FML: {
            assert(expected_magic[DS_PARSER_FML] == *(uint32_t *)parser->context);
            DsParserFmlContext *ctx =
                (DsParserFmlContext *)(parser->context);
            return ds_parser_parse_line_fml(ctx, parser);
        }

        default:
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_TYPE,
                             "Invalid parser type");
            return false;
    }
}

bool ds_parser_check_final_state_prt(DsParser *parser,
                                          const char *file_path, void *ctx) {
    assert(parser && ctx);
    (void)ctx;  /* only checked; the callback signature requires it */

    if (!file_path || !*file_path) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Function argument 'file_path' is invalid");
        return false;
    }

    assert(expected_magic[DS_PARSER_PRT] == *(uint32_t *)parser->context);
    DsParserPrtContext *ctxt =
        (DsParserPrtContext *)(parser->context);

    switch (ctxt->state) {
        case DS_PRT_STATE_PARSE_TYPES_DEF:
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Unexpected end of file: missing $(EndTypes)");
            break;

        case DS_PRT_STATE_PARSE_PARTICLES_DEF:
            DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                             "Unexpected end of file: missing $(EndParticles)");
            break;

        default: {
            const char *error_message;
            if (!ctxt->types_parsed || !ctxt->particles_parsed) {
                if (!ctxt->types_parsed && !ctxt->particles_parsed) {
                    error_message =
                        "Missing sections: $(StartTypes) and $(StartParticles)";
                } else if (!ctxt->types_parsed) {
                    error_message = "Missing section: $(StartTypes)";
                } else {
                    error_message = "Missing section: $(StartParticles)";
                }
                DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT, "%s",
                                 error_message);
                break;
            }
            return true;
        }
    }

    ds_prt_free_subset(ctxt->prt, ctxt->types_allocated,
                            ctxt->particles_allocated);
    return false;
}

bool ds_parser_check_final_state_par(DsParser *parser,
                                          const char *file_path, void *ctx) {
    assert(parser && ctx);
    (void)ctx;  /* only checked; the callback signature requires it */

    if (!file_path || !*file_path) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Function argument 'file_path' is invalid");
        return false;
    }

    assert(expected_magic[DS_PARSER_PAR] == *(uint32_t *)parser->context);
    DsParserParContext *ctxt =
        (DsParserParContext *)(parser->context);

    if (ctxt->components_allocated != ctxt->par->n_components) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Expected %zu components but got %zu",
                         ctxt->par->n_components, ctxt->components_allocated);
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    if (ctxt->scat_planes_parsed != ctxt->par->n_scat_planes) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Expected %zu scattering planes but got %zu",
                         ctxt->par->n_scat_planes, ctxt->scat_planes_parsed);
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    if (!ctxt->cmdfrm_found) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "No CMDFRM line found (must be 'LFRAME')");
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    if (!ctxt->iorth_found) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "No IORTH line found (must be 2)");
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    if (!ctxt->nambient_found) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "No NAMBIENT line found (must be 1)");
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    /* e01 = y' axis of the calculation frame. Exact comparison: the values come
     * straight from the file; without that line e01 is zero and fails too. */
    const DsCVec3 *e01 = &ctxt->par->e01;
    if (creal(e01->x) != 0.0 || cimag(e01->x) != 0.0 ||
        creal(e01->y) != 1.0 || cimag(e01->y) != 0.0 ||
        creal(e01->z) != 0.0 || cimag(e01->z) != 0.0) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Polarization state e01 must be (0, 1, 0), but got "
                         "(%g%+gi, %g%+gi, %g%+gi)",
                         creal(e01->x), cimag(e01->x),
                         creal(e01->y), cimag(e01->y),
                         creal(e01->z), cimag(e01->z));
        ds_ddscat_par_free_subset(ctxt->par, ctxt->components_allocated);
        return false;
    }

    return true;
}

bool ds_parser_check_final_state_fml(DsParser *parser,
                                          const char *file_path, void *ctx) {
    assert(parser && ctx);
    (void)ctx;  /* only checked; the callback signature requires it */

    if (!file_path || !*file_path) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_INVALID_ARG,
                         "Function argument 'file_path' is invalid");
        return false;
    }

    assert(expected_magic[DS_PARSER_FML] == *(uint32_t *)parser->context);
    DsParserFmlContext *ctxt =
        (DsParserFmlContext *)(parser->context);

    if (!ctxt->data_header_found) {
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Reached EOF. Did not find any data header.");
        return false;
    }

    if (ctxt->state != DS_FML_STATE_DONE) {
        size_t rows = ctxt->state == DS_FML_STATE_READ_VALUES
                          ? ctxt->current_theta
                          : 0;
        DS_PARSER_SET_ERROR(parser, DS_PARSER_ERR_FORMAT,
                         "Unexpected end of file: %zu of %zu scattering planes "
                         "complete, %zu rows of the next one",
                         ctxt->current_plane, ctxt->fml->n_fmats, rows);
        ds_ddscat_fml_free_subset(ctxt->fml, ctxt->fml->n_fmats);
        return false;
    }

    return true;
}

const char *ds_parser_type_repr(DsParserType type) {
    switch (type) {
#define X(name, str)     \
    case DS_PARSER_##name: \
        return str;
        DS_PARSER_TYPE_LIST
#undef X
        default:
            return "UNKNOWN Type";
    }
}
