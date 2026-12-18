# detscat unit tests, run with: ctest --test-dir build --output-on-failure
#
# Tests may include private headers from src/ (e.g. ds_math.h), not only the public detscat.h.

add_executable(test_math test_math.c)

target_link_libraries(test_math PRIVATE detscat::detscat m)
target_include_directories(test_math PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_options(test_math PRIVATE ${DS_WARNING_FLAGS})

add_test(NAME math COMMAND test_math)
