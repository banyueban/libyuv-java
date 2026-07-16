/**
 * libyuv_jni.cpp
 *
 * JNI bridge between Java (com.xxx.libyuv.YuvConverter) and native libyuv functions.
 *
 * Key design decisions:
 * - Uses AndroidBitmap_lockPixels to write directly into Bitmap pixels
 *   (no intermediate DirectByteBuffer, no Java-side copy — zero GC pressure)
 * - Uses Android420ToABGR / NV21ToABGR for correct color channel ordering
 *   (Android Bitmap ARGB_8888 is RGBA in memory; libyuv's ABGR output matches this)
 */

#include <jni.h>
#include <cstring>
#include <android/log.h>
#include <android/bitmap.h>

#include "libyuv.h"
#include "bitmap_util.h"
#include "yuv_util.h"

#define TAG "libyuv_jni"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

// ─── Helpers ────────────────────────────────────────────────────────

static void throwIllegalArgumentException(JNIEnv *env, const char *message) {
    jclass clazz = env->FindClass("java/lang/IllegalArgumentException");
    if (clazz != NULL) env->ThrowNew(clazz, message);
}

static void throwRuntimeException(JNIEnv *env, const char *message) {
    jclass clazz = env->FindClass("java/lang/RuntimeException");
    if (clazz != NULL) env->ThrowNew(clazz, message);
}

// ─── Bitmap lock/unlock helpers ─────────────────────────────────────

/**
 * Lock a Bitmap's pixel buffer and return the writeable pointer.
 * Returns NULL on failure (Java exception already thrown).
 */
static uint8_t* lockBitmapPixels(JNIEnv *env, jobject bitmap, AndroidBitmapInfo *outInfo) {
    if (AndroidBitmap_getInfo(env, bitmap, outInfo) < 0) {
        throwRuntimeException(env, "Failed to get Bitmap info");
        return NULL;
    }
    if (outInfo->format != ANDROID_BITMAP_FORMAT_RGBA_8888) {
        throwIllegalArgumentException(env, "Bitmap must be ARGB_8888");
        return NULL;
    }
    void *pixels = NULL;
    if (AndroidBitmap_lockPixels(env, bitmap, &pixels) < 0) {
        throwRuntimeException(env, "Failed to lock Bitmap pixels");
        return NULL;
    }
    return (uint8_t *) pixels;
}

static void unlockBitmapPixels(JNIEnv *env, jobject bitmap) {
    AndroidBitmap_unlockPixels(env, bitmap);
}

// ─── ImageProxy plane extraction ────────────────────────────────────

struct ImageProxyPlaneData {
    jobject buffer;
    void *directAddress;
    jlong capacity;
};

struct ImageProxyData {
    int width;
    int height;
    ImageProxyPlaneData planes[3];
    jint rowStride[3];
    jint pixelStride[3];
};

