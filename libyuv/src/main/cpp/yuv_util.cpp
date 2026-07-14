#include "yuv_util.h"

#include <cstdlib>
#include <cstring>
#include <android/log.h>

#include "libyuv.h"

#define TAG "yuv_util"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

// ─── Helpers ────────────────────────────────────────────────────────

static inline libyuv::RotationMode toRotationMode(int rotation) {
    switch (rotation) {
        case 0:  return libyuv::kRotate0;
        case 1:  return libyuv::kRotate90;
        case 2:  return libyuv::kRotate180;
        case 3:  return libyuv::kRotate270;
        default: return libyuv::kRotate0;
    }
}

static inline libyuv::FilterMode toFilterMode(int scaleMode) {
    switch (scaleMode) {
        case 0:  return libyuv::kFilterNone;
        case 1:  return libyuv::kFilterLinear;
        case 2:  return libyuv::kFilterBilinear;
        case 3:  return libyuv::kFilterBox;
        default: return libyuv::kFilterBilinear;
    }
}

void yuv_util_get_rotated_size(int src_width, int src_height, int rotation,
                                int *out_width, int *out_height) {
    if (rotation == 1 || rotation == 3) { // 90 or 270
        *out_width = src_height;
        *out_height = src_width;
    } else {
        *out_width = src_width;
        *out_height = src_height;
    }
}

