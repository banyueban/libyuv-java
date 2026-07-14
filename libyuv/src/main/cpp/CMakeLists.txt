cmake_minimum_required(VERSION 3.22.1)

project("yuv_java")

# ── libyuv from source ───────────────────────────────────────────
# libyuv is compiled directly from source (no prebuilt .a needed)

set(LIBYUV_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libyuv_include)
set(LIBYUV_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libyuv_source)

# Common source files (compile on all architectures)
set(LIBYUV_COMMON_SOURCES
    ${LIBYUV_SOURCE_DIR}/compare.cc
    ${LIBYUV_SOURCE_DIR}/compare_common.cc
    ${LIBYUV_SOURCE_DIR}/compare_gcc.cc
    ${LIBYUV_SOURCE_DIR}/compare_msa.cc
    ${LIBYUV_SOURCE_DIR}/compare_win.cc
    ${LIBYUV_SOURCE_DIR}/convert.cc
    ${LIBYUV_SOURCE_DIR}/convert_argb.cc
    ${LIBYUV_SOURCE_DIR}/convert_from.cc
    ${LIBYUV_SOURCE_DIR}/convert_from_argb.cc
    ${LIBYUV_SOURCE_DIR}/convert_jpeg.cc
    ${LIBYUV_SOURCE_DIR}/convert_to_argb.cc
    ${LIBYUV_SOURCE_DIR}/convert_to_i420.cc
    ${LIBYUV_SOURCE_DIR}/cpu_id.cc
    ${LIBYUV_SOURCE_DIR}/mjpeg_decoder.cc
    ${LIBYUV_SOURCE_DIR}/mjpeg_validate.cc
    ${LIBYUV_SOURCE_DIR}/planar_functions.cc
    ${LIBYUV_SOURCE_DIR}/rotate.cc
    ${LIBYUV_SOURCE_DIR}/rotate_any.cc
    ${LIBYUV_SOURCE_DIR}/rotate_argb.cc
    ${LIBYUV_SOURCE_DIR}/rotate_common.cc
    ${LIBYUV_SOURCE_DIR}/rotate_gcc.cc
    ${LIBYUV_SOURCE_DIR}/rotate_lsx.cc
    ${LIBYUV_SOURCE_DIR}/rotate_msa.cc
    ${LIBYUV_SOURCE_DIR}/rotate_win.cc
    ${LIBYUV_SOURCE_DIR}/row_any.cc
    ${LIBYUV_SOURCE_DIR}/row_common.cc
    ${LIBYUV_SOURCE_DIR}/row_gcc.cc
    ${LIBYUV_SOURCE_DIR}/row_lasx.cc
    ${LIBYUV_SOURCE_DIR}/row_lsx.cc
    ${LIBYUV_SOURCE_DIR}/row_msa.cc
    ${LIBYUV_SOURCE_DIR}/row_rvv.cc
    ${LIBYUV_SOURCE_DIR}/row_win.cc
    ${LIBYUV_SOURCE_DIR}/scale.cc
    ${LIBYUV_SOURCE_DIR}/scale_any.cc
    ${LIBYUV_SOURCE_DIR}/scale_argb.cc
    ${LIBYUV_SOURCE_DIR}/scale_common.cc
    ${LIBYUV_SOURCE_DIR}/scale_gcc.cc
    ${LIBYUV_SOURCE_DIR}/scale_lsx.cc
    ${LIBYUV_SOURCE_DIR}/scale_msa.cc
    ${LIBYUV_SOURCE_DIR}/scale_rgb.cc
    ${LIBYUV_SOURCE_DIR}/scale_rvv.cc
    ${LIBYUV_SOURCE_DIR}/scale_uv.cc
    ${LIBYUV_SOURCE_DIR}/scale_win.cc
    ${LIBYUV_SOURCE_DIR}/video_common.cc
)

# Collect all source files for libyuv static library
set(LIBYUV_ALL_SOURCES ${LIBYUV_COMMON_SOURCES})

# Architecture-specific NEON sources
if(ANDROID_ABI STREQUAL armeabi-v7a)
    list(APPEND LIBYUV_ALL_SOURCES
        ${LIBYUV_SOURCE_DIR}/compare_neon.cc
        ${LIBYUV_SOURCE_DIR}/rotate_neon.cc
        ${LIBYUV_SOURCE_DIR}/row_neon.cc
        ${LIBYUV_SOURCE_DIR}/scale_neon.cc
    )
    add_definitions(-DLIBYUV_NEON=1)
elseif(ANDROID_ABI STREQUAL arm64-v8a)
    list(APPEND LIBYUV_ALL_SOURCES
        ${LIBYUV_SOURCE_DIR}/compare_neon64.cc
        ${LIBYUV_SOURCE_DIR}/rotate_neon64.cc
        ${LIBYUV_SOURCE_DIR}/row_neon64.cc
        ${LIBYUV_SOURCE_DIR}/scale_neon64.cc
    )
endif()

# Disable SVE and SME (not needed for Android, keeps compat with Android.mk approach)
add_definitions(
    -DLIBYUV_DISABLE_SVE
    -DLIBYUV_DISABLE_NEON_DOTPROD
    -DLIBYUV_DISABLE_NEON_I8MM
    -DLIBYUV_DISABLE_SME
)

# Build libyuv as a static library
add_library(yuv STATIC ${LIBYUV_ALL_SOURCES})
target_include_directories(yuv PUBLIC ${LIBYUV_INCLUDE_DIR})

# ── yuv_java shared library ──────────────────────────────────────

add_library(yuv_java SHARED
    libyuv_jni.cpp
    bitmap_util.cpp
    yuv_util.cpp
)

target_include_directories(yuv_java PRIVATE
    ${LIBYUV_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(yuv_java
    yuv
    android
    jnigraphics
    log
)
