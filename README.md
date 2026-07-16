# libyuv-java

基于 libyuv 的高性能 Android YUV 转换与 Bitmap 处理库，纯 Java 8 + JNI 实现。

## 特性

- **零拷贝 Bitmap 输出** — JNI 通过 `AndroidBitmap_lockPixels` 直接写入 Bitmap 像素缓冲区，不经过 DirectByteBuffer 中转
- **一次 JNI 完成管线** — YUV→RGB + Rotate + Scale + Mirror 全部在 native 层串联执行
- **Bitmap 复用** — 预分配 Bitmap 可跨帧复用，彻底消除每帧内存分配
- **最小依赖** — 仅依赖 `androidx.annotation` 和 `androidx.camera:camera-core`（仅用于 ImageProxy 接口）
- **Android API 23+**

## 功能

| 功能 | API |
|------|-----|
| ImageProxy → Bitmap | `LibYuv.fromImageProxy(image, options)` |
| ImageProxy → Bitmap（复用） | `LibYuv.fromImageProxy(image, options, reuseBitmap)` |
| NV21 → Bitmap | `LibYuv.fromNV21(nv21, width, height, options)` |
| NV21 → Bitmap（复用） | `LibYuv.fromNV21(nv21, width, height, options, reuseBitmap)` |
| ImageProxy → NV21 | `LibYuv.imageProxyToNV21(image)` |
| NV21 旋转 | `LibYuv.rotateNV21(nv21, width, height, rotation)` |
| Bitmap 旋转 | `LibYuv.rotate(bitmap, rotation)` |
| Bitmap 缩放 | `LibYuv.scale(bitmap, width, height, scaleMode)` |
| Bitmap 镜像 | `LibYuv.mirror(bitmap, mirrorMode)` |
| Bitmap 裁剪 | `LibYuv.crop(bitmap, x, y, width, height)` |

## 快速开始

### 1. 添加依赖

将 `libyuv-release.aar` 放入项目的 `libs/` 目录，然后在 `build.gradle` 中添加：

```groovy
dependencies {
    implementation files('libs/libyuv-release.aar')
    implementation 'androidx.camera:camera-core:1.3.0'
}
```

### 2. 基础用法

```java
import com.xxx.libyuv.LibYuv;
import com.xxx.libyuv.ConvertOptions;
import com.xxx.libyuv.RotationMode;
import com.xxx.libyuv.ScaleMode;
import com.xxx.libyuv.MirrorMode;

// ImageProxy → Bitmap（直接转换）
Bitmap bitmap = LibYuv.fromImageProxy(imageProxy, null);

// 带选项
ConvertOptions options = new ConvertOptions.Builder()
        .setRotation(RotationMode.ROTATE_90)
        .setMirror(MirrorMode.HORIZONTAL)
        .setOutputSize(1280, 720)
        .setScaleMode(ScaleMode.BILINEAR)
        .build();
Bitmap bitmap = LibYuv.fromImageProxy(imageProxy, options);
```

### 3. CameraX ImageAnalysis 完整示例

```java
import androidx.camera.core.ImageAnalysis;
import androidx.camera.core.ImageProxy;
import com.xxx.libyuv.*;
import android.graphics.Bitmap;

public class YuvAnalyzer implements ImageAnalysis.Analyzer {

    private Bitmap reuseBitmap; // 跨帧复用

    public YuvAnalyzer() {
        // 预分配 Bitmap，后续零内存分配
        reuseBitmap = Bitmap.createBitmap(1280, 720, Bitmap.Config.ARGB_8888);
    }

    @Override
    public void analyze(@NonNull ImageProxy image) {
        try {
            ConvertOptions options = new ConvertOptions.Builder()
                    .setRotation(RotationMode.ROTATE_90)
                    .setOutputSize(1280, 720)
                    .setScaleMode(ScaleMode.BILINEAR)
                    .build();

            // reuseBitmap 尺寸匹配时零分配
            Bitmap bitmap = LibYuv.fromImageProxy(image, options, reuseBitmap);

            // 使用 bitmap...

        } finally {
            image.close(); // 必须关闭 ImageProxy
        }
    }
}
```

### 4. NV21 → Bitmap