// ─── Android420 → ARGB (with pipeline) ──────────────────────────────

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
        int output_width, int output_height) {

    // Determine intermediate dimensions after rotation
    int rotated_width, rotated_height;
    yuv_util_get_rotated_size(src_width, src_height, rotation, &rotated_width, &rotated_height);

    // Determine output dimensions
    int final_width = (output_width > 0) ? output_width : rotated_width;
    int final_height = (output_height > 0) ? output_height : rotated_height;

    int ret;

    // Step 1: Android420ToARGB
    int argb_stride = src_width * 4;
    int argb_size = argb_stride * src_height;
    uint8_t *argb_temp = new uint8_t[argb_size];

    if (src_pixel_stride_uv == 1) {
        // Planar format (I420-like)
        ret = libyuv::Android420ToARGB(
                src_y, src_stride_y,
                src_u, src_stride_u,
                src_v, src_stride_v,
                src_pixel_stride_uv,
                argb_temp, argb_stride,
                src_width, src_height);
    } else {
        // Semi-planar or interleaved
        ret = libyuv::Android420ToARGB(
                src_y, src_stride_y,
                src_u, src_stride_u,
                src_v, src_stride_v,
                src_pixel_stride_uv,
                argb_temp, argb_stride,
                src_width, src_height);
    }

    if (ret < 0) {
        LOGE("Android420ToARGB failed: %d", ret);
        delete[] argb_temp;
        return ret;
    }

    // Step 2: Rotate (optional)
    uint8_t *rotated_argb = NULL;
    if (rotation != 0) {
        int rotate_dst_stride = rotated_width * 4;
        int rotate_dst_size = rotate_dst_stride * rotated_height;
        rotated_argb = new uint8_t[rotate_dst_size];

        ret = libyuv::ARGBRotate(
                argb_temp, argb_stride,
                rotated_argb, rotate_dst_stride,
                src_width, src_height,
                toRotationMode(rotation));

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBRotate failed: %d", ret);
            delete[] rotated_argb;
            return ret;
        }

        argb_temp = rotated_argb;
        argb_stride = rotate_dst_stride;
        src_width = rotated_width;
        src_height = rotated_height;
    }

    // Step 3: Scale (optional)
    uint8_t *scaled_argb = NULL;
    if (output_width > 0 && output_height > 0 &&
        (src_width != final_width || src_height != final_height)) {

        int scale_dst_stride = final_width * 4;
        int scale_dst_size = scale_dst_stride * final_height;
        scaled_argb = new uint8_t[scale_dst_size];

        ret = libyuv::ARGBScale(
                argb_temp, argb_stride,
                src_width, src_height,
                scaled_argb, scale_dst_stride,
                final_width, final_height,
                toFilterMode(scale_mode));

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBScale failed: %d", ret);
            delete[] scaled_argb;
            return ret;
        }

        argb_temp = scaled_argb;
        argb_stride = scale_dst_stride;
        src_width = final_width;
        src_height = final_height;
    }

    // Step 4: Mirror (optional)
    if (mirror != 0) {
        int mirror_stride = src_width * 4;
        int mirror_size = mirror_stride * src_height;
        uint8_t *mirrored_argb = new uint8_t[mirror_size];

        if (mirror == 1) { // HORIZONTAL only
            ret = libyuv::ARGBMirror(argb_temp, argb_stride,
                                     mirrored_argb, mirror_stride,
                                     src_width, src_height);
        } else if (mirror == 2) { // VERTICAL only
            // libyuv doesn't have a single vertical-only mirror for ARGB;
            // Use ARGBRotate(180) + ARGBMirror as a workaround
            uint8_t *temp = new uint8_t[mirror_size];
            ret = libyuv::ARGBRotate(argb_temp, argb_stride,
                                     temp, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
            if (ret == 0) {
                ret = libyuv::ARGBMirror(temp, mirror_stride,
                                         mirrored_argb, mirror_stride,
                                         src_width, src_height);
            }
            delete[] temp;
        } else if (mirror == 3) { // BOTH
            // ARGBRotate(180) achieves both horizontal and vertical flip
            ret = libyuv::ARGBRotate(argb_temp, argb_stride,
                                     mirrored_argb, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
        } else {
            ret = 0;
        }

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("Mirror operation failed: %d", ret);
            delete[] mirrored_argb;
            return ret;
        }

        argb_temp = mirrored_argb;
        argb_stride = mirror_stride;
    }

    // Step 5: Copy result to destination buffer
    int copy_size = final_width * final_height * 4;
    if (argb_stride == dst_stride_argb && argb_stride == final_width * 4) {
        // Contiguous, can do single memcpy
        memcpy(dst_argb, argb_temp, copy_size);
    } else {
        // Copy row by row
        int row_size = final_width * 4;
        uint8_t *dst_row = dst_argb;
        const uint8_t *src_row = argb_temp;
        for (int y = 0; y < final_height; y++) {
            memcpy(dst_row, src_row, row_size);
            dst_row += dst_stride_argb;
            src_row += argb_stride;
        }
    }

    delete[] argb_temp;
    return 0;
}

// ─── NV21 → ARGB (with pipeline) ────────────────────────────────────

