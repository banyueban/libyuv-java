package com.xxx.libyuv;

import android.graphics.Bitmap;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.camera.core.ImageProxy;

import java.nio.ByteBuffer;

/**
 * Internal YUV conversion utilities using libyuv native functions via JNI.
 *
 * <p>This class provides low-level conversion functions. JNI methods write
 * directly into Bitmap pixel buffers — no intermediate DirectByteBuffer allocations.
 */
final class YuvConverter {

    static {
        System.loadLibrary("yuv_java");
    }

    private YuvConverter() {
        throw new UnsupportedOperationException("Utility class");
    }

    // ─── ImageProxy → Bitmap (JNI writes directly to Bitmap pixels) ──

    /**
     * Convert an ImageProxy (YUV_420_888) directly into an ARGB_8888 Bitmap.
     * The native implementation locks the Bitmap pixels and writes directly,
     * with zero Java-side allocations or copies.
     */
    native static void nativeImageProxyToBitmap(
            @NonNull ImageProxy image,
            @NonNull Bitmap dstBitmap,
            int rotation,
            int scaleMode,
            int mirror,
            int outputWidth,
            int outputHeight
    );

    // ─── NV21 → Bitmap (JNI writes directly to Bitmap pixels) ─────────

    /**
     * Convert NV21 data directly into an ARGB_8888 Bitmap.
     * The native implementation locks the Bitmap pixels and writes directly.
     */
    native static void nativeNV21ToBitmap(
            @NonNull byte[] nv21,
            int width,
            int height,
            @NonNull Bitmap dstBitmap,
            int rotation,
            int scaleMode,
            int mirror,
            int outputWidth,
            int outputHeight
    );

    // ─── ImageProxy → NV21 ──────────────────────────────────────────

    @Nullable
    native static byte[] nativeImageProxyToNV21(@NonNull ImageProxy image);

    // ─── NV21 rotate ────────────────────────────────────────────────

    @Nullable
    native static byte[] nativeRotateNV21(
            @NonNull byte[] nv21,
            int width,
            int height,
            int rotation
    );

    // ─── Bitmap rotate (writes directly to dst Bitmap) ───────────────

    native static void nativeRotateBitmap(
            @NonNull Bitmap srcBitmap,
            @NonNull Bitmap dstBitmap,
            int rotation
    );

    // ─── Bitmap scale (writes directly to dst Bitmap) ────────────────

    native static void nativeScaleBitmap(
            @NonNull Bitmap srcBitmap,
            @NonNull Bitmap dstBitmap,
            int scaleMode
    );

    // ─── Bitmap mirror (writes directly to dst Bitmap) ───────────────

    native static void nativeMirrorBitmap(
            @NonNull Bitmap srcBitmap,
            @NonNull Bitmap dstBitmap,
            int mirror
    );

    // ─── Bitmap crop (writes directly to dst Bitmap) ─────────────────

    /**
     * Crop a region from a Bitmap into a new Bitmap.
     *
     * @param srcBitmap source Bitmap (ARGB_8888)
     * @param dstBitmap destination Bitmap (ARGB_8888), sized to cropW × cropH
     * @param cropX     left X coordinate of the crop region
     * @param cropY     top Y coordinate of the crop region
     * @param cropW     width of the crop region
     * @param cropH     height of the crop region
     */
    native static void nativeCropBitmap(
            @NonNull Bitmap srcBitmap,
            @NonNull Bitmap dstBitmap,
            int cropX,
            int cropY,
            int cropW,
            int cropH
    );

    // ─── Utility ─────────────────────────────────────────────────────

    /**
     * Calculate output dimensions after applying rotation.
     */
    @NonNull
    static int[] getRotatedDimensions(int srcWidth, int srcHeight, @Nullable RotationMode rotation) {
        if (rotation == null) {
            rotation = RotationMode.ROTATE_0;
        }
        if (rotation.swapsDimensions()) {
            return new int[] { srcHeight, srcWidth };
        }
        return new int[] { srcWidth, srcHeight };
    }

    /**
     * Extract YUV plane info from an ImageProxy.
     * Returns [yRowStride, uRowStride, vRowStride, yPixelStride, uPixelStride, vPixelStride]
     */
    @NonNull
    static int[] extractPlaneInfo(@NonNull ImageProxy image) {
        ImageProxy.PlaneProxy[] planes = image.getPlanes();
        return new int[] {
                planes[0].getRowStride(),
                planes[1].getRowStride(),
                planes[2].getRowStride(),
                planes[0].getPixelStride(),
                planes[1].getPixelStride(),
                planes[2].getPixelStride()
        };
    }
}
