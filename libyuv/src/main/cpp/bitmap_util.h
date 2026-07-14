#ifndef BITMAP_UTIL_H
#define BITMAP_UTIL_H

#include <jni.h>
#include <android/bitmap.h>

/**
 * Lock an Android Bitmap's pixels in native code and return the data pointer.
 * Returns 0 on success, negative on failure.
 */
int bitmap_util_lock_pixels(JNIEnv *env, jobject bitmap, void **outPixels, AndroidBitmapInfo *outInfo);

/**
 * Unlock an Android Bitmap's pixels after modification.
 * Returns 0 on success, negative on failure.
 */
int bitmap_util_unlock_pixels(JNIEnv *env, jobject bitmap);

/**
 * Create a new Android Bitmap with ARGB_8888 config and specified dimensions.
 * Returns a local reference to the Bitmap, or NULL on failure.
 */
jobject bitmap_util_create_bitmap(JNIEnv *env, int width, int height);

/**
 * Copy pixel data from a native buffer into a Bitmap.
 * Handles locking, memcpy, and unlocking transparently.
 * Returns 0 on success, negative on failure.
 */
int bitmap_util_copy_to_bitmap(JNIEnv *env, jobject bitmap, const void *data, int dataSize);

/**
 * Extract pixel data from a Bitmap into a pre-allocated buffer.
 * Returns 0 on success, negative on failure.
 */
int bitmap_util_copy_from_bitmap(JNIEnv *env, jobject bitmap, void *outData, int dataSize);

/**
 * Get the required buffer size for a Bitmap of given dimensions.
 */
static inline int bitmap_util_get_buffer_size(int width, int height) {
    return width * height * 4; // ARGB_8888
}

#endif // BITMAP_UTIL_H
