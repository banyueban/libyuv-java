# Add project specific ProGuard rules here.
# By default, the flags in this file are appended to flags specified
# in the Android SDK tools proguard.

# Keep native methods
-keepclasseswithmembernames class * {
    native <methods>;
}

# Keep LibYuv public API
-keep public class com.xxx.libyuv.LibYuv {
    public *;
}

# Keep ConvertOptions
-keep public class com.xxx.libyuv.ConvertOptions {
    public *;
}

# Keep enum values
-keepclassmembers class com.xxx.libyuv.* extends java.lang.Enum {
    <fields>;
    public static **[] values();
    public static ** valueOf(java.lang.String);
}
