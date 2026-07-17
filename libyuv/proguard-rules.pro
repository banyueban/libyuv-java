# ── libyuv-java 库自身混淆规则 ─────────────────────────────────
# 此文件仅供库模块构建时使用，不会打包进 AAR

# 保留 native 方法
-keepclasseswithmembernames class * {
    native <methods>;
}

# 保留 LibYuv 公开 API
-keep public class com.xxx.libyuv.LibYuv {
    public *;
}

# 保留 ConvertOptions 及 Builder
-keep public class com.xxx.libyuv.ConvertOptions {
    public *;
}
-keep public class com.xxx.libyuv.ConvertOptions$Builder {
    public *;
}

# 保留枚举
-keepclassmembers class com.xxx.libyuv.* extends java.lang.Enum {
    <fields>;
    public static **[] values();
    public static ** valueOf(java.lang.String);
}

# 保留 YuvConverter（JNI 通过类名定位 native 方法）
-keep class com.xxx.libyuv.YuvConverter {
    *;
}
