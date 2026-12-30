#include "detscat.h"

#include "ds_cfg.h"
#include "ds_ddscat.h"
#include "ds_error.h"
#include "ds_math.h"
#include "ds_parser.h"
#include "ds_prt.h"

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// --- Internal helpers (PRIVATE)
static bool ds_handle_stream_error(DsParser *parser,
                                        const char *file_path,
                                        DsError *err) {
    assert(parser);

    assert(parser->type >= 0 && parser->type < DS_PARSER_TYPE_COUNT);
    const char *parser_type;
    switch (parser->type) {
        case DS_PARSER_CFG:
            parser_type = "cfg";
            break;

        case DS_PARSER_PRT:
            parser_type = "prt";
            break;

        case DS_PARSER_PAR:
            parser_type = "par";
            break;

        case DS_PARSER_FML:
            parser_type = "fml";
            break;

        case DS_PARSER_TYPE_COUNT:
        default:
            parser_type = "unknown";
            break;
    }

    if (!file_path || !*file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG, "Invalid %s file path",
                          parser_type);
        return false;
    }

    const char *parser_error_message = parser->error_message;
    if (parser_error_message[0] != '\0') {
        DS_SET_ERROR(err, DS_ERR_PARSE, "Could not parse '%s': %s",
                          file_path, parser_error_message);
    } else if (ferror(parser->stream)) {
        int errc = errno;
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "I/O error while reading '%s': %s", file_path,
                          strerror(errc));
    } else {
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "Could not parse '%s' (unknown error)", file_path);
    }

    return false;
}

static bool ds_extract_ddscat_cases_from_par(DsDdscatParams *par, DsError *err) {
    par->n_cases = par->n_wavelengths * par->n_radii * par->n_orientations;
    par->cases = calloc(par->n_cases, sizeof(*par->cases));
    if (!par->cases) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not allocate memory for cases");
        return false;
    }

    size_t c = 0;
    for (size_t i = 0; i < par->n_wavelengths; ++i) {
        for (size_t j = 0; j < par->n_radii; ++j) {
            for (size_t k = 0; k < par->n_orientations; ++k) {
                par->cases[c].w = i;
                par->cases[c].r = j;
                par->cases[c].k = k;
                par->cases[c].wavelength = par->wavelengths[i]; 
                par->cases[c].radius = par->radii[j];
                par->cases[c].orientation.beta = par->orientations[k].beta;
                par->cases[c].orientation.theta = par->orientations[k].theta;
                par->cases[c].orientation.phi = par->orientations[k].phi;
                ds_vec3_angles_to_orientation(
                    par->cases[c].orientation.theta,
                    par->cases[c].orientation.beta,
                    par->cases[c].orientation.phi,
                    &par->cases[c].orientation.a1,
                    &par->cases[c].orientation.a2);
                c++;
            }
        }
    }

    return true;
}

