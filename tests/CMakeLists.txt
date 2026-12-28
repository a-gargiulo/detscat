# detscat unit tests, run with: ctest --test-dir build --output-on-failure
#
# Tests may include private headers from src/ (e.g. ds_math.h), not only the public detscat.h.

add_executable(test_math test_math.c)

target_link_libraries(test_math PRIVATE detscat::detscat m)
target_include_directories(test_math PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_math PRIVATE ${DS_WARNING_FLAGS})

add_test(NAME math COMMAND test_math)

add_executable(test_transform test_transform.c)

target_link_libraries(test_transform PRIVATE detscat::detscat m)
target_include_directories(test_transform PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_transform PRIVATE ${DS_WARNING_FLAGS})

add_test(NAME transform COMMAND test_transform)

add_executable(test_ddscat test_ddscat.c)

target_link_libraries(test_ddscat PRIVATE detscat::detscat m)
target_include_directories(test_ddscat PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_ddscat PRIVATE ${DS_WARNING_FLAGS})
# DS_TEST_TMP_DIR: where tests write modified copies of the data files (never tests/data/).
target_compile_definitions(test_ddscat PRIVATE
    DS_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data/"
    DS_TEST_TMP_DIR="${CMAKE_CURRENT_BINARY_DIR}/")

add_test(NAME ddscat COMMAND test_ddscat)

# --- Error path: a scene whose camera direction is outside the DDSCAT table must stop with
# the range error from ds_simulation_run (collected out of the OpenMP loop). No Python needed.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/out_of_table)
add_test(NAME scene_out_of_table_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/out_of_table
            tests/scenes/out_of_table/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_out_of_table_error PROPERTIES
    PASS_REGULAR_EXPRESSION "outside its DDSCAT table")

# --- Error path: laser parallel to world y (e01 undefined) and camera parallel to the up vector
# (roll undefined) must stop with an error naming the config key. One test per caller.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/laser_parallel_ref)
add_test(NAME scene_laser_parallel_ref_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/laser_parallel_ref
            tests/scenes/laser_parallel_ref/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_laser_parallel_ref_error PROPERTIES
    PASS_REGULAR_EXPRESSION "light_source_direction=\\(0, 1, 0\\) is zero, non-finite, or within")

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_parallel_up)
add_test(NAME scene_camera_parallel_up_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_parallel_up
            tests/scenes/camera_parallel_up/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_camera_parallel_up_error PROPERTIES
    PASS_REGULAR_EXPRESSION "camera_direction=\\(0, -1, 0\\) is zero, non-finite, or within")

# --- Scene tests: run detscat on tests/scenes/<name>, compare with tests/reference/ ---------
# Optional: need Python 3 with NumPy (not needed to build detscat). Run from the repository
# root because scene paths are relative to it; outputs go to the build tree.
set(DS_SCENES single_on_axis three_depths off_axis)
set(DS_SCENE_REFERENCE_SET current)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy"
                    RESULT_VARIABLE DS_NUMPY_MISSING OUTPUT_QUIET ERROR_QUIET)
endif()

if(Python3_Interpreter_FOUND AND NOT DS_NUMPY_MISSING)
    foreach(scene IN LISTS DS_SCENES)
        add_test(NAME scene_${scene}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/scene_test.py
                --detscat $<TARGET_FILE:detscat_cli>
                --scene tests/scenes/${scene}
                --ref tests/reference/${DS_SCENE_REFERENCE_SET}/${scene}
                --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/${scene}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # No laser light: nothing but the scattered field may end up in the outputs.
    add_test(NAME scene_no_light
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/scene_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/no_light
            --expect-zero
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/no_light
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
else()
    message(STATUS "Python 3 with NumPy not found: scene tests skipped")
endif()
