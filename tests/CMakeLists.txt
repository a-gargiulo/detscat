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

add_executable(test_camera test_camera.c)

target_link_libraries(test_camera PRIVATE detscat::detscat m)
target_include_directories(test_camera PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_camera PRIVATE ${DS_WARNING_FLAGS})

add_test(NAME camera COMMAND test_camera)

add_executable(test_ddscat test_ddscat.c)

target_link_libraries(test_ddscat PRIVATE detscat::detscat m)
target_include_directories(test_ddscat PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_ddscat PRIVATE ${DS_WARNING_FLAGS})
# DS_TEST_TMP_DIR: where tests write modified copies of the data files (never tests/data/).
target_compile_definitions(test_ddscat PRIVATE
    DS_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data/"
    DS_TEST_TMP_DIR="${CMAKE_CURRENT_BINARY_DIR}/")

add_test(NAME ddscat COMMAND test_ddscat)

# --- Error path: a scene whose camera direction is outside the DDSCAT table must stop before the
# aperture field is calculated, and name the angles needed: the lens has a radius of 18.75 mm at
# 0.6 m, atan = 1.79 deg around theta = phi = 90 deg. No Python needed.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/out_of_table)
add_test(NAME scene_out_of_table_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/out_of_table
            tests/scenes/out_of_table/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_out_of_table_error PROPERTIES
    PASS_REGULAR_EXPRESSION
    "outside the DDSCAT table for 1 of 1 particles in view. Table of particle 1: needs theta 88.2..91.8, phi 88.2..91.8 deg, has theta 0..180, phi 0..88 deg")

# --- Error path: camera looking into the laser, and a table that starts at theta = 2 deg
# (test_sphere without its theta = 0 rows). The edge of the f/4 lens is at 3.6 deg and covered, the
# middle is not: only ds_aperture_field can notice (error collected out of the OpenMP loop).
set(DS_FORWARD_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/forward_gap)
file(READ data/test_sphere/ddscat.par DS_CFG_TEXT)
string(REGEX REPLACE " 0\\.0? +180\\.0? +2" " 2. 180. 2" DS_CFG_TEXT "${DS_CFG_TEXT}")
file(WRITE ${DS_FORWARD_DIR}/data/ddscat.par "${DS_CFG_TEXT}")
file(READ data/test_sphere/w000r000k000.fml DS_CFG_TEXT)
string(REGEX REPLACE "\n   0\\.0 [^\n]*" "" DS_CFG_TEXT "${DS_CFG_TEXT}")
file(WRITE ${DS_FORWARD_DIR}/data/w000r000k000.fml "${DS_CFG_TEXT}")
file(READ scenes/out_of_table/particles.dat DS_CFG_TEXT)
string(REPLACE "tests/data/test_sphere_phi90/" "${DS_FORWARD_DIR}/data/" DS_CFG_TEXT "${DS_CFG_TEXT}")
file(WRITE ${DS_FORWARD_DIR}/particles.dat "${DS_CFG_TEXT}")
file(READ scenes/out_of_table/scene.cfg DS_CFG_TEXT)
foreach(setting "particles_definition_file = ${DS_FORWARD_DIR}/particles.dat" "f_number = 4"
        "camera_center_position_m = [0.6, 0.0, 0.0]" "camera_direction = [-1.0, 0.0, 0.0]")
    string(REGEX MATCH "^[a-z_]+" DS_KEY "${setting}")
    string(REGEX REPLACE "${DS_KEY} +=[^\n]*" "${setting}" DS_CFG_TEXT "${DS_CFG_TEXT}")
endforeach()
file(WRITE ${DS_FORWARD_DIR}/scene.cfg "${DS_CFG_TEXT}")
add_test(NAME scene_forward_gap_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_FORWARD_DIR} ${DS_FORWARD_DIR}/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_forward_gap_error PROPERTIES
    PASS_REGULAR_EXPRESSION "aperture point .* outside its DDSCAT table \\(theta 2..180")

