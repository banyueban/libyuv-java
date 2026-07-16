package com.xxx.libyuv;

import android.graphics.Bitmap;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.camera.core.ImageProxy;

/**
 * libyuv-based YUV conversion and Bitmap manipulation SDK for Android.
 *
 * <p>This is the single entry point for all operations. It provides:
 * <ul>
 *   <li>ImageProxy (YUV_420_888) → Bitmap conversion</li>
 *   <li>NV21 → Bitmap conversion</li>
 *   <li>ImageProxy → NV21 extraction</li>
 *   <li>Bitmap rotation, scaling, and mirroring</li>
 * </ul>
 *
 * <p>All heavy pixel operations are performed natively via libyuv for maximum performance.
 * The JNI layer writes directly into Bitmap pixel buffers — no intermediate allocations.
 *
 * <p>Usage example:
 * <pre>{@code
 * // Simple conversion — zero Java allocation (besides Bitmap creation)
 * Bitmap bitmap = LibYuv.fromImageProxy(imageProxy, null);
 *
 * // With options
 * ConvertOptions options = new ConvertOptions.Builder()
 *         .setRotation(RotationMode.ROTATE_90)
 *         .setMirror(MirrorMode.HORIZONTAL)
 *         .setOutputSize(1280, 720)
 *         .setScaleMode(ScaleMode.BILINEAR)
 *         .build();
 * Bitmap bitmap = LibYuv.fromImageProxy(imageProxy, options);
 *
 * // With Bitmap reuse — zero allocation, best performance
 * Bitmap reuse = Bitmap.createBitmap(1280, 720, Bitmap.Config.ARGB_8888);
 * Bitmap bitmap = LibYuv.fromImageProxy(imageProxy, options, reuse);
 * }</pre>
 */
public final class LibYuv {

    static {
        System.loadLibrary("yuv_java");
    }

    private LibYuv() {
        throw new UnsupportedOperationException("Utility class");
    }

    // ─── ImageProxy → Bitmap ────────────────────────────────────────

    /**
     * Convert an ImageProxy (YUV_420_888) to ARGB_8888 Bitmap.
     *
     * <p>JNI writes directly into Bitmap pixel buffer via {@code AndroidBitmap_lockPixels}.
     * No intermediate DirectByteBuffer or Java copy — minimal GC pressure.
     *
     * @param image   source ImageProxy, must be in YUV_420_888 format
     * @param options conversion options. Pass {@code null} for direct conversion.
     * @return ARGB_8888 Bitmap
     */
    @NonNull
    public static Bitmap fromImageProxy(
            @NonNull ImageProxy image,
            @Nullable ConvertOptions options) {
        return fromImageProxy(image, options, null);
    }

    /**
     * Convert an ImageProxy (YUV_420_888) to ARGB_8888 Bitmap, reusing an existing Bitmap.
     *
     * @param image       source ImageProxy
     * @param options     conversion options. Pass {@code null} for direct conversion.
     * @param reuseBitmap existing Bitmap to reuse. If null or incompatible, a new one is created.
     * @return ARGB_8888 Bitmap (may be the reuseBitmap if compatible)
     */
    @NonNull
    public static Bitmap fromImageProxy(
            @NonNull ImageProxy image,
            @Nullable ConvertOptions options,
            @Nullable Bitmap reuseBitmap) {

        if (image == null) {
            throw new IllegalArgumentException("ImageProxy must not be null");
        }

        int srcWidth = image.getWidth();
        int srcHeight = image.getHeight();

        // Calculate output dimensions
        int outWidth, outHeight;
        if (options != null && options.hasScale()) {
            outWidth = options.getOutputWidth();
            outHeight = options.getOutputHeight();
        } else {
            RotationMode rot = (options != null) ? options.getRotation() : RotationMode.ROTATE_0;
            int[] rotated = YuvConverter.getRotatedDimensions(srcWidth, srcHeight, rot);
            outWidth = rotated[0];
            outHeight = rotated[1];
        }

        // Prepare destination Bitmap (reuse if compatible)
        final Bitmap bitmap;
        if (reuseBitmap != null
                && reuseBitmap.getWidth() == outWidth
                && reuseBitmap.getHeight() == outHeight
                && reuseBitmap.getConfig() == Bitmap.Config.ARGB_8888) {
            bitmap = reuseBitmap;
        } else {
            bitmap = Bitmap.createBitmap(outWidth, outHeight, Bitmap.Config.ARGB_8888);
        }

        // Default options
        int rotation = 0;
        int scaleMode = 2;   // BILINEAR
        int mirror = 0;      // NONE
        int outputWidth = 0;
        int outputHeight = 0;

        if (options != null) {
            rotation = options.getRotation() != null ? options.getRotation().getNativeMode() : 0;
            scaleMode = options.getScaleMode() != null ? options.getScaleMode().getMode() : 2;
            mirror = options.getMirror() != null ? options.getMirror().getValue() : 0;
            if (options.hasScale()) {
                outputWidth = options.getOutputWidth();
                outputHeight = options.getOutputHeight();
            }
        }

        // JNI writes directly into Bitmap pixels — no DirectBuffer, no copy
        YuvConverter.nativeImageProxyToBitmap(
                image, bitmap,
                rotation, scaleMode, mirror,
                outputWidth, outputHeight);

        return bitmap;
    }