int yuv_util_nv21_to_argb(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        uint8_t *dst_argb, int dst_stride_argb,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height) {

    int ret;
    int y_size = src_width * src_height;
    const uint8_t *src_y = src_nv21;
    const uint8_t *src_vu = src_nv21 + y_size;

    // Step 1: NV21ToARGB
    int argb_stride = src_width * 4;
    int argb_size = argb_stride * src_height;
    uint8_t *argb_temp = new uint8_t[argb_size];

    ret = libyuv::NV21ToARGB(
            src_y, src_width,
            src_vu, src_width,
            argb_temp, argb_stride,
            src_width, src_height);

    if (ret < 0) {
        LOGE("NV21ToARGB failed: %d", ret);
        delete[] argb_temp;
        return ret;
    }

    // Step 2: Rotate (optional)
    // Determine rotated dimensions
    int rotated_width, rotated_height;
    yuv_util_get_rotated_size(src_width, src_height, rotation, &rotated_width, &rotated_height);

    uint8_t *rotated_argb = NULL;
    if (rotation != 0) {
        int rotate_dst_stride = rotated_width * 4;
        int rotate_dst_size = rotate_dst_stride * rotated_height;
        rotated_argb = new uint8_t[rotate_dst_size];

        ret = libyuv::ARGBRotate(
                argb_temp, argb_stride,
                rotated_argb, rotate_dst_stride,
                src_width, src_height,
                toRotationMode(rotation));

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBRotate failed: %d", ret);
            delete[] rotated_argb;
            return ret;
        }

        argb_temp = rotated_argb;
        argb_stride = rotate_dst_stride;
        src_width = rotated_width;
        src_height = rotated_height;
    }

    // Step 3: Scale (optional)
    int final_width = (output_width > 0) ? output_width : src_width;
    int final_height = (output_height > 0) ? output_height : src_height;

    uint8_t *scaled_argb = NULL;
    if (output_width > 0 && output_height > 0 &&
        (src_width != final_width || src_height != final_height)) {

        int scale_dst_stride = final_width * 4;
        int scale_dst_size = scale_dst_stride * final_height;
        scaled_argb = new uint8_t[scale_dst_size];

        ret = libyuv::ARGBScale(
                argb_temp, argb_stride,
                src_width, src_height,
                scaled_argb, scale_dst_stride,
                final_width, final_height,
                toFilterMode(scale_mode));

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBScale failed: %d", ret);
            delete[] scaled_argb;
            return ret;
        }

        argb_temp = scaled_argb;
        argb_stride = scale_dst_stride;
        src_width = final_width;
        src_height = final_height;
    }

    // Step 4: Mirror (optional)
    if (mirror != 0) {
        int mirror_stride = src_width * 4;
        int mirror_size = mirror_stride * src_height;
        uint8_t *mirrored_argb = new uint8_t[mirror_size];

        if (mirror == 1) {
            ret = libyuv::ARGBMirror(argb_temp, argb_stride,
                                     mirrored_argb, mirror_stride,
                                     src_width, src_height);
        } else if (mirror == 2) {
            uint8_t *temp = new uint8_t[mirror_size];
            ret = libyuv::ARGBRotate(argb_temp, argb_stride,
                                     temp, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
            if (ret == 0) {
                ret = libyuv::ARGBMirror(temp, mirror_stride,
                                         mirrored_argb, mirror_stride,
                                         src_width, src_height);
            }
            delete[] temp;
        } else if (mirror == 3) {
            ret = libyuv::ARGBRotate(argb_temp, argb_stride,
                                     mirrored_argb, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
        }

        delete[] argb_temp;
        argb_temp = NULL;

        if (ret < 0) {
            LOGE("Mirror operation failed: %d", ret);
            delete[] mirrored_argb;
            return ret;
        }

        argb_temp = mirrored_argb;
        argb_stride = mirror_stride;
    }

    // Step 5: Copy to destination
    int copy_size = final_width * final_height * 4;
    if (argb_stride == dst_stride_argb && argb_stride == final_width * 4) {
        memcpy(dst_argb, argb_temp, copy_size);
    } else {
        int row_size = final_width * 4;
        uint8_t *dst_row = dst_argb;
        const uint8_t *src_row = argb_temp;
        for (int y = 0; y < final_height; y++) {
            memcpy(dst_row, src_row, row_size);
            dst_row += dst_stride_argb;
            src_row += argb_stride;
        }
    }

    delete[] argb_temp;
    return 0;
}

// ─── Android420 → ABGR (with pipeline) ────────────────────────────
// Output matches Android Bitmap ARGB_8888 byte order (RGBA)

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
        int output_width, int output_height) {

    int rotated_width, rotated_height;
    yuv_util_get_rotated_size(src_width, src_height, rotation, &rotated_width, &rotated_height);

    int final_width = (output_width > 0) ? output_width : rotated_width;
    int final_height = (output_height > 0) ? output_height : rotated_height;

    int ret;

    // Step 1: Android420ToABGR (output is RGBA → matches Android Bitmap)
    int abgr_stride = src_width * 4;
    int abgr_size = abgr_stride * src_height;
    uint8_t *abgr_temp = new uint8_t[abgr_size];

    ret = libyuv::Android420ToABGR(
            src_y, src_stride_y,
            src_u, src_stride_u,
            src_v, src_stride_v,
            src_pixel_stride_uv,
            abgr_temp, abgr_stride,
            src_width, src_height);

    if (ret < 0) {
        LOGE("Android420ToABGR failed: %d", ret);
        delete[] abgr_temp;
        return ret;
    }

    // Step 2: Rotate (optional) — ARGBRotate works for any 4-byte/pixel layout
    uint8_t *rotated_abgr = NULL;
    if (rotation != 0) {
        int rotate_dst_stride = rotated_width * 4;
        int rotate_dst_size = rotate_dst_stride * rotated_height;
        rotated_abgr = new uint8_t[rotate_dst_size];

        ret = libyuv::ARGBRotate(
                abgr_temp, abgr_stride,
                rotated_abgr, rotate_dst_stride,
                src_width, src_height,
                toRotationMode(rotation));

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBRotate failed: %d", ret);
            delete[] rotated_abgr;
            return ret;
        }

        abgr_temp = rotated_abgr;
        abgr_stride = rotate_dst_stride;
        src_width = rotated_width;
        src_height = rotated_height;
    }

    // Step 3: Scale (optional)
    uint8_t *scaled_abgr = NULL;
    if (output_width > 0 && output_height > 0 &&
        (src_width != final_width || src_height != final_height)) {

        int scale_dst_stride = final_width * 4;
        int scale_dst_size = scale_dst_stride * final_height;
        scaled_abgr = new uint8_t[scale_dst_size];

        ret = libyuv::ARGBScale(
                abgr_temp, abgr_stride,
                src_width, src_height,
                scaled_abgr, scale_dst_stride,
                final_width, final_height,
                toFilterMode(scale_mode));

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBScale failed: %d", ret);
            delete[] scaled_abgr;
            return ret;
        }

        abgr_temp = scaled_abgr;
        abgr_stride = scale_dst_stride;
        src_width = final_width;
        src_height = final_height;
    }

    // Step 4: Mirror (optional)
    if (mirror != 0) {
        int mirror_stride = src_width * 4;
        int mirror_size = mirror_stride * src_height;
        uint8_t *mirrored_abgr = new uint8_t[mirror_size];

        if (mirror == 1) {
            ret = libyuv::ARGBMirror(abgr_temp, abgr_stride,
                                     mirrored_abgr, mirror_stride,
                                     src_width, src_height);
        } else if (mirror == 2) {
            uint8_t *temp = new uint8_t[mirror_size];
            ret = libyuv::ARGBRotate(abgr_temp, abgr_stride,
                                     temp, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
            if (ret == 0) {
                ret = libyuv::ARGBMirror(temp, mirror_stride,
                                         mirrored_abgr, mirror_stride,
                                         src_width, src_height);
            }
            delete[] temp;
        } else if (mirror == 3) {
            ret = libyuv::ARGBRotate(abgr_temp, abgr_stride,
                                     mirrored_abgr, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
        }

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("Mirror operation failed: %d", ret);
            delete[] mirrored_abgr;
            return ret;
        }

        abgr_temp = mirrored_abgr;
        abgr_stride = mirror_stride;
    }

    // Step 5: Copy to destination
    int copy_size = final_width * final_height * 4;
    if (abgr_stride == dst_stride_abgr && abgr_stride == final_width * 4) {
        memcpy(dst_abgr, abgr_temp, copy_size);
    } else {
        int row_size = final_width * 4;
        uint8_t *dst_row = dst_abgr;
        const uint8_t *src_row = abgr_temp;
        for (int y = 0; y < final_height; y++) {
            memcpy(dst_row, src_row, row_size);
            dst_row += dst_stride_abgr;
            src_row += abgr_stride;
        }
    }

    delete[] abgr_temp;
    return 0;
}