# --- Error paths: laser without a direction, and a polarization that is missing, not a number, or
# not perpendicular to the laser (in the imaginary part only, and by 0.11 deg).
function(ds_add_laser_error_test name key value message)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/scenes/${name})
    file(READ scenes/single_on_axis/scene.cfg text)
    string(REGEX REPLACE "${key} +=[^\n]*\n" "" text "${text}")
    if(value)
        string(APPEND text "\n${key} = ${value}\n")
    endif()
    file(WRITE ${dir}/scene.cfg "${text}")
    add_test(NAME scene_${name}_error
        COMMAND $<TARGET_FILE:detscat_cli> -o ${dir} ${dir}/scene.cfg
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    set_tests_properties(scene_${name}_error PROPERTIES PASS_REGULAR_EXPRESSION "${message}")
endfunction()
ds_add_laser_error_test(laser_zero light_source_direction "[0.0, 0.0, 0.0]"
    "light_source_direction=\\(0, 0, 0\\) must be finite and not zero")
ds_add_laser_error_test(polarization_missing polarization_vector ""
    "polarization_vector=\\(0, 0, 0\\) .* must be finite and not zero")
ds_add_laser_error_test(polarization_nan polarization_vector "[0.0, nan, 0.0]"
    "polarization_vector=\\(0, nan, 0\\) .* must be finite and not zero")
ds_add_laser_error_test(polarization_along polarization_vector "[0.002, 1.0, 0.0]"
    "polarization_vector=\\(0.002, 1, 0\\) .* must be perpendicular to light_source_direction")
ds_add_laser_error_test(polarization_imag_along polarization_vector_imag "[1.0, 0.0, 0.0]"
    "imaginary part \\(1, 0, 0\\) must be perpendicular to light_source_direction")

# --- Error path: camera parallel to camera_up (roll undefined).
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_parallel_up)
add_test(NAME scene_camera_parallel_up_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_parallel_up
            tests/scenes/camera_parallel_up/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_camera_parallel_up_error PROPERTIES
    PASS_REGULAR_EXPRESSION "camera_direction=\\(0, -1, 0\\) and camera_up=\\(0, 1, 0\\) must be finite, not zero, and not parallel")

# The same for a camera_up set by the user: zero, not a number, and along the view direction (-z).
foreach(case "zero;0.0, 0.0, 0.0;0, 0, 0" "nan;0.0, nan, 0.0;0, nan, 0" "parallel;0.0, 0.0, 2.0;0, 0, 2")
    list(GET case 0 name)
    list(GET case 1 up)
    list(GET case 2 printed)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_up_${name})
    file(READ scenes/preview/scene.cfg text)
    file(WRITE ${dir}/scene.cfg "${text}\ncamera_up = [${up}]\n")
    add_test(NAME scene_camera_up_${name}_error
        COMMAND $<TARGET_FILE:detscat_cli> -o ${dir} ${dir}/scene.cfg
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    set_tests_properties(scene_camera_up_${name}_error PROPERTIES
        PASS_REGULAR_EXPRESSION "camera_up=\\(${printed}\\) must be finite, not zero, and not parallel")
endforeach()

# --- Error path: focus distance not larger than the focal length (no real image).
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/scenes/focus_too_close)
add_test(NAME scene_focus_too_close_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${CMAKE_CURRENT_BINARY_DIR}/scenes/focus_too_close
            tests/scenes/focus_too_close/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_focus_too_close_error PROPERTIES
    PASS_REGULAR_EXPRESSION "focus_distance_m \\(0.2998 m\\) must be finite and larger than")

# --- Error path: k000.fml is really the file of case k006 (theta 75.522 instead of 41.410).
set(DS_MISMATCH_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/header_mismatch)
set(DS_SPHEROID_DIR ${PROJECT_SOURCE_DIR}/tests/data/test_spheroid_nth2)
configure_file(scenes/header_mismatch/scene.cfg ${DS_MISMATCH_DIR}/scene.cfg COPYONLY)
configure_file(scenes/header_mismatch/particles.dat ${DS_MISMATCH_DIR}/particles.dat COPYONLY)
configure_file(${DS_SPHEROID_DIR}/ddscat.par ${DS_MISMATCH_DIR}/data/ddscat.par COPYONLY)
configure_file(${DS_SPHEROID_DIR}/w000r000k006.fml ${DS_MISMATCH_DIR}/data/w000r000k000.fml COPYONLY)
add_test(NAME scene_header_mismatch_error
    COMMAND $<TARGET_FILE:detscat_cli> scene.cfg
    WORKING_DIRECTORY ${DS_MISMATCH_DIR})
set_tests_properties(scene_header_mismatch_error PROPERTIES
    PASS_REGULAR_EXPRESSION
    "k000.fml': header has \\(BETA, THETA, PHI\\) = \\(0, 75.522, 0\\) deg, but ddscat.par gives \\(0, 41.4")