static bool extractImageProxyData(JNIEnv *env, jobject imageProxy, ImageProxyData *outData) {
    jclass imageProxyClass = env->GetObjectClass(imageProxy);
    if (imageProxyClass == NULL) return false;

    jmethodID getWidth  = env->GetMethodID(imageProxyClass, "getWidth", "()I");
    jmethodID getHeight = env->GetMethodID(imageProxyClass, "getHeight", "()I");
    jmethodID getPlanes = env->GetMethodID(imageProxyClass, "getPlanes",
            "()[Landroidx/camera/core/ImageProxy$PlaneProxy;");
    if (!getWidth || !getHeight || !getPlanes) {
        env->DeleteLocalRef(imageProxyClass);
        return false;
    }

    outData->width  = env->CallIntMethod(imageProxy, getWidth);
    outData->height = env->CallIntMethod(imageProxy, getHeight);

    jobjectArray planesArray = (jobjectArray) env->CallObjectMethod(imageProxy, getPlanes);
    if (planesArray == NULL) { env->DeleteLocalRef(imageProxyClass); return false; }

    jint planeCount = env->GetArrayLength(planesArray);

    jclass planeProxyClass = env->FindClass("androidx/camera/core/ImageProxy$PlaneProxy");
    if (planeProxyClass == NULL) {
        env->DeleteLocalRef(planesArray);
        env->DeleteLocalRef(imageProxyClass);
        return false;
    }

    jmethodID getBuffer      = env->GetMethodID(planeProxyClass, "getBuffer", "()Ljava/nio/ByteBuffer;");
    jmethodID getRowStride   = env->GetMethodID(planeProxyClass, "getRowStride", "()I");
    jmethodID getPixelStride = env->GetMethodID(planeProxyClass, "getPixelStride", "()I");

    int planesToExtract = planeCount < 3 ? planeCount : 3;
    for (int i = 0; i < planesToExtract; i++) {
        jobject planeProxy = env->GetObjectArrayElement(planesArray, i);
        if (planeProxy == NULL) continue;

        jobject buffer = env->CallObjectMethod(planeProxy, getBuffer);
        outData->planes[i].buffer = env->NewGlobalRef(buffer);
        outData->planes[i].directAddress = env->GetDirectBufferAddress(buffer);
        outData->planes[i].capacity     = env->GetDirectBufferCapacity(buffer);
        outData->rowStride[i]   = env->CallIntMethod(planeProxy, getRowStride);
        outData->pixelStride[i] = env->CallIntMethod(planeProxy, getPixelStride);

        env->DeleteLocalRef(buffer);
        env->DeleteLocalRef(planeProxy);
    }

    env->DeleteLocalRef(planeProxyClass);
    env->DeleteLocalRef(planesArray);
    env->DeleteLocalRef(imageProxyClass);
    return true;
}

static void releaseImageProxyData(JNIEnv *env, ImageProxyData *data) {
    for (int i = 0; i < 3; i++) {
        if (data->planes[i].buffer != NULL) {
            env->DeleteGlobalRef(data->planes[i].buffer);
            data->planes[i].buffer = NULL;
        }
    }
}

// ─── nativeImageProxyToBitmap ───────────────────────────────────────
// Writes directly into Bitmap pixels via AndroidBitmap_lockPixels

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeImageProxyToBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jobject imageProxy,
        jobject dstBitmap,
        jint rotation,
        jint scaleMode,
        jint mirror,
        jint outputWidth,
        jint outputHeight) {

    if (imageProxy == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "ImageProxy and dstBitmap must not be null");
        return;
    }

    // Lock destination Bitmap pixels (writing directly, no Java copy)
    AndroidBitmapInfo dstInfo;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &dstInfo);
    if (dstPixels == NULL) return;

    int dstWidth  = dstInfo.width;
    int dstHeight = dstInfo.height;

    // Extract ImageProxy plane data
    ImageProxyData imageData;
    memset(&imageData, 0, sizeof(imageData));

    if (!extractImageProxyData(env, imageProxy, &imageData)) {
        unlockBitmapPixels(env, dstBitmap);
        throwRuntimeException(env, "Failed to extract ImageProxy data");
        return;
    }

    int srcWidth  = imageData.width;
    int srcHeight = imageData.height;

    const uint8_t *srcY = (const uint8_t *) imageData.planes[0].directAddress;
    const uint8_t *srcU = (const uint8_t *) imageData.planes[1].directAddress;
    const uint8_t *srcV = (const uint8_t *) imageData.planes[2].directAddress;

    int srcStrideY  = imageData.rowStride[0];
    int srcStrideU  = imageData.rowStride[1];
    int srcStrideV  = imageData.rowStride[2];
    int srcPixelStrideUV = imageData.pixelStride[1];

    // Android Bitmap ARGB_8888 uses RGBA layout in memory.
    // libyuv's ABGR output is RGBA — matching Bitmap directly.
    // Using Android420ToABGR instead of Android420ToARGB fixes the R↔B swap.
    int ret = yuv_util_android420_to_abgr(
            srcY, srcStrideY,
            srcU, srcStrideU,
            srcV, srcStrideV,
            srcPixelStrideUV,
            srcWidth, srcHeight,
            dstPixels, dstInfo.stride,
            dstWidth, dstHeight,
            rotation, scaleMode, mirror,
            outputWidth, outputHeight);

    releaseImageProxyData(env, &imageData);
    unlockBitmapPixels(env, dstBitmap);

    if (ret < 0) {
        throwRuntimeException(env, "ImageProxy to Bitmap conversion failed");
    }
}

