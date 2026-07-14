package com.xxx.libyuv;

/**
 * Mirror mode enum.
 */
public enum MirrorMode {
    NONE(0),
    HORIZONTAL(1),
    VERTICAL(2),
    BOTH(3);

    private final int value;

    MirrorMode(int value) {
        this.value = value;
    }

    public int getValue() {
        return value;
    }

    /**
     * Returns true if horizontal mirroring should be applied.
     */
    public boolean isHorizontal() {
        return this == HORIZONTAL || this == BOTH;
    }

    /**
     * Returns true if vertical mirroring should be applied.
     */
    public boolean isVertical() {
        return this == VERTICAL || this == BOTH;
    }
}
