# stb_image_write, vendored (see README.md in this directory).
#
# Provides the target stb::image_write. Link it and include "stb_image_write.h";
# do not define STB_IMAGE_WRITE_IMPLEMENTATION anywhere else.

add_library(stb_image_write STATIC stb_image_write.c)
add_library(stb::image_write ALIAS stb_image_write)

# SYSTEM: warnings from this header are not reported in code that includes it.
target_include_directories(stb_image_write SYSTEM
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
)

set_target_properties(stb_image_write PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)