// ─── NV21 → ABGR (with pipeline) ───────────────────────────────────
// Output matches Android Bitmap ARGB_8888 byte order (RGBA)

int yuv_util_nv21_to_abgr(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        uint8_t *dst_abgr, int dst_stride_abgr,
        int dst_width, int dst_height,
        int rotation,
        int scale_mode,
        int mirror,
        int output_width, int output_height) {

    int ret;
    int y_size = src_width * src_height;
    const uint8_t *src_y = src_nv21;
    const uint8_t *src_vu = src_nv21 + y_size;

    // Step 1: NV21ToABGR (output is RGBA → matches Android Bitmap)
    int abgr_stride = src_width * 4;
    int abgr_size = abgr_stride * src_height;
    uint8_t *abgr_temp = new uint8_t[abgr_size];

    ret = libyuv::NV21ToABGR(
            src_y, src_width,
            src_vu, src_width,
            abgr_temp, abgr_stride,
            src_width, src_height);

    if (ret < 0) {
        LOGE("NV21ToABGR failed: %d", ret);
        delete[] abgr_temp;
        return ret;
    }

    // Step 2: Rotate (optional)
    int rotated_width, rotated_height;
    yuv_util_get_rotated_size(src_width, src_height, rotation, &rotated_width, &rotated_height);

    uint8_t *rotated_abgr = NULL;
    if (rotation != 0) {
        int rotate_dst_stride = rotated_width * 4;
        int rotate_dst_size = rotate_dst_stride * rotated_height;
        rotated_abgr = new uint8_t[rotate_dst_size];

        ret = libyuv::ARGBRotate(
                abgr_temp, abgr_stride,
                rotated_abgr, rotate_dst_stride,
                src_width, src_height,
                toRotationMode(rotation));

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBRotate failed: %d", ret);
            delete[] rotated_abgr;
            return ret;
        }

        abgr_temp = rotated_abgr;
        abgr_stride = rotate_dst_stride;
        src_width = rotated_width;
        src_height = rotated_height;
    }

    // Step 3: Scale (optional)
    int final_width = (output_width > 0) ? output_width : src_width;
    int final_height = (output_height > 0) ? output_height : src_height;

    uint8_t *scaled_abgr = NULL;
    if (output_width > 0 && output_height > 0 &&
        (src_width != final_width || src_height != final_height)) {

        int scale_dst_stride = final_width * 4;
        int scale_dst_size = scale_dst_stride * final_height;
        scaled_abgr = new uint8_t[scale_dst_size];

        ret = libyuv::ARGBScale(
                abgr_temp, abgr_stride,
                src_width, src_height,
                scaled_abgr, scale_dst_stride,
                final_width, final_height,
                toFilterMode(scale_mode));

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("ARGBScale failed: %d", ret);
            delete[] scaled_abgr;
            return ret;
        }

        abgr_temp = scaled_abgr;
        abgr_stride = scale_dst_stride;
        src_width = final_width;
        src_height = final_height;
    }

    // Step 4: Mirror (optional)
    if (mirror != 0) {
        int mirror_stride = src_width * 4;
        int mirror_size = mirror_stride * src_height;
        uint8_t *mirrored_abgr = new uint8_t[mirror_size];

        if (mirror == 1) {
            ret = libyuv::ARGBMirror(abgr_temp, abgr_stride,
                                     mirrored_abgr, mirror_stride,
                                     src_width, src_height);
        } else if (mirror == 2) {
            uint8_t *temp = new uint8_t[mirror_size];
            ret = libyuv::ARGBRotate(abgr_temp, abgr_stride,
                                     temp, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
            if (ret == 0) {
                ret = libyuv::ARGBMirror(temp, mirror_stride,
                                         mirrored_abgr, mirror_stride,
                                         src_width, src_height);
            }
            delete[] temp;
        } else if (mirror == 3) {
            ret = libyuv::ARGBRotate(abgr_temp, abgr_stride,
                                     mirrored_abgr, mirror_stride,
                                     src_width, src_height,
                                     libyuv::kRotate180);
        }

        delete[] abgr_temp;
        abgr_temp = NULL;

        if (ret < 0) {
            LOGE("Mirror operation failed: %d", ret);
            delete[] mirrored_abgr;
            return ret;
        }

        abgr_temp = mirrored_abgr;
        abgr_stride = mirror_stride;
    }

    // Step 5: Copy to destination
    int copy_size = final_width * final_height * 4;
    if (abgr_stride == dst_stride_abgr && abgr_stride == final_width * 4) {
        memcpy(dst_abgr, abgr_temp, copy_size);
    } else {
        int row_size = final_width * 4;
        uint8_t *dst_row = dst_abgr;
        const uint8_t *src_row = abgr_temp;
        for (int y = 0; y < final_height; y++) {
            memcpy(dst_row, src_row, row_size);
            dst_row += dst_stride_abgr;
            src_row += abgr_stride;
        }
    }

    delete[] abgr_temp;
    return 0;
}

