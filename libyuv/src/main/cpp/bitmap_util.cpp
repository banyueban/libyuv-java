#include "bitmap_util.h"

#include <cstring>
#include <android/log.h>

#define TAG "bitmap_util"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

int bitmap_util_lock_pixels(JNIEnv *env, jobject bitmap, void **outPixels, AndroidBitmapInfo *outInfo) {
    if (env == NULL || bitmap == NULL || outPixels == NULL || outInfo == NULL) {
        LOGE("lock_pixels: invalid parameters");
        return -1;
    }

    int ret = AndroidBitmap_getInfo(env, bitmap, outInfo);
    if (ret < 0) {
        LOGE("AndroidBitmap_getInfo failed: %d", ret);
        return ret;
    }

    ret = AndroidBitmap_lockPixels(env, bitmap, outPixels);
    if (ret < 0) {
        LOGE("AndroidBitmap_lockPixels failed: %d", ret);
        return ret;
    }

    return 0;
}

int bitmap_util_unlock_pixels(JNIEnv *env, jobject bitmap) {
    if (env == NULL || bitmap == NULL) {
        LOGE("unlock_pixels: invalid parameters");
        return -1;
    }
    return AndroidBitmap_unlockPixels(env, bitmap);
}

jobject bitmap_util_create_bitmap(JNIEnv *env, int width, int height) {
    if (env == NULL || width <= 0 || height <= 0) {
        LOGE("create_bitmap: invalid parameters");
        return NULL;
    }

    // Find Bitmap class and createBitmap static method
    jclass bitmapClass = env->FindClass("android/graphics/Bitmap");
    if (bitmapClass == NULL) {
        LOGE("Failed to find Bitmap class");
        return NULL;
    }

    jmethodID createBitmapMethod = env->GetStaticMethodID(
            bitmapClass,
            "createBitmap",
            "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;"
    );
    if (createBitmapMethod == NULL) {
        LOGE("Failed to find Bitmap.createBitmap method");
        env->DeleteLocalRef(bitmapClass);
        return NULL;
    }

    // Get Bitmap.Config.ARGB_8888
    jclass configClass = env->FindClass("android/graphics/Bitmap$Config");
    if (configClass == NULL) {
        LOGE("Failed to find Bitmap$Config class");
        env->DeleteLocalRef(bitmapClass);
        return NULL;
    }

    jfieldID argb8888Field = env->GetStaticFieldID(configClass, "ARGB_8888", "Landroid/graphics/Bitmap$Config;");
    if (argb8888Field == NULL) {
        LOGE("Failed to find ARGB_8888 field");
        env->DeleteLocalRef(configClass);
        env->DeleteLocalRef(bitmapClass);
        return NULL;
    }

    jobject config = env->GetStaticObjectField(configClass, argb8888Field);

    jobject bitmap = env->CallStaticObjectMethod(bitmapClass, createBitmapMethod, width, height, config);

    env->DeleteLocalRef(configClass);
    env->DeleteLocalRef(bitmapClass);

    if (bitmap == NULL) {
        LOGE("Failed to create Bitmap");
    }

    return bitmap;
}

int bitmap_util_copy_to_bitmap(JNIEnv *env, jobject bitmap, const void *data, int dataSize) {
    if (env == NULL || bitmap == NULL || data == NULL || dataSize <= 0) {
        LOGE("copy_to_bitmap: invalid parameters");
        return -1;
    }

    void *pixels = NULL;
    AndroidBitmapInfo info;
    int ret = bitmap_util_lock_pixels(env, bitmap, &pixels, &info);
    if (ret < 0) {
        return ret;
    }

    int copySize = dataSize < info.height * info.stride ? dataSize : info.height * info.stride;
    memcpy(pixels, data, copySize);

    bitmap_util_unlock_pixels(env, bitmap);
    return 0;
}

int bitmap_util_copy_from_bitmap(JNIEnv *env, jobject bitmap, void *outData, int dataSize) {
    if (env == NULL || bitmap == NULL || outData == NULL || dataSize <= 0) {
        LOGE("copy_from_bitmap: invalid parameters");
        return -1;
    }

    void *pixels = NULL;
    AndroidBitmapInfo info;
    int ret = bitmap_util_lock_pixels(env, bitmap, &pixels, &info);
    if (ret < 0) {
        return ret;
    }

    int copySize = dataSize < info.height * info.stride ? dataSize : info.height * info.stride;
    memcpy(outData, pixels, copySize);

    bitmap_util_unlock_pixels(env, bitmap);
    return 0;
}