// ─── nativeNV21ToBitmap ─────────────────────────────────────────────
// Writes directly into Bitmap pixels via AndroidBitmap_lockPixels

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeNV21ToBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jbyteArray nv21,
        jint width,
        jint height,
        jobject dstBitmap,
        jint rotation,
        jint scaleMode,
        jint mirror,
        jint outputWidth,
        jint outputHeight) {

    if (nv21 == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "NV21 data and dstBitmap must not be null");
        return;
    }

    // Lock destination Bitmap pixels
    AndroidBitmapInfo dstInfo;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &dstInfo);
    if (dstPixels == NULL) return;

    int dstWidth  = dstInfo.width;
    int dstHeight = dstInfo.height;

    // Get NV21 source data
    jbyte *nv21Data = env->GetByteArrayElements(nv21, NULL);
    if (nv21Data == NULL) {
        unlockBitmapPixels(env, dstBitmap);
        throwRuntimeException(env, "Failed to get NV21 byte array");
        return;
    }

    // Use NV21ToABGR for correct R/B channel order with Android Bitmap
    int ret = yuv_util_nv21_to_abgr(
            (const uint8_t *) nv21Data,
            width, height,
            dstPixels, dstInfo.stride,
            dstWidth, dstHeight,
            rotation, scaleMode, mirror,
            outputWidth, outputHeight);

    env->ReleaseByteArrayElements(nv21, nv21Data, JNI_ABORT);
    unlockBitmapPixels(env, dstBitmap);

    if (ret < 0) {
        throwRuntimeException(env, "NV21 to Bitmap conversion failed");
    }
}

// ─── nativeImageProxyToNV21 ─────────────────────────────────────────

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeImageProxyToNV21(
        JNIEnv *env,
        jclass /* clazz */,
        jobject imageProxy) {

    if (imageProxy == NULL) {
        throwIllegalArgumentException(env, "ImageProxy must not be null");
        return NULL;
    }

    ImageProxyData imageData;
    memset(&imageData, 0, sizeof(imageData));
    if (!extractImageProxyData(env, imageProxy, &imageData)) {
        throwRuntimeException(env, "Failed to extract ImageProxy data");
        return NULL;
    }

    const uint8_t *srcY = (const uint8_t *) imageData.planes[0].directAddress;
    const uint8_t *srcU = (const uint8_t *) imageData.planes[1].directAddress;
    const uint8_t *srcV = (const uint8_t *) imageData.planes[2].directAddress;

    uint8_t *nv21Data = NULL;
    int nv21Size = 0;

    int ret = yuv_util_android420_to_nv21(
            srcY, imageData.rowStride[0],
            srcU, imageData.rowStride[1],
            srcV, imageData.rowStride[2],
            imageData.pixelStride[1],
            imageData.width, imageData.height,
            &nv21Data, &nv21Size);

    releaseImageProxyData(env, &imageData);

    if (ret < 0 || nv21Data == NULL) {
        throwRuntimeException(env, "ImageProxy to NV21 conversion failed");
        return NULL;
    }

    jbyteArray result = env->NewByteArray(nv21Size);
    if (result != NULL) {
        env->SetByteArrayRegion(result, 0, nv21Size, (const jbyte *) nv21Data);
    }
    delete[] nv21Data;
    return result;
}