# --- Nearest case: 18 cases share the wavelength 0.355 um and the particle asks for 0.3551 um.
# The mean of 18 x 0.355 is not exactly 0.355, which used to give a wrong orientation. Only the
# file of the right case (k007) exists, so any other choice fails. The tables are for 532 nm;
# only the choice of the case is tested.
set(DS_SINGLE_WL_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/single_wavelength)
set(DS_SPHEROID_DIR ${PROJECT_SOURCE_DIR}/tests/data/test_spheroid_nth3)
configure_file(scenes/single_wavelength/scene.cfg ${DS_SINGLE_WL_DIR}/scene.cfg COPYONLY)
configure_file(scenes/single_wavelength/particles.dat ${DS_SINGLE_WL_DIR}/particles.dat COPYONLY)
configure_file(${DS_SPHEROID_DIR}/w000r000k007.fml ${DS_SINGLE_WL_DIR}/data/w000r000k007.fml COPYONLY)
file(READ ${DS_SPHEROID_DIR}/ddscat.par DS_PAR_TEXT)
string(REPLACE "0.532 0.532 1 'LIN'" "0.355 0.355 1 'LIN'" DS_PAR_TEXT "${DS_PAR_TEXT}")
file(WRITE ${DS_SINGLE_WL_DIR}/data/ddscat.par "${DS_PAR_TEXT}")
add_test(NAME scene_single_wavelength
    COMMAND $<TARGET_FILE:detscat_cli> scene.cfg
    WORKING_DIRECTORY ${DS_SINGLE_WL_DIR})

# --- Aperture sampling: oblique_polarized with the focus moved to 0.5 m, so that both the angle
# and the defocus count (190 points without the defocus). Particle 2 is the worst, not the first
# one that fails. Computed separately with NumPy from the exact phase (square root not expanded),
# which may change by at most pi between neighboring points: 195.5 points, or 202.8 with the margin
# for diffraction (3 Airy radii: 7.32 points). The formula in the code is slightly on the safe side,
# 203.02, so it asks for 204. Without the margin, 203 points would be accepted.
set(DS_SAMPLING_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/aperture_sampling)
file(READ scenes/oblique_polarized/scene.cfg DS_CFG_TEXT)
string(REGEX REPLACE "focus_distance_m +=[^\n]*" "focus_distance_m = 0.5" DS_CFG_TEXT "${DS_CFG_TEXT}")
foreach(M 100 203 204)
    string(REGEX REPLACE "aperture_grid_size +=[^\n]*" "aperture_grid_size = ${M}"
           DS_CFG_M "${DS_CFG_TEXT}")
    file(WRITE ${DS_SAMPLING_DIR}/${M}/scene.cfg "${DS_CFG_M}")
    add_test(NAME scene_aperture_sampling_${M}
        COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_SAMPLING_DIR}/${M} ${DS_SAMPLING_DIR}/${M}/scene.cfg
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
endforeach()
foreach(M 100 203)
    set_tests_properties(scene_aperture_sampling_${M} PROPERTIES
        PASS_REGULAR_EXPRESSION
        "too coarse for particle 2 at .* use aperture_grid_size >= 204 \\(now ${M}\\)")
endforeach()

# --- Error path: camera turned around, so that all particles are behind the lens.
file(READ scenes/wide_cloud/scene.cfg DS_CFG_TEXT)
string(REGEX REPLACE "camera_direction +=[^\n]*" "camera_direction = [0.0, 0.0, 1.0]"
       DS_CFG_TEXT "${DS_CFG_TEXT}")
file(WRITE ${DS_SAMPLING_DIR}/behind/scene.cfg "${DS_CFG_TEXT}")
add_test(NAME scene_behind_lens_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_SAMPLING_DIR}/behind ${DS_SAMPLING_DIR}/behind/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_behind_lens_error PROPERTIES
    PASS_REGULAR_EXPRESSION "Particle 1 is behind the camera lens")

# --- Error path: sensor size not positive (every particle would be out of view).
file(READ scenes/in_view/scene.cfg DS_CFG_TEXT)
string(REGEX REPLACE "sensor_height_mm +=[^\n]*" "sensor_height_mm = 0" DS_CFG_TEXT "${DS_CFG_TEXT}")
set(DS_SENSOR_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/sensor_size)
file(WRITE ${DS_SENSOR_DIR}/scene.cfg "${DS_CFG_TEXT}")
add_test(NAME scene_sensor_size_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_SENSOR_DIR} ${DS_SENSOR_DIR}/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_sensor_size_error PROPERTIES
    PASS_REGULAR_EXPRESSION
    "sensor_width_mm \\(1.2\\) and sensor_height_mm \\(0\\) must be finite and larger than 0")

