# MT5880 信号源和硬解客户端的私有依赖

**兼容性说明**　[30 个文件的替换测试](ICS_ABI_AUDIT.md) 记录了预链接地址风险和 getline 修复。下表的复用状态表示镜像使用的文件来源，不能据此判断所有运行路径均已兼容。

[逐项加载和移除实验](ICS_USAGE.md) 对照了实机进程映射、旧版与候选版的离线有效输入请求。

2026-12-23 按两个客户端的实际加载方式核对原来的 64 个文件。下表保留原始文件名、依赖关系与字节数，最后一列标明新镜像中的处理方式。

| 处理方式 | 数量 | 原文件字节数 | 新镜像 |
|---|---:|---:|---|
| 保留原厂 | 30 | 8,657,568 | [原厂清单](FACTORY_FILES.md) 中的旧 linker 和 29 个库 |
| 复用 4.4.4 | 16 | 2,167,732 | 由源码构建，从主系统绑定到客户端私有的 /vendor/lib |
| 链接器内建 | 1 | 9,428 | libdl.so 的接口由旧 linker 提供，已取消私有挂载 |
| 移除 | 17 | 4,533,880 | 16 个在客户端依赖链外，另一个 libmtal_dynamic.so 在替换 JPEG 库后退出依赖链 |

信号源会话 和 硬解服务 都在 /mnt/mt5880-ics 中通过 dlopen 打开原厂 libandroid_runtime.so。KitKat 主系统的同名库没有 a_inps_bind 等厂商接口。原厂 libc 和 linker 一起换用 4.4.4 后，离线加载崩溃。新 libsqlite 需要原厂 libc 缺少的 malloc_usable_size，新 libstlport 在当前组合中缺少 __strncpy_chk。保留原厂文件只表示当前组合需要它们，无法由此判断是否闭源。

共享清单 还有一个原清单之外的源码库 mt5880/libdtv_getline.so。libcurl.so 只用于 DTV 服务。私有目录在启动时为 libdtv_getline.so 创建带 PRE 标记的临时副本。新增的 libmt5880_ics_compat.so 由树内 Bionic 源码和本地失败处理函数构建，只在两个客户端里预加载。原厂文件及兼容库安装在 /system/lib/mt5880/ics 下。

构建时从两个 ELF、显式加载的运行库与预加载的兼容库出发，递归核对 DT_NEEDED。在完整源码树中修改清单后，需重新构建并运行 QEMU 测试。离线测试覆盖 23 个输入和播放接口的符号解析。运行中其他路径仍可能动态加载库，须在真机核对信号源切换和视频播放。

## 电视控制与厂商扩展（6）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libandroid_runtime.so` | Android JNI 运行库，另导出信号源、DTV RPC 和 MTK 播放控制接口 | 客户端 dlopen | 1,535,188 | 保留原厂 |
| `libmtal_dynamic.so` | MTK 电视硬件控制，含调谐器及 MTAL 接口 | 间接依赖 | 346,440 | 移除 |
| `libapk_security.so` | MTK APK 签名检查，导出 checkMtkSignedAPK | 运行库直接依赖 | 34,804 | 保留原厂 |
| `libmtkcmpb.so` | MTK CmpbPlayer 播放器和异步读取 | 静态链外 | 114,208 | 移除 |
| `libmtkmediaplayer.so` | MTK 媒体播放器的 Java 与原生接口 | 静态链外 | 83,996 | 移除 |
| `libvospplayer.so` | VospPlayer 播放器及消息队列 | 静态链外 | 26,268 | 移除 |

## 程序加载与 C/C++ 运行环境（7）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `linker` | ARM 动态链接器，作为客户端 ELF 解释器 | ELF 解释器 | 51,840 | 保留原厂 |
| `libc.so` | ICS Bionic C 运行库 | 客户端直接依赖 | 278,036 | 保留原厂 |
| `libdl.so` | 动态加载与符号查找 | 客户端直接依赖 | 9,428 | 链接器内建 |
| `libm.so` | 数学函数 | 客户端直接依赖 | 87,188 | 复用 4.4.4 |
| `libstdc++.so` | Android 基础 C++ 运行支持 | 客户端直接依赖 | 5,304 | 保留原厂 |
| `libstlport.so` | STLport 标准模板库 | 间接依赖 | 206,900 | 保留原厂 |
| `libgabi++.so` | C++ ABI 和运行时类型支持 | 间接依赖 | 14,568 | 复用 4.4.4 |

## Android 框架与硬件访问（9）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libbinder.so` | Binder 进程间通信 | 运行库直接依赖 | 137,524 | 保留原厂 |
| `libcutils.so` | Android 底层 C 工具 | 运行库直接依赖 | 63,688 | 保留原厂 |
| `libutils.so` | Android C++ 工具、线程与引用计数 | 运行库直接依赖 | 185,908 | 保留原厂 |
| `liblog.so` | 系统日志 | 运行库直接依赖 | 13,668 | 复用 4.4.4 |
| `libdvm.so` | Dalvik 虚拟机 | 运行库直接依赖 | 729,172 | 保留原厂 |
| `libnativehelper.so` | JNI 辅助与原生方法注册 | 运行库直接依赖 | 205,920 | 复用 4.4.4 |
| `libhardware.so` | 硬件抽象层模块加载 | 运行库直接依赖 | 5,448 | 复用 4.4.4 |
| `libhardware_legacy.so` | 旧版硬件接口 | 运行库直接依赖 | 36,820 | 保留原厂 |
| `libcamera_client.so` | 相机服务客户端 | 运行库直接依赖 | 92,724 | 保留原厂 |