int yuv_util_android420_to_nv21(
        const uint8_t *src_y, int src_stride_y,
        const uint8_t *src_u, int src_stride_u,
        const uint8_t *src_v, int src_stride_v,
        int src_pixel_stride_uv,
        int src_width, int src_height,
        uint8_t **out_nv21, int *out_size) {

    int y_size = src_width * src_height;
    int vu_size = (src_width * src_height) / 2;
    int total_size = y_size + vu_size;

    uint8_t *nv21 = new uint8_t[total_size];
    uint8_t *dst_y = nv21;
    uint8_t *dst_vu = nv21 + y_size;

    int ret;

    if (src_pixel_stride_uv == 1) {
        // Planar: convert I420 to NV21 directly
        // Copy Y plane
        if (src_stride_y == src_width) {
            memcpy(dst_y, src_y, y_size);
        } else {
            for (int row = 0; row < src_height; row++) {
                memcpy(dst_y + row * src_width, src_y + row * src_stride_y, src_width);
            }
        }

        // Convert I420 UV to NV21 VU interleaved
        ret = libyuv::I420ToNV21(
                src_y, src_stride_y,
                src_u, src_stride_u,
                src_v, src_stride_v,
                dst_y, src_width,
                dst_vu, src_width,
                src_width, src_height);
    } else {
        // Semi-planar (pixelStride=2): use ConvertToI420 then to NV21
        int half_width = (src_width + 1) / 2;
        int i420_y_stride = src_width;
        int i420_u_stride = half_width;
        int i420_v_stride = half_width;

        int i420_y_size = i420_y_stride * src_height;
        int i420_u_size = i420_u_stride * ((src_height + 1) / 2);
        int i420_v_size = i420_v_stride * ((src_height + 1) / 2);

        uint8_t *i420_y = new uint8_t[i420_y_size];
        uint8_t *i420_u = new uint8_t[i420_u_size];
        uint8_t *i420_v = new uint8_t[i420_v_size];

        ret = libyuv::Android420ToI420(
                src_y, src_stride_y,
                src_u, src_stride_u,
                src_v, src_stride_v,
                src_pixel_stride_uv,
                i420_y, i420_y_stride,
                i420_u, i420_u_stride,
                i420_v, i420_v_stride,
                src_width, src_height);

        if (ret == 0) {
            ret = libyuv::I420ToNV21(
                    i420_y, i420_y_stride,
                    i420_u, i420_u_stride,
                    i420_v, i420_v_stride,
                    dst_y, src_width,
                    dst_vu, src_width,
                    src_width, src_height);
        }

        delete[] i420_y;
        delete[] i420_u;
        delete[] i420_v;
    }

    if (ret < 0) {
        LOGE("Android420ToNV21 conversion failed: %d", ret);
        delete[] nv21;
        return ret;
    }

    *out_nv21 = nv21;
    *out_size = total_size;
    return 0;
}