// ─── nativeRotateNV21 ───────────────────────────────────────────────

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeRotateNV21(
        JNIEnv *env,
        jclass /* clazz */,
        jbyteArray nv21,
        jint width,
        jint height,
        jint rotation) {

    if (nv21 == NULL) {
        throwIllegalArgumentException(env, "NV21 data must not be null");
        return NULL;
    }

    jbyte *srcData = env->GetByteArrayElements(nv21, NULL);
    if (srcData == NULL) {
        throwRuntimeException(env, "Failed to get NV21 byte array");
        return NULL;
    }

    uint8_t *dstNv21 = NULL;
    int dstSize = 0;
    int ret = yuv_util_rotate_nv21(
            (const uint8_t *) srcData, width, height, rotation,
            &dstNv21, &dstSize);

    env->ReleaseByteArrayElements(nv21, srcData, JNI_ABORT);

    if (ret < 0 || dstNv21 == NULL) {
        throwRuntimeException(env, "NV21 rotation failed");
        return NULL;
    }

    jbyteArray result = env->NewByteArray(dstSize);
    if (result != NULL) {
        env->SetByteArrayRegion(result, 0, dstSize, (const jbyte *) dstNv21);
    }
    delete[] dstNv21;
    return result;
}

// ─── nativeCropBitmap ──────────────────────────────────────────────
// Writes directly into dst Bitmap pixels

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeCropBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jobject srcBitmap,
        jobject dstBitmap,
        jint cropX,
        jint cropY,
        jint cropW,
        jint cropH) {

    if (srcBitmap == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "Bitmaps must not be null");
        return;
    }

    AndroidBitmapInfo srcInfo, dstInfo;
    uint8_t *srcPixels = lockBitmapPixels(env, srcBitmap, &srcInfo);
    if (srcPixels == NULL) return;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &dstInfo);
    if (dstPixels == NULL) {
        unlockBitmapPixels(env, srcBitmap);
        return;
    }

    // Validate crop region
    if (cropX < 0 || cropY < 0
            || cropX + cropW > (int) srcInfo.width
            || cropY + cropH > (int) srcInfo.height) {
        unlockBitmapPixels(env, srcBitmap);
        unlockBitmapPixels(env, dstBitmap);
        throwIllegalArgumentException(env, "Crop region out of bitmap bounds");
        return;
    }

    // Copy rows from the source crop region into destination
    int bytesPerRow = cropW * 4;
    const uint8_t *srcRow = srcPixels + (cropY * srcInfo.stride) + (cropX * 4);
    uint8_t *dstRow = dstPixels;

    for (int row = 0; row < cropH; row++) {
        memcpy(dstRow, srcRow, bytesPerRow);
        srcRow += srcInfo.stride;
        dstRow += dstInfo.stride;
    }

    unlockBitmapPixels(env, srcBitmap);
    unlockBitmapPixels(env, dstBitmap);
}

// ─── nativeRotateBitmap ─────────────────────────────────────────────
// Writes directly into dst Bitmap pixels

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeRotateBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jobject srcBitmap,
        jobject dstBitmap,
        jint rotation) {

    if (srcBitmap == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "Bitmaps must not be null");
        return;
    }

    AndroidBitmapInfo srcInfo, dstInfo;
    uint8_t *srcPixels = lockBitmapPixels(env, srcBitmap, &srcInfo);
    if (srcPixels == NULL) return;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &dstInfo);
    if (dstPixels == NULL) {
        unlockBitmapPixels(env, srcBitmap);
        return;
    }

    libyuv::RotationMode mode;
    switch (rotation) {
        case 0:  mode = libyuv::kRotate0;   break;
        case 1:  mode = libyuv::kRotate90;  break;
        case 2:  mode = libyuv::kRotate180; break;
        case 3:  mode = libyuv::kRotate270; break;
        default: mode = libyuv::kRotate0;   break;
    }

    int ret = libyuv::ARGBRotate(
            srcPixels, srcInfo.stride,
            dstPixels, dstInfo.stride,
            srcInfo.width, srcInfo.height,
            mode);

    unlockBitmapPixels(env, srcBitmap);
    unlockBitmapPixels(env, dstBitmap);

    if (ret < 0) throwRuntimeException(env, "ARGBRotate failed");
}

