package com.xxx.libyuv;

/**
 * Rotation mode enum, mapping to libyuv RotationMode.
 */
public enum RotationMode {
    ROTATE_0(0),
    ROTATE_90(90),
    ROTATE_180(180),
    ROTATE_270(270);

    private final int degrees;

    RotationMode(int degrees) {
        this.degrees = degrees;
    }

    public int getDegrees() {
        return degrees;
    }

    /**
     * Returns whether a rotation of this mode swaps width and height.
     */
    public boolean swapsDimensions() {
        return this == ROTATE_90 || this == ROTATE_270;
    }

    /**
     * Returns the libyuv native rotate mode value (0, 1, 2, 3).
     */
    public int getNativeMode() {
        switch (this) {
            case ROTATE_0:
                return 0;
            case ROTATE_90:
                return 1;
            case ROTATE_180:
                return 2;
            case ROTATE_270:
                return 3;
            default:
                return 0;
        }
    }
}
