package com.xxx.libyuv;

import android.graphics.Bitmap;

import androidx.annotation.NonNull;

/**
 * Bitmap utility functions using libyuv native operations.
 *
 * <p>Provides rotate, scale, and mirror operations on Bitmap objects,
 * all performed natively via libyuv. JNI writes directly into Bitmap
 * pixel buffers — no intermediate allocations.
 */
final class BitmapConverter {

    private BitmapConverter() {
        throw new UnsupportedOperationException("Utility class");
    }

    @NonNull
    static Bitmap rotate(@NonNull Bitmap source, @NonNull RotationMode rotation) {
        if (source.getConfig() != Bitmap.Config.ARGB_8888) {
            source = source.copy(Bitmap.Config.ARGB_8888, false);
        }

        int[] dims = YuvConverter.getRotatedDimensions(source.getWidth(), source.getHeight(), rotation);
        Bitmap dst = Bitmap.createBitmap(dims[0], dims[1], Bitmap.Config.ARGB_8888);

        YuvConverter.nativeRotateBitmap(source, dst, rotation.getNativeMode());
        return dst;
    }

    @NonNull
    static Bitmap scale(@NonNull Bitmap source, int dstWidth, int dstHeight, @NonNull ScaleMode scaleMode) {
        if (dstWidth <= 0 || dstHeight <= 0) {
            throw new IllegalArgumentException("Destination dimensions must be positive");
        }
        if (source.getConfig() != Bitmap.Config.ARGB_8888) {
            source = source.copy(Bitmap.Config.ARGB_8888, false);
        }

        Bitmap dst = Bitmap.createBitmap(dstWidth, dstHeight, Bitmap.Config.ARGB_8888);

        YuvConverter.nativeScaleBitmap(source, dst, scaleMode.getMode());
        return dst;
    }

    @NonNull
    static Bitmap mirror(@NonNull Bitmap source, @NonNull MirrorMode mirror) {
        if (mirror == MirrorMode.NONE) return source;
        if (source.getConfig() != Bitmap.Config.ARGB_8888) {
            source = source.copy(Bitmap.Config.ARGB_8888, false);
        }

        Bitmap dst = Bitmap.createBitmap(source.getWidth(), source.getHeight(), Bitmap.Config.ARGB_8888);

        YuvConverter.nativeMirrorBitmap(source, dst, mirror.getValue());
        return dst;
    }

    @NonNull
    static Bitmap crop(@NonNull Bitmap source, int cropX, int cropY, int cropW, int cropH) {
        if (source.getConfig() != Bitmap.Config.ARGB_8888) {
            source = source.copy(Bitmap.Config.ARGB_8888, false);
        }

        Bitmap dst = Bitmap.createBitmap(cropW, cropH, Bitmap.Config.ARGB_8888);

        YuvConverter.nativeCropBitmap(source, dst, cropX, cropY, cropW, cropH);
        return dst;
    }
}