```java
byte[] nv21 = ...; // NV21 数据
int width = 1920;
int height = 1080;

Bitmap bitmap = LibYuv.fromNV21(nv21, width, height, null);

// 带 Bitmap 复用
Bitmap reuse = Bitmap.createBitmap(1920, 1080, Bitmap.Config.ARGB_8888);
Bitmap bitmap2 = LibYuv.fromNV21(nv21, width, height, null, reuse);
```

### 5. Bitmap 裁剪

```java
// 从 1920×1080 中裁剪 (100, 200) 处 640×480 区域
Bitmap cropped = LibYuv.crop(bitmap, 100, 200, 640, 480);
```

## ConvertOptions

通过 Builder 模式组合转换参数，避免 API 参数膨胀：

```java
ConvertOptions options = new ConvertOptions.Builder()
        .setRotation(RotationMode.ROTATE_90)   // 旋转角度
        .setMirror(MirrorMode.HORIZONTAL)      // 镜像模式
        .setOutputSize(1280, 720)              // 输出尺寸
        .setScaleMode(ScaleMode.BILINEAR)      // 缩放滤波
        .build();
```

## 枚举说明

### RotationMode

| 值 | 说明 |
|----|------|
| `ROTATE_0` | 不旋转 |
| `ROTATE_90` | 顺时针 90° |
| `ROTATE_180` | 旋转 180° |
| `ROTATE_270` | 顺时针 270° |

### ScaleMode

| 值 | 对应 libyuv |
|----|------------|
| `NEAREST` | kFilterNone |
| `LINEAR` | kFilterLinear |
| `BILINEAR` | kFilterBilinear |
| `BOX` | kFilterBox |

### MirrorMode

| 值 | 说明 |
|----|------|
| `NONE` | 不镜像 |
| `HORIZONTAL` | 水平翻转 |
| `VERTICAL` | 垂直翻转 |
| `BOTH` | 水平 + 垂直 |

## 内存模型

```
每帧转换（复用 Bitmap）:
┌──────────────┐     ┌─────────────────┐     ┌──────────┐
│  ImageProxy  │ ──→ │  JNI lockPixels  │ ──→ │  Bitmap  │
│  (Y plane)   │     │  (直接写入)       │     │  (复用)   │
│  (U plane)   │     └─────────────────┘     └──────────┘
│  (V plane)   │
└──────────────┘
    零 Java 侧分配
```

## 性能

1920×1080 输入，单帧转换耗时（参考）：

| 操作 | 耗时 |
|------|------|
| Android420ToARGB | 3~5 ms |
| Rotate | 1~2 ms |
| Scale | 1~2 ms |
| Mirror | <1 ms |
| 总管线 | 6~10 ms |

## JNI 管线

```
ImageProxy / NV21
       │
       ▼
  Android420ToABGR / NV21ToABGR     ← 输出 RGBA，匹配 Android Bitmap 字节序
       │
       ├── ARGBRotate   (bypass: ROTATE_0)
       ├── ARGBScale    (bypass: 尺寸一致)
       ├── ARGBMirror   (bypass: NONE)
       │
       ▼
  AndroidBitmap_lockPixels → memcpy → unlock
```

## 兼容性

- **Android API 23+**
- Camera1 / Camera2 / CameraX / USB Camera / MediaCodec
- 不依赖 Kotlin、RenderScript、OpenCV

## 构建

```bash
./gradlew :libyuv:assembleRelease
# 输出: libyuv/build/outputs/aar/libyuv-release.aar
```

## 目录结构

```
libyuv-java/
├── libyuv/
│   ├── build.gradle
│   ├── proguard-rules.pro
│   └── src/main/
│       ├── cpp/
│       │   ├── CMakeLists.txt              # CMake（libyuv 源码编译）
│       │   ├── libyuv_jni.cpp              # JNI 桥接层
│       │   ├── bitmap_util.cpp/.h          # Bitmap 工具
│       │   ├── yuv_util.cpp/.h             # YUV 管线
│       │   ├── libyuv_include/             # libyuv 头文件
│       │   └── libyuv_source/              # libyuv 源码
│       └── java/com/xxx/libyuv/
│           ├── LibYuv.java                 # 公开 API 入口
│           ├── ConvertOptions.java
│           ├── RotationMode.java
│           ├── ScaleMode.java
│           ├── MirrorMode.java
│           ├── ImagePlane.java
│           ├── YuvConverter.java           # Native 方法声明
│           └── BitmapConverter.java
├── build.gradle
├── settings.gradle
└── gradle.properties
```

## License

Apache-2.0