    // ─── NV21 → Bitmap ──────────────────────────────────────────────

    /**
     * Convert NV21 byte array to ARGB_8888 Bitmap.
     *
     * <p>JNI writes directly into Bitmap pixel buffer — no intermediate allocation.
     *
     * @param nv21    NV21 image data
     * @param width   image width in pixels
     * @param height  image height in pixels
     * @param options conversion options. Pass {@code null} for direct conversion.
     * @return ARGB_8888 Bitmap
     */
    @NonNull
    public static Bitmap fromNV21(
            @NonNull byte[] nv21,
            int width,
            int height,
            @Nullable ConvertOptions options) {
        return fromNV21(nv21, width, height, options, null);
    }

    /**
     * Convert NV21 byte array to ARGB_8888 Bitmap, reusing an existing Bitmap.
     *
     * <p>JNI writes directly into Bitmap pixel buffer — no intermediate allocation.
     *
     * @param nv21        NV21 image data
     * @param width       image width in pixels
     * @param height      image height in pixels
     * @param options     conversion options. Pass {@code null} for direct conversion.
     * @param reuseBitmap existing Bitmap to reuse. If null or incompatible, a new one is created.
     * @return ARGB_8888 Bitmap (may be the reuseBitmap if compatible)
     */
    @NonNull
    public static Bitmap fromNV21(
            @NonNull byte[] nv21,
            int width,
            int height,
            @Nullable ConvertOptions options,
            @Nullable Bitmap reuseBitmap) {

        if (nv21 == null) {
            throw new IllegalArgumentException("NV21 data must not be null");
        }
        if (width <= 0 || height <= 0) {
            throw new IllegalArgumentException("Width and height must be positive");
        }

        // Calculate output dimensions
        int outWidth, outHeight;
        if (options != null && options.hasScale()) {
            outWidth = options.getOutputWidth();
            outHeight = options.getOutputHeight();
        } else {
            RotationMode rot = (options != null) ? options.getRotation() : RotationMode.ROTATE_0;
            int[] rotated = YuvConverter.getRotatedDimensions(width, height, rot);
            outWidth = rotated[0];
            outHeight = rotated[1];
        }

        // Reuse or create Bitmap — JNI writes directly into its pixel buffer
        final Bitmap bitmap;
        if (reuseBitmap != null
                && reuseBitmap.getWidth() == outWidth
                && reuseBitmap.getHeight() == outHeight
                && reuseBitmap.getConfig() == Bitmap.Config.ARGB_8888) {
            bitmap = reuseBitmap;
        } else {
            bitmap = Bitmap.createBitmap(outWidth, outHeight, Bitmap.Config.ARGB_8888);
        }

        int rotation = 0;
        int scaleMode = 2;
        int mirror = 0;
        int outputWidth = 0;
        int outputHeight = 0;

        if (options != null) {
            rotation = options.getRotation() != null ? options.getRotation().getNativeMode() : 0;
            scaleMode = options.getScaleMode() != null ? options.getScaleMode().getMode() : 2;
            mirror = options.getMirror() != null ? options.getMirror().getValue() : 0;
            if (options.hasScale()) {
                outputWidth = options.getOutputWidth();
                outputHeight = options.getOutputHeight();
            }
        }

        YuvConverter.nativeNV21ToBitmap(
                nv21, width, height, bitmap,
                rotation, scaleMode, mirror,
                outputWidth, outputHeight);

        return bitmap;
    }

