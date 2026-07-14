package com.xxx.libyuv;

/**
 * Scale/Filter mode enum, mapping to libyuv FilterMode.
 */
public enum ScaleMode {
    /** Nearest-neighbor filtering */
    NEAREST(0),
    /** Linear filtering */
    LINEAR(1),
    /** Bilinear filtering */
    BILINEAR(2),
    /** Box filtering */
    BOX(3);

    private final int mode;

    ScaleMode(int mode) {
        this.mode = mode;
    }

    public int getMode() {
        return mode;
    }
}
