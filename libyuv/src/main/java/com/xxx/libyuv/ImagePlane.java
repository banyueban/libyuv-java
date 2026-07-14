package com.xxx.libyuv;

/**
 * Represents a single image plane (Y, U, or V channel).
 */
public class ImagePlane {
    private final byte[] data;
    private final int rowStride;
    private final int pixelStride;

    /**
     * Create an ImagePlane from raw data.
     *
     * @param data        plane data buffer
     * @param rowStride   row stride in bytes
     * @param pixelStride pixel stride in bytes
     */
    public ImagePlane(byte[] data, int rowStride, int pixelStride) {
        this.data = data;
        this.rowStride = rowStride;
        this.pixelStride = pixelStride;
    }

    public byte[] getData() {
        return data;
    }

    public int getRowStride() {
        return rowStride;
    }

    public int getPixelStride() {
        return pixelStride;
    }
}
