# detscat: camera images of laser light scattered by particle clouds.
#
#   cmake -S . -B build [-DCMAKE_BUILD_TYPE=Debug|Release]
#   cmake --build build -j
#
# Requires a 64-bit platform, a C11 compiler with OpenMP, and FFTW 3 (found via pkg-config;
# for a non-standard location add its prefix to CMAKE_PREFIX_PATH).

cmake_minimum_required(VERSION 3.20)

project(DetScat
    VERSION 1.0
    DESCRIPTION "Coherent single-scattering camera images from DDSCAT amplitude matrices"
    LANGUAGES C
)

# --- Build settings ---------------------------------------------------------

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "detscat requires a 64-bit platform "
        "(detected pointer size: ${CMAKE_SIZEOF_VOID_P} bytes).")
endif()

# Single-config generators (Makefiles, Ninja) default to Release; an empty build type would
# mean no optimisation flags at all.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
endif()

if(CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Multi-config generator; build type chosen at build time.")
else()
    message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(DS_WARNING_FLAGS -Wall -Wextra -Wpedantic)

# --- Dependencies -----------------------------------------------------------

find_package(OpenMP REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFTW3 REQUIRED IMPORTED_TARGET fftw3)

add_subdirectory(third_party/stb)

# --- Library: detscat -------------------------------------------------------

add_library(detscat STATIC
    src/ds_camera.c
    src/ds_cfg.c
    src/ds_core.c
    src/ds_da.c
    src/ds_ddscat.c
    src/ds_error.c
    src/ds_load.c
    src/ds_log.c
    src/ds_math.c
    src/ds_model.c
    src/ds_npy.c
    src/ds_parser.c
    src/ds_prt.c
    src/ds_str.c
    src/ds_transform.c
)
add_library(detscat::detscat ALIAS detscat)

target_include_directories(detscat
    PUBLIC  ${PROJECT_SOURCE_DIR}/include
    PRIVATE ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(detscat
    PRIVATE
        OpenMP::OpenMP_C
        PkgConfig::FFTW3
        stb::image_write
        m
)

target_compile_options(detscat PRIVATE ${DS_WARNING_FLAGS})

# --- Executable: detscat (command line) -------------------------------------

add_executable(detscat_cli src/ds_main.c)
set_target_properties(detscat_cli PROPERTIES OUTPUT_NAME detscat)

target_link_libraries(detscat_cli PRIVATE detscat::detscat)

target_compile_options(detscat_cli PRIVATE ${DS_WARNING_FLAGS})

# --- Tests ------------------------------------------------------------------

option(BUILD_TESTING "Build the unit tests" ON)
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