## 图形与显示（12）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libEGL.so` | EGL 显示、上下文及驱动加载接口 | 运行库直接依赖 | 128,052 | 保留原厂 |
| `libGLESv1_CM.so` | OpenGL ES 1.x 接口 | 运行库直接依赖 | 21,572 | 保留原厂 |
| `libGLESv2.so` | OpenGL ES 2.0 接口 | 运行库直接依赖 | 17,476 | 保留原厂 |
| `libGLESv2_dbg.so` | OpenGL ES 2.0 调试支持 | 间接依赖 | 132,580 | 保留原厂 |
| `libETC1.so` | ETC1 压缩纹理处理 | 运行库直接依赖 | 9,316 | 复用 4.4.4 |
| `libgui.so` | Surface 和图形缓冲队列 | 运行库直接依赖 | 143,700 | 保留原厂 |
| `libui.so` | 图形缓冲区与显示基础类型 | 运行库直接依赖 | 97,368 | 保留原厂 |
| `libsurfaceflinger_client.so` | 旧版 SurfaceFlinger 客户端接口 | 静态链外 | 5,104 | 移除 |
| `libhwui.so` | Android 硬件加速界面绘制 | 运行库直接依赖 | 138,772 | 保留原厂 |
| `libskia.so` | Skia 二维图形绘制 | 运行库直接依赖 | 1,190,916 | 保留原厂 |
| `libpixelflinger.so` | 软件像素处理与合成 | 间接依赖 | 108,724 | 复用 4.4.4 |
| `libjpeg.so` | JPEG 编解码，此版本直接依赖 libmtal_dynamic.so | 运行库直接依赖 | 231,988 | 复用 4.4.4 |

## 文字、数据与压缩（7）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libharfbuzz.so` | 文字整形 | 运行库直接依赖 | 259,804 | 保留原厂 |
| `libemoji.so` | 表情符号支持 | 间接依赖 | 9,732 | 保留原厂 |
| `libicui18n.so` | ICU 本地化、格式化与排序 | 运行库直接依赖 | 1,154,116 | 保留原厂 |
| `libicuuc.so` | ICU Unicode 基础功能 | 运行库直接依赖 | 964,788 | 保留原厂 |
| `libexpat.so` | XML 解析 | 运行库直接依赖 | 80,284 | 复用 4.4.4 |
| `libsqlite.so` | SQLite 数据库 | 运行库直接依赖 | 326,676 | 保留原厂 |
| `libz.so` | zlib 压缩与解压 | 运行库直接依赖 | 95,768 | 复用 4.4.4 |

## 媒体框架与编解码（11）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libmedia.so` | Android 音视频服务客户端 | 运行库直接依赖 | 354,020 | 保留原厂 |
| `libstagefright.so` | Stagefright 媒体处理与播放框架 | 静态链外 | 1,174,964 | 移除 |
| `libstagefright_foundation.so` | Stagefright 消息、缓冲区等基础组件 | 间接依赖 | 43,592 | 保留原厂 |
| `libstagefright_omx.so` | OpenMAX IL 编解码组件管理 | 静态链外 | 79,972 | 移除 |
| `libstagefright_amrnb_common.so` | AMR 窄带语音编解码共用代码 | 静态链外 | 50,520 | 移除 |
| `libstagefright_avc_common.so` | AVC/H.264 编解码共用代码 | 静态链外 | 21,604 | 移除 |
| `libstagefright_enc_common.so` | 编码器共用代码 | 静态链外 | 5,188 | 移除 |
| `libstagefright_yuv.so` | YUV 像素格式处理 | 静态链外 | 9,392 | 移除 |
| `libsonivox.so` | MIDI 音源合成 | 运行库直接依赖 | 322,152 | 复用 4.4.4 |
| `libvorbisidec.so` | Vorbis 音频解码 | 静态链外 | 100,692 | 移除 |
| `libdrmframework.so` | 数字版权管理框架 | 静态链外 | 80,280 | 移除 |

## 流媒体、网络与加密（7）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libhttplive.so` | HTTP Live Streaming 播放支持 | 静态链外 | 170,484 | 移除 |
| `libliveMedia.so` | RTP、RTSP 等流媒体协议处理 | 静态链外 | 429,368 | 移除 |
| `librtspplayer.so` | RTSP 播放器 | 静态链外 | 68,212 | 移除 |
| `libchromium_net.so` | Chromium 网络协议栈 | 静态链外 | 1,767,188 | 移除 |
| `libnetutils.so` | 网络接口与地址配置 | 运行库直接依赖 | 21,920 | 复用 4.4.4 |
| `libssl.so` | SSL/TLS 协议支持 | 运行库直接依赖 | 178,952 | 复用 4.4.4 |
| `libcrypto.so` | OpenSSL 基础密码库 | 运行库直接依赖 | 772,852 | 复用 4.4.4 |

## 无线连接与外设（5）

| 文件 | 主要用途 | 原加载关系 | 原字节数 | 当前处理 |
|---|---|---|---:|---|
| `libwpa_client.so` | wpa_supplicant 控制接口 | 运行库直接依赖 | 9,508 | 复用 4.4.4 |
| `libbluedroid.so` | 蓝牙启停与设备地址处理 | 运行库直接依赖 | 5,352 | 保留原厂 |
| `libdbus.so` | D-Bus 进程间通信 | 运行库直接依赖 | 305,924 | 保留原厂 |
| `libnfc_ndef.so` | NFC NDEF 记录解析与生成 | 运行库直接依赖 | 5,220 | 保留原厂 |
| `libusbhost.so` | USB 主机设备访问 | 运行库直接依赖 | 9,476 | 复用 4.4.4 |