// --- Internal helpers (SHARED) ---
bool ds_cfg_load(const char *cfg_file_path, DsConfig *cfg,
                      DsError *err) {
    assert(cfg);

    if (!cfg_file_path || !*cfg_file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "Invalid cfg file path");
        return false;
    }

    DsParser *parser = ds_parser_create(DS_PARSER_CFG);
    if (!parser) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not create parser of %s from '%s'",
                          ds_parser_type_repr(DS_PARSER_CFG), cfg_file_path);
        return false;
    }

    DsParserCfgContext ctx = {
        .magic = DS_CFG_MAGIC,
        .cfg = cfg,
    };

    if (!ds_parser_init(parser, cfg_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "Could not initialize parser of %s from '%s': %s",
                          ds_parser_type_repr(DS_PARSER_CFG), cfg_file_path,
                          parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    while (ds_parser_next_line(parser)) {
        if (!ds_parser_parse_line(parser)) {
            DS_SET_ERROR(err, DS_ERR_PARSE,
                              "Could not parse '%s': %s", cfg_file_path,
                              parser->error_message);
            ds_parser_destroy(&parser);
            return false;
        }
    }

    if (!parser->eof) {
        ds_handle_stream_error(parser, cfg_file_path, err);
        ds_parser_destroy(&parser);
        return false;
    }

    ds_parser_destroy(&parser);
    ds_log(DS_INFO, "Successfully parsed '%s'", cfg_file_path);
    return true;
}

bool ds_prt_load(const char *prt_file_path, DsPrt *prt, DsError *err) {
    assert(prt);

    if (!prt_file_path || !*prt_file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG,
                          "Invalid particles file path");
        return false;
    }

    DsParser *parser = ds_parser_create(DS_PARSER_PRT);
    if (!parser) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not create particles file parser");
        return false;
    }

    DsParserPrtContext ctx = {.magic = DS_PRT_MAGIC,
                                   .prt = prt,
                                   .types_allocated = 0,
                                   .particles_allocated = 0,
                                   .state = DS_PRT_STATE_INITIAL,
                                   .types_parsed = false,
                                   .particles_parsed = false};

    if (!ds_parser_init(parser, prt_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "Could not initialize particles file parser: %s",
                          parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    while (ds_parser_next_line(parser)) {
        if (!ds_parser_parse_line(parser)) {
            DS_SET_ERROR(err, DS_ERR_PARSE,
                              "Could not parse '%s': %s", prt_file_path,
                              parser->error_message);
            ds_parser_destroy(&parser);
            return false;
        }
    }

    if (!parser->eof) {
        ds_handle_stream_error(parser, prt_file_path, err);
        ds_parser_destroy(&parser);
        return false;
    }

    if (!ds_parser_check_final_state_prt(parser, prt_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE, "Could not parse '%s': %s",
                          prt_file_path, parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    ds_parser_destroy(&parser);

    ds_log(DS_INFO, "Successfully loaded '%s'", prt_file_path);
    return true;
}

bool ds_ddscat_par_load(const char *par_file_path,
                             DsDdscatParams *par, DsError *err) {
    assert(par);

    if (!par_file_path || !*par_file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG, "%s",
                          "Invalid .par file path");
        return false;
    }

    DsParser *parser = ds_parser_create(DS_PARSER_PAR);
    if (!parser) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not create par file parser");
        return false; }

    DsParserParContext ctx = {
        .magic = DS_PAR_MAGIC,
        .par = par,
        .beta_params = (DsDdscatSamplingParams){0},
        .theta_params = (DsDdscatSamplingParams){0},
        .phi_params = (DsDdscatSamplingParams){0},
        .wavelength_params = (DsDdscatSamplingParams){0},
        .radius_params = (DsDdscatSamplingParams){0},
        .components_allocated = 0,
        .angles_parsed = 0,
        .state = DS_PAR_STATE_INITIAL,
        .scat_planes_parsed = 0,
    };

    if (!ds_parser_init(parser, par_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "Could not initialize par file parser: %s",
                          parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    while (ds_parser_next_line(parser)) {
        if (!ds_parser_parse_line(parser)) {
            DS_SET_ERROR(err, DS_ERR_PARSE,
                              "Could not parse '%s': %s", par_file_path,
                              parser->error_message);
            ds_parser_destroy(&parser);
            return false;
        }
    }

    if (!parser->eof) {
        ds_handle_stream_error(parser, par_file_path, err);
        ds_parser_destroy(&parser);
        return false;
    }

    if (!ds_parser_check_final_state_par(parser, par_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE, "Could not parse '%s': %s",
                          par_file_path, parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    ds_parser_destroy(&parser);


    if (!ds_extract_ddscat_cases_from_par(par, err)) return false;

    return true;
}

bool ds_ddscat_fml_load(const char *fml_file_path, DsDdscatFml *fml,
                             DsDdscatParams *par, DsError *err) {
    assert(fml);

    if (!fml_file_path || !*fml_file_path) {
        DS_SET_ERROR(err, DS_ERR_INVALID_ARG, "%s",
                          "Invalid .fml file path");
        return false;
    }

    DsParser *parser = ds_parser_create(DS_PARSER_FML);
    if (!parser) {
        DS_SET_ERROR(err, DS_ERR_MEMORY,
                          "Could not create fml file parser");
        return false;
    }

    DsParserFmlContext ctx = {.magic = DS_FML_MAGIC,
                                   .fml = fml,
                                   .par = par,
                                   .current_plane = 0,
                                   .current_theta = 0,
                                   .data_header_found = false,
                                   .state = DS_FML_STATE_INITIAL};

    if (!ds_parser_init(parser, fml_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE,
                          "Could not initialize fml file parser: %s",
                          parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    while (ds_parser_next_line(parser)) {
        if (!ds_parser_parse_line(parser)) {
            DS_SET_ERROR(err, DS_ERR_PARSE,
                              "Could not parse '%s': %s", fml_file_path,
                              parser->error_message);
            ds_parser_destroy(&parser);
            return false;
        }
    }

    if (!parser->eof) {
        ds_handle_stream_error(parser, fml_file_path, err);
        ds_ddscat_fml_free_subset(fml, fml->n_fmats);
        ds_parser_destroy(&parser);
        return false;
    }

    if (!ds_parser_check_final_state_fml(parser, fml_file_path, &ctx)) {
        DS_SET_ERROR(err, DS_ERR_PARSE, "Could not parse '%s': %s",
                          fml_file_path, parser->error_message);
        ds_parser_destroy(&parser);
        return false;
    }

    ds_parser_destroy(&parser);

    return true;
}
