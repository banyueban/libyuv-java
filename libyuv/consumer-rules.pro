# ── libyuv-java 消费者混淆规则 ──────────────────────────────────
# 此文件会打包进 AAR，消费者项目启用混淆时自动生效

# 1. 保留所有 native 方法（JNI 函数名必须不变）
-keepclasseswithmembernames class * {
    native <methods>;
}

# 2. 保留整个 com.xxx.libyuv 包（公开 API + 内部类）
#    因为 JNI 通过类名查找 native 函数，类名/方法名都不能混淆
-keep class com.xxx.libyuv.** {
    *;
}

# 3. 保留 CameraX ImageProxy 接口
#    JNI 通过反射获取 ImageProxy$PlaneProxy 的方法
-keep class androidx.camera.core.ImageProxy { *; }
-keep class androidx.camera.core.ImageProxy$PlaneProxy { *; }

# 4. 保留直接访问的 Android graphics 类
-keep class android.graphics.Bitmap { *; }
-keep class android.graphics.Bitmap$Config { *; }
-keep class android.graphics.Rect { *; }

# 5. 保留注解（避免运行时丢失 NonNull/Nullable）
-keepattributes *Annotation*