// ─── Rotate NV21 ────────────────────────────────────────────────────

int yuv_util_rotate_nv21(
        const uint8_t *src_nv21,
        int src_width, int src_height,
        int rotation,
        uint8_t **out_nv21, int *out_size) {

    // If no rotation, just copy
    if (rotation == 0) {
        int size = src_width * src_height + (src_width * src_height) / 2;
        *out_nv21 = new uint8_t[size];
        memcpy(*out_nv21, src_nv21, size);
        *out_size = size;
        return 0;
    }

    int y_size = src_width * src_height;
    const uint8_t *src_y = src_nv21;
    const uint8_t *src_vu = src_nv21 + y_size;

    // Calculate output dimensions
    int dst_width, dst_height;
    yuv_util_get_rotated_size(src_width, src_height, rotation, &dst_width, &dst_height);

    int dst_y_size = dst_width * dst_height;
    int dst_vu_size = (dst_width * dst_height) / 2;
    int total_size = dst_y_size + dst_vu_size;

    uint8_t *dst_nv21 = new uint8_t[total_size];
    uint8_t *dst_y = dst_nv21;
    uint8_t *dst_vu = dst_nv21 + dst_y_size;

    // libyuv doesn't have a direct NV21Rotate; use NV21→I420→rotate→NV21 pipeline
    int half_width = (src_width + 1) / 2;
    int half_height = (src_height + 1) / 2;

    // Allocate temporary I420 buffers
    int i420_y_size = src_width * src_height;
    int i420_u_size = half_width * half_height;
    int i420_v_size = half_width * half_height;

    uint8_t *i420_y = new uint8_t[i420_y_size];
    uint8_t *i420_u = new uint8_t[i420_u_size];
    uint8_t *i420_v = new uint8_t[i420_v_size];

    // Step 1: NV21 → I420
    int ret = libyuv::NV21ToI420(
            src_y, src_width,
            src_vu, src_width,
            i420_y, src_width,
            i420_u, half_width,
            i420_v, half_width,
            src_width, src_height);

    if (ret == 0) {
        // Step 2: I420 rotate
        int dst_half_width = (dst_width + 1) / 2;
        int dst_half_height = (dst_height + 1) / 2;

        int rot_y_size = dst_width * dst_height;
        int rot_u_size = dst_half_width * dst_half_height;
        int rot_v_size = dst_half_width * dst_half_height;

        uint8_t *rot_y = new uint8_t[rot_y_size];
        uint8_t *rot_u = new uint8_t[rot_u_size];
        uint8_t *rot_v = new uint8_t[rot_v_size];

        ret = libyuv::I420Rotate(
                i420_y, src_width,
                i420_u, half_width,
                i420_v, half_width,
                rot_y, dst_width,
                rot_u, dst_half_width,
                rot_v, dst_half_width,
                src_width, src_height,
                toRotationMode(rotation));

        if (ret == 0) {
            // Step 3: I420 → NV21
            ret = libyuv::I420ToNV21(
                    rot_y, dst_width,
                    rot_u, dst_half_width,
                    rot_v, dst_half_width,
                    dst_y, dst_width,
                    dst_vu, dst_width,
                    dst_width, dst_height);
        }

        delete[] rot_y;
        delete[] rot_u;
        delete[] rot_v;
    }

    delete[] i420_y;
    delete[] i420_u;
    delete[] i420_v;

    if (ret < 0) {
        LOGE("NV21 rotate pipeline failed: %d", ret);
        delete[] dst_nv21;
        return ret;
    }

    *out_nv21 = dst_nv21;
    *out_size = total_size;
    return 0;
}