# --- Spacing of the angles in the DDSCAT table (test_sphere: 2 deg in theta, 4 deg in phi) against
# the particle size. Radii in um, one per particle of in_view, of which 2, 3 and 5 are out of view.
#   coarse: x * delta = 0.82, 1.65 and 0.21 in view; particle 2, the largest, must not count
#   fine:   0.21 for all, no warning
#   tiny:   x = 0.59 counts as 1, so delta itself: 0.0698
function(ds_add_table_spacing_test name radii)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/scenes/table_spacing_${name})
    file(READ scenes/in_view/particles.dat text)
    foreach(radius IN LISTS radii)
        # Replaces the first radius that is still the original one
        string(FIND "${text}" "532.0  0.25 " pos)
        string(SUBSTRING "${text}" 0 ${pos} before)
        math(EXPR pos "${pos} + 12")
        string(SUBSTRING "${text}" ${pos} -1 after)
        set(text "${before}532.0  ${radius} ${after}")
    endforeach()
    file(WRITE ${dir}/particles.dat "${text}")
    file(READ scenes/in_view/scene.cfg text)
    string(REGEX REPLACE "particles_definition_file +=[^\n]*"
           "particles_definition_file = ${dir}/particles.dat" text "${text}")
    file(WRITE ${dir}/scene.cfg "${text}")
    add_test(NAME table_spacing_${name}
        COMMAND $<TARGET_FILE:detscat_cli> -o ${dir} ${dir}/scene.cfg
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
endfunction()

ds_add_table_spacing_test(coarse "1.0;9.0;0.250;2.0;0.250;0.250")
set_tests_properties(table_spacing_coarse PROPERTIES PASS_REGULAR_EXPRESSION
    "x \\* delta <= 1.65 \\(particle 4, largest gaps 2 deg in theta, 4 deg in phi\\).*2 of 3 particles in view have a DDSCAT table with angles too far apart.*worst is particle 4: use steps of at most 1.2 deg")
ds_add_table_spacing_test(fine "0.250;0.250;0.250;0.250;0.250;0.250")
set_tests_properties(table_spacing_fine PROPERTIES
    PASS_REGULAR_EXPRESSION "x \\* delta <= 0.206 \\(particle 1,"
    FAIL_REGULAR_EXPRESSION "too far apart")
ds_add_table_spacing_test(tiny "0.05;0.05;0.05;0.05;0.05;0.05")
set_tests_properties(table_spacing_tiny PROPERTIES
    PASS_REGULAR_EXPRESSION "x \\* delta <= 0.0698 \\(particle 1,"
    FAIL_REGULAR_EXPRESSION "too far apart")

# --- Error path: a sensor resolution missing in the config, which leaves it at 0.
file(READ scenes/in_view/scene.cfg DS_CFG_TEXT)
string(REGEX REPLACE "sensor_resolution_y_px +=[^\n]*\n" "" DS_CFG_TEXT "${DS_CFG_TEXT}")
set(DS_SENSOR_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/sensor_resolution)
file(WRITE ${DS_SENSOR_DIR}/scene.cfg "${DS_CFG_TEXT}")
add_test(NAME scene_sensor_resolution_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_SENSOR_DIR} ${DS_SENSOR_DIR}/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_sensor_resolution_error PROPERTIES
    PASS_REGULAR_EXPRESSION
    "sensor_resolution_x_px \\(1280\\) and sensor_resolution_y_px \\(0\\) must be larger than 0")

# --- Error path: three_depths with 532.1 nm for particle 2, but 532 nm in the config.
set(DS_WAVELENGTH_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/wavelength_mismatch)
file(READ scenes/three_depths/particles.dat DS_PRT_TEXT)
string(REGEX REPLACE "532\\.0([^\n]* 100\\.0 +50\\.0 )" "532.1\\1" DS_PRT_TEXT "${DS_PRT_TEXT}")
file(WRITE ${DS_WAVELENGTH_DIR}/particles.dat "${DS_PRT_TEXT}")
file(READ scenes/three_depths/scene.cfg DS_CFG_TEXT)
string(REGEX REPLACE "particles_definition_file +=[^\n]*"
       "particles_definition_file = ${DS_WAVELENGTH_DIR}/particles.dat" DS_CFG_TEXT "${DS_CFG_TEXT}")
