package com.xxx.libyuv;

/**
 * Convert options builder for configuring image transformations.
 *
 * <p>Usage:
 * <pre>{@code
 * ConvertOptions options = new ConvertOptions.Builder()
 *         .setRotation(RotationMode.ROTATE_90)
 *         .setMirror(MirrorMode.HORIZONTAL)
 *         .setOutputSize(1280, 720)
 *         .setScaleMode(ScaleMode.BILINEAR)
 *         .build();
 * }</pre>
 */
public final class ConvertOptions {

    private final RotationMode rotation;
    private final MirrorMode mirror;
    private final int outputWidth;
    private final int outputHeight;
    private final ScaleMode scaleMode;

    private ConvertOptions(Builder builder) {
        this.rotation = builder.rotation;
        this.mirror = builder.mirror;
        this.outputWidth = builder.outputWidth;
        this.outputHeight = builder.outputHeight;
        this.scaleMode = builder.scaleMode;
    }

    public RotationMode getRotation() {
        return rotation;
    }

    public MirrorMode getMirror() {
        return mirror;
    }

    public int getOutputWidth() {
        return outputWidth;
    }

    public int getOutputHeight() {
        return outputHeight;
    }

    public ScaleMode getScaleMode() {
        return scaleMode;
    }

    /**
     * Returns true if rotation should be applied.
     */
    public boolean hasRotation() {
        return rotation != null && rotation != RotationMode.ROTATE_0;
    }

    /**
     * Returns true if mirroring should be applied.
     */
    public boolean hasMirror() {
        return mirror != null && mirror != MirrorMode.NONE;
    }

    /**
     * Returns true if scaling should be applied.
     */
    public boolean hasScale() {
        return outputWidth > 0 && outputHeight > 0;
    }

    /**
     * Builder for ConvertOptions.
     */
    public static final class Builder {
        private RotationMode rotation = RotationMode.ROTATE_0;
        private MirrorMode mirror = MirrorMode.NONE;
        private int outputWidth;
        private int outputHeight;
        private ScaleMode scaleMode = ScaleMode.BILINEAR;

        /**
         * Set the rotation mode.
         */
        public Builder setRotation(RotationMode rotation) {
            this.rotation = rotation != null ? rotation : RotationMode.ROTATE_0;
            return this;
        }

        /**
         * Set the mirror mode.
         */
        public Builder setMirror(MirrorMode mirror) {
            this.mirror = mirror != null ? mirror : MirrorMode.NONE;
            return this;
        }

        /**
         * Set the output size. If both width and height are valid (&gt;0), scaling will be applied.
         *
         * @param width  output width
         * @param height output height
         */
        public Builder setOutputSize(int width, int height) {
            this.outputWidth = width;
            this.outputHeight = height;
            return this;
        }

        /**
         * Set the scale mode.
         */
        public Builder setScaleMode(ScaleMode scaleMode) {
            this.scaleMode = scaleMode != null ? scaleMode : ScaleMode.BILINEAR;
            return this;
        }

        /**
         * Build the ConvertOptions.
         */
        public ConvertOptions build() {
            return new ConvertOptions(this);
        }
    }
}