    // ─── ImageProxy → NV21 ──────────────────────────────────────────

    @Nullable
    public static byte[] imageProxyToNV21(@NonNull ImageProxy image) {
        if (image == null) {
            throw new IllegalArgumentException("ImageProxy must not be null");
        }
        return YuvConverter.nativeImageProxyToNV21(image);
    }

    // ─── NV21 Rotate ────────────────────────────────────────────────

    @Nullable
    public static byte[] rotateNV21(
            @NonNull byte[] nv21,
            int width,
            int height,
            @NonNull RotationMode rotation) {
        if (nv21 == null) throw new IllegalArgumentException("NV21 data must not be null");
        if (width <= 0 || height <= 0) throw new IllegalArgumentException("Width and height must be positive");
        if (rotation == null) throw new IllegalArgumentException("Rotation must not be null");
        return YuvConverter.nativeRotateNV21(nv21, width, height, rotation.getNativeMode());
    }

    // ─── Bitmap Rotate ──────────────────────────────────────────────

    @NonNull
    public static Bitmap rotate(@NonNull Bitmap bitmap, @NonNull RotationMode rotation) {
        if (bitmap == null) throw new IllegalArgumentException("Bitmap must not be null");
        if (rotation == null) throw new IllegalArgumentException("Rotation must not be null");
        return BitmapConverter.rotate(bitmap, rotation);
    }

    // ─── Bitmap Scale ───────────────────────────────────────────────

    @NonNull
    public static Bitmap scale(@NonNull Bitmap bitmap, int width, int height, @NonNull ScaleMode scaleMode) {
        if (bitmap == null) throw new IllegalArgumentException("Bitmap must not be null");
        if (width <= 0 || height <= 0) throw new IllegalArgumentException("Width and height must be positive");
        if (scaleMode == null) throw new IllegalArgumentException("ScaleMode must not be null");
        return BitmapConverter.scale(bitmap, width, height, scaleMode);
    }

    // ─── Bitmap Mirror ──────────────────────────────────────────────

    @NonNull
    public static Bitmap mirror(@NonNull Bitmap bitmap, @NonNull MirrorMode mirror) {
        if (bitmap == null) throw new IllegalArgumentException("Bitmap must not be null");
        if (mirror == null) throw new IllegalArgumentException("MirrorMode must not be null");
        if (mirror == MirrorMode.NONE) return bitmap;
        return BitmapConverter.mirror(bitmap, mirror);
    }

    // ─── Bitmap Crop ────────────────────────────────────────────────

    /**
     * Crop a rectangular region from a Bitmap.
     *
     * <p>Uses native libyuv ARGBCopy (memcpy-based row copy) under the hood.
     *
     * @param bitmap source Bitmap (ARGB_8888)
     * @param x      left coordinate of crop region (inclusive)
     * @param y      top coordinate of crop region (inclusive)
     * @param width  width of crop region
     * @param height height of crop region
     * @return new cropped ARGB_8888 Bitmap
     * @throws IllegalArgumentException if crop region is out of bounds
     */
    @NonNull
    public static Bitmap crop(@NonNull Bitmap bitmap, int x, int y, int width, int height) {
        if (bitmap == null) throw new IllegalArgumentException("Bitmap must not be null");
        if (x < 0 || y < 0
                || x + width > bitmap.getWidth()
                || y + height > bitmap.getHeight()) {
            throw new IllegalArgumentException("Crop region out of bounds: "
                    + "bitmap=" + bitmap.getWidth() + "x" + bitmap.getHeight()
                    + ", crop=[" + x + "," + y + " " + width + "x" + height + "]");
        }
        if (width <= 0 || height <= 0) {
            throw new IllegalArgumentException("Crop dimensions must be positive");
        }
        return BitmapConverter.crop(bitmap, x, y, width, height);
    }
}