file(WRITE ${DS_WAVELENGTH_DIR}/scene.cfg "${DS_CFG_TEXT}")
add_test(NAME scene_wavelength_mismatch_error
    COMMAND $<TARGET_FILE:detscat_cli> -o ${DS_WAVELENGTH_DIR} ${DS_WAVELENGTH_DIR}/scene.cfg
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
set_tests_properties(scene_wavelength_mismatch_error PROPERTIES
    PASS_REGULAR_EXPRESSION
    "Particle 2 has wavelength 532.1 nm, but wavelength_nm in the config is 532 nm")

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

    # Aperture field against an independent NumPy evaluation of Eq. (11). wide_cloud: particles
    # 5 mm off axis and in depth, where the far-field shortcut for the whole cloud is far off.
    # oblique_polarized: camera at 50 deg from the beam, elliptical polarization, so that both
    # incident polarizations and both scattered components matter. laser_along_y: the same camera,
    # but the laser along world y, where the calculation frame needs another reference axis.
    # laser_tilted: laser between x and z, so that every lab component of the polarization counts.
    file(READ scenes/oblique_polarized/scene.cfg text)
    foreach(setting "light_source_direction = [1.0, 0.0, 1.0]"
            "polarization_vector = [1.0, 1.0, -1.0]" "polarization_vector_imag = [0.0, 0.5, 0.0]")
        string(REGEX MATCH "^[a-z_]+" key "${setting}")
        string(REGEX REPLACE "${key} +=[^\n]*" "${setting}" text "${text}")
    endforeach()
    set(DS_TILTED_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/laser_tilted)
    file(WRITE ${DS_TILTED_DIR}/scene.cfg "${text}")
    foreach(mode "eq11" "mie")
        set(flag "")
        if(mode STREQUAL "mie")
            set(flag "--mie")
        endif()
        add_test(NAME ${mode}_laser_tilted
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/eq11_test.py
                ${flag}
                --detscat $<TARGET_FILE:detscat_cli> --scene ${DS_TILTED_DIR}
                --out ${DS_TILTED_DIR}/${mode}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()
    foreach(scene three_depths wide_cloud oblique_polarized laser_along_y)
        add_test(NAME eq11_${scene}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/eq11_test.py
                --detscat $<TARGET_FILE:detscat_cli>
                --scene tests/scenes/${scene}
                --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/eq11_${scene}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # The same with Mie theory instead of the DDSCAT table: amplitude and phase.
    foreach(scene wide_cloud oblique_polarized laser_along_y)
        add_test(NAME mie_${scene}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/eq11_test.py --mie
                --detscat $<TARGET_FILE:detscat_cli>
                --scene tests/scenes/${scene}
                --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/mie_${scene}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # Image scale: every particle of off_axis appears where a pinhole camera puts it.
    add_test(NAME position_off_axis
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/position_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/off_axis
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/position_off_axis
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # Defocus: size and position of the blurred disc 5 mm in front of and 4 mm behind the plane in
    # focus, and of the sharp spot in it; total light. Fails for a parabolic lens
    # phase, which does not fit the exact distances of the incoming wave (spherical aberration:
    # discs 4 % too small and too large).
    add_test(NAME defocus
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/defocus_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/defocus
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/defocus
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # The same with another focal length (200 mm) and other f-numbers: blur, magnification and
    # light must follow. At f/16 diffraction makes the discs clearly smaller than ray optics says.
    foreach(lens "200;5.6" "300;16")
        list(GET lens 0 DS_F_MM)
        list(GET lens 1 DS_F_NUMBER)
        set(DS_LENS_NAME defocus_f${DS_F_MM}_N${DS_F_NUMBER})
        set(DS_LENS_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/${DS_LENS_NAME})
        file(READ scenes/defocus/scene.cfg DS_CFG_TEXT)
        foreach(setting "focal_length_mm = ${DS_F_MM}.0" "f_number = ${DS_F_NUMBER}")
            string(REGEX MATCH "^[a-z_]+" DS_KEY "${setting}")
            string(REGEX REPLACE "${DS_KEY} +=[^\n]*" "${setting}" DS_CFG_TEXT "${DS_CFG_TEXT}")
        endforeach()
        file(WRITE ${DS_LENS_DIR}/scene.cfg "${DS_CFG_TEXT}")
        add_test(NAME ${DS_LENS_NAME}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/defocus_test.py
                --detscat $<TARGET_FILE:detscat_cli>
                --scene ${DS_LENS_DIR}
                --out ${DS_LENS_DIR}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # Particles out of the camera's view: left out in x, in y and out of focus; kept if only the
    # disc or the margin for diffraction reaches the sensor.
    add_test(NAME in_view
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/in_view_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/in_view
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/in_view
            --left-out 2 3 5
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # The same with the camera moved 20 mm to the side: nothing in view, black image.
    file(READ scenes/in_view/scene.cfg DS_CFG_TEXT)
    string(REGEX REPLACE "camera_center_position_m +=[^\n]*"
           "camera_center_position_m = [0.02, 0.0, 0.5]" DS_CFG_TEXT "${DS_CFG_TEXT}")
    set(DS_NONE_DIR ${CMAKE_CURRENT_BINARY_DIR}/scenes/none_in_view)
    file(WRITE ${DS_NONE_DIR}/scene.cfg "${DS_CFG_TEXT}")
    add_test(NAME none_in_view
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/in_view_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene ${DS_NONE_DIR}
            --out ${DS_NONE_DIR}
            --left-out 1 2 3 4 5 6
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # Camera image: energy on every sensor pixel, total energy, orientation, image.pgm and
    # image_sqrt.pgm.
    # preview: pixels larger than the FFT points, sensor larger than the FFT image. in_view: the
    # other way round for both. no_light: all black.
    foreach(scene preview in_view no_light)
        add_test(NAME sensor_${scene}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/sensor_test.py
                --detscat $<TARGET_FILE:detscat_cli>
                --scene tests/scenes/${scene}
                --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/sensor_${scene}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # scripts/make_beam_snapshot.py: its files still work with detscat.
    add_test(NAME beam_snapshot
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/beam_snapshot_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/beam_snapshot
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # camera_up: the particle of the preview scene must follow the roll of the camera.
    #   90deg:   camera on its side, world x at the top
    #   oblique: 45 deg, neither of length 1 nor perpendicular to the view direction
    #   laser:   the same with a tilted laser, so that camera_up must be rotated with the scene
    #   down:    camera above the scene looking down, impossible with the default camera_up
    foreach(case "90deg;1.0, 0.0, 0.0" "oblique;2.0, 2.0, 1.0"
            "laser;2.0, 2.0, 1.0" "down;1.0, 0.0, 1.0")
        list(GET case 0 name)
        list(GET case 1 up)
        set(dir ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_up_${name})
        file(READ scenes/preview/scene.cfg text)
        if(name STREQUAL "laser")
            string(REGEX REPLACE "light_source_direction +=[^\n]*"
                   "light_source_direction = [1.0, 0.0, 1.0]" text "${text}")
        elseif(name STREQUAL "down")
            string(REGEX REPLACE "camera_center_position_m +=[^\n]*"
                   "camera_center_position_m = [0.0, 0.6, 0.0]" text "${text}")
            string(REGEX REPLACE "camera_direction +=[^\n]*"
                   "camera_direction = [0.0, -1.0, 0.0]" text "${text}")
        endif()
        file(WRITE ${dir}/scene.cfg "${text}\ncamera_up = [${up}]\n")
        add_test(NAME camera_up_${name}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/preview_test.py
                --detscat $<TARGET_FILE:detscat_cli> --scene ${dir} --out ${dir}
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
    endforeach()

    # The complete field on the lens, with its three components, for a rolled camera.
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/scenes/camera_up_field)
    file(READ scenes/oblique_polarized/scene.cfg text)
    file(WRITE ${dir}/scene.cfg "${text}\ncamera_up = [1.0, 1.0, 0.0]\n")
    add_test(NAME eq11_camera_up
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/eq11_test.py
            --detscat $<TARGET_FILE:detscat_cli> --scene ${dir} --out ${dir}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # Preview intensity.pgm: upright and not mirrored, like a real photo.
    add_test(NAME preview
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/preview_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/preview
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/preview
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

    # off_axis moved away from the world origin: compared with the references of off_axis.
    # Looser tolerance: round-off of positions near 1 m times k = 1.2e7 rad/m.
    add_test(NAME scene_off_axis_shifted
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/scene_test.py
            --detscat $<TARGET_FILE:detscat_cli>
            --scene tests/scenes/off_axis_shifted
            --ref tests/reference/${DS_SCENE_REFERENCE_SET}/off_axis
            --rtol 1e-7
            --out ${CMAKE_CURRENT_BINARY_DIR}/scenes/off_axis_shifted
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})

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
