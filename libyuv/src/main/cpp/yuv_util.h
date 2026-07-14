#ifndef YUV_UTIL_H
#define YUV_UTIL_H

#include <jni.h>
#include <cstdint>

/**
 * YUV conversion utility functions.
 * These are the internal pipeline functions that chain libyuv operations together.
 */

/**
 * Convert Android 420 (YUV_420_888) planes to ARGB, with optional rotate/scale/mirror.
 *
 * NOTE: libyuv's ARGB output is BGRA in memory. For Android Bitmap (which is RGBA),
 * prefer yuv_util_android420_to_abgr() to avoid R↔B channel swap.
 */
int yuv_util_android420_to_argb(
        const uint8_t *src_y, int src_stride_y,
        const uint8_t *src_u, int src_stride_u,
        const uint8_t *src_v, int src_stride_v,
        int src_pixel_stride_uv,
        int src_width, int src_height,
        uint8_t *dst_argb, int dst_stride_argb,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height
);

/**
 * Convert Android 420 (YUV_420_888) planes to ABGR, with optional rotate/scale/mirror.
 *
 * libyuv's ABGR output is RGBA in memory, which matches Android Bitmap ARGB_8888.
 * This is the recommended function for ImageProxy → Bitmap conversion.
 */
int yuv_util_android420_to_abgr(
        const uint8_t *src_y, int src_stride_y,
        const uint8_t *src_u, int src_stride_u,
        const uint8_t *src_v, int src_stride_v,
        int src_pixel_stride_uv,
        int src_width, int src_height,
        uint8_t *dst_abgr, int dst_stride_abgr,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height
);

/**
 * Convert NV21 data to ARGB, with optional rotate/scale/mirror.
 *
 * NOTE: libyuv's ARGB output is BGRA in memory. For Android Bitmap (which is RGBA),
 * prefer yuv_util_nv21_to_abgr() to avoid R↔B channel swap.
 */
int yuv_util_nv21_to_argb(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        uint8_t *dst_argb, int dst_stride_argb,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height
);

/**
 * Convert NV21 data to ABGR, with optional rotate/scale/mirror.
 *
 * libyuv's ABGR output is RGBA in memory, which matches Android Bitmap ARGB_8888.
 * This is the recommended function for NV21 → Bitmap conversion.
 */
int yuv_util_nv21_to_abgr(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        uint8_t *dst_abgr, int dst_stride_abgr,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height
);

/**
 * Convert Android 420 planes to NV21 byte array.
 *
 * The caller must free the returned buffer using delete[].
 *
 * @param src_y           Y plane data
 * @param src_stride_y    Y row stride
 * @param src_u           U plane data
 * @param src_stride_u    U row stride
 * @param src_v           V plane data
 * @param src_stride_v    V row stride
 * @param src_pixel_stride_uv  UV pixel stride
 * @param src_width       source width
 * @param src_height      source height
 * @param out_nv21        output NV21 buffer (allocated by this function)
 * @param out_size        output NV21 buffer size
 * @return 0 on success, negative on failure
 */
int yuv_util_android420_to_nv21(
        const uint8_t *src_y, int src_stride_y,
        const uint8_t *src_u, int src_stride_u,
        const uint8_t *src_v, int src_stride_v,
        int src_pixel_stride_uv,
        int src_width, int src_height,
        uint8_t **out_nv21, int *out_size
);

/**
 * Rotate NV21 data.
 *
 * The caller must free the returned buffer using delete[].
 *
 * @param src_nv21   source NV21
 * @param src_width  source width
 * @param src_height source height
 * @param rotation   rotation mode
 * @param out_nv21   output NV21 (allocated by this function)
 * @param out_size   output size
 * @return 0 on success, negative on failure
 */
int yuv_util_rotate_nv21(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        int rotation,
        uint8_t **out_nv21, int *out_size
);

/**
 * Compute output dimensions after applying rotation.
 */
void yuv_util_get_rotated_size(int src_width, int src_height, int rotation,
                                int *out_width, int *out_height);

#endif // YUV_UTIL_H