// ─── nativeScaleBitmap ──────────────────────────────────────────────

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeScaleBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jobject srcBitmap,
        jobject dstBitmap,
        jint scaleMode) {

    if (srcBitmap == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "Bitmaps must not be null");
        return;
    }

    AndroidBitmapInfo srcInfo, dstInfo;
    uint8_t *srcPixels = lockBitmapPixels(env, srcBitmap, &srcInfo);
    if (srcPixels == NULL) return;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &dstInfo);
    if (dstPixels == NULL) {
        unlockBitmapPixels(env, srcBitmap);
        return;
    }

    libyuv::FilterMode filter;
    switch (scaleMode) {
        case 0:  filter = libyuv::kFilterNone;     break;
        case 1:  filter = libyuv::kFilterLinear;   break;
        case 2:  filter = libyuv::kFilterBilinear; break;
        case 3:  filter = libyuv::kFilterBox;      break;
        default: filter = libyuv::kFilterBilinear;  break;
    }

    int ret = libyuv::ARGBScale(
            srcPixels, srcInfo.stride,
            srcInfo.width, srcInfo.height,
            dstPixels, dstInfo.stride,
            dstInfo.width, dstInfo.height,
            filter);

    unlockBitmapPixels(env, srcBitmap);
    unlockBitmapPixels(env, dstBitmap);

    if (ret < 0) throwRuntimeException(env, "ARGBScale failed");
}

// ─── nativeMirrorBitmap ─────────────────────────────────────────────

extern "C"
JNIEXPORT void JNICALL
Java_com_xxx_libyuv_YuvConverter_nativeMirrorBitmap(
        JNIEnv *env,
        jclass /* clazz */,
        jobject srcBitmap,
        jobject dstBitmap,
        jint mirror) {

    if (srcBitmap == NULL || dstBitmap == NULL) {
        throwIllegalArgumentException(env, "Bitmaps must not be null");
        return;
    }

    AndroidBitmapInfo info;
    uint8_t *srcPixels = lockBitmapPixels(env, srcBitmap, &info);
    if (srcPixels == NULL) return;
    uint8_t *dstPixels = lockBitmapPixels(env, dstBitmap, &info);
    if (dstPixels == NULL) {
        unlockBitmapPixels(env, srcBitmap);
        return;
    }

    int width  = info.width;
    int height = info.height;
    int stride = info.stride;
    int ret = 0;

    switch (mirror) {
        case 0: // NONE
            memcpy(dstPixels, srcPixels, stride * height);
            break;
        case 1: // HORIZONTAL
            ret = libyuv::ARGBMirror(srcPixels, stride, dstPixels, stride, width, height);
            break;
        case 2: { // VERTICAL
            uint8_t *temp = new uint8_t[stride * height];
            ret = libyuv::ARGBRotate(srcPixels, stride, temp, stride,
                                     width, height, libyuv::kRotate180);
            if (ret == 0)
                ret = libyuv::ARGBMirror(temp, stride, dstPixels, stride, width, height);
            delete[] temp;
            break;
        }
        case 3: // BOTH
            ret = libyuv::ARGBRotate(srcPixels, stride, dstPixels, stride,
                                     width, height, libyuv::kRotate180);
            break;
        default:
            memcpy(dstPixels, srcPixels, stride * height);
            break;
    }

    unlockBitmapPixels(env, srcBitmap);
    unlockBitmapPixels(env, dstBitmap);

    if (ret < 0) throwRuntimeException(env, "ARGB mirror operation failed");
}
