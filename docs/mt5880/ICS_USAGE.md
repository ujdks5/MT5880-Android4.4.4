# MT5880 私有库逐项加载和移除测试

2026-12-23，通过 ADB 只读采样实机进程，在本机隔离的 QEMU ARM 环境执行有效信号源请求。没有在电视上切换输入、启动测试程序或改写分区。

## 如何理解结果

- **实机采样**只统计来自 ICS 私有目录的映射。采样时 avcserve 映射旧 linker 和 libc.so。Android 主系统与 dtv_svc 另有同名库，未计入这一列。
- **旧版会话**使用从电视只读取得的 tv-input，与该机私有目录逐份核对 SHA-1 的 66 个文件配套。**候选会话**使用重建后的 tv-input 和私有文件布局。分别追踪库文件的打开与内存映射，linker 按 ELF 解释器计入。
- 在独立临时目录中每次只去掉一个文件，然后把合法请求 1 交给 tv-input session。对照组尝试连接 DTV 服务，因没有实际服务器而返回 ENOENT，进程以 3 退出。缺件时在此前退出，分别记录启动失败和 dlopen 失败。每轮都恢复完整环境。
- 这项实验只能说明现有二进制如何加载文件。加载了图形、蓝牙或签名库，不能证明执行了这些功能。未测试真实服务器响应、播放和其他输入路径。

## 候选镜像保留的 30 个原厂文件

旧版和候选版在本次离线请求中均载入下面的 30 个文件。表中依赖方取自候选版加载器的首条错误链。候选版客户端直接链接 libstdc++，旧版通过其他库间接引入它。

| 文件 | 实机采样 | 旧版单独移除 | 候选版单独移除 | 候选版引入方 |
|---|---|---|---|---|
| `linker` | 是 | 程序无法启动 | 程序无法启动 | ELF 解释器 |
| `libc.so` | 是 | 程序无法启动 | 程序无法启动 | `libmt5880_ics_compat.so` |
| `libstdc++.so` | 否 | 运行库加载失败 | 程序无法启动 | `/tv-input` |
| `libEGL.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libui.so` |
| `libGLESv1_CM.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libGLESv2.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libhwui.so` |
| `libGLESv2_dbg.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libEGL.so` |
| `libandroid_runtime.so` | 否 | 运行库加载失败 | 运行库加载失败 | tv-input 调用 dlopen |
| `libapk_security.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libbinder.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libui.so` |
| `libbluedroid.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libcamera_client.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libmedia.so` |
| `libcutils.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libbluedroid.so` |
| `libdbus.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libdvm.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libemoji.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libskia.so` |
| `libgui.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libcamera_client.so` |
| `libhardware_legacy.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libui.so` |
| `libharfbuzz.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libhwui.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libicui18n.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libharfbuzz.so` |
| `libicuuc.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libicui18n.so` |
| `libmedia.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libnfc_ndef.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libskia.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libui.so` |
| `libsqlite.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libstagefright_foundation.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libmedia.so` |
| `libstlport.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libGLESv2_dbg.so` |
| `libui.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libandroid_runtime.so` |
| `libutils.so` | 否 | 运行库加载失败 | 运行库加载失败 | `libapk_security.so` |

## 旧版其余 36 个文件

这部分包含原始 64 个文件中的另外 34 个，以及 libcurl.so 和 libdtv_getline.so。后两者另有 DTV 服务端用途。移除只指客户端私有目录。

| 文件 | 实机采样 | 旧版会话加载 | 旧版单独移除 | 候选版处理 |
|---|---|---|---|---|
| `libETC1.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libchromium_net.so` | 否 | 否 | 到达连接点 | 移除 |
| `libcrypto.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libcurl.so` | 否 | 否 | 到达连接点 | 移除 |
| `libdl.so` | 否 | 否 | 到达连接点 | 链接器内建，无需挂载 |
| `libdrmframework.so` | 否 | 否 | 到达连接点 | 移除 |
| `libdtv_getline.so` | 否 | 是 | 运行库加载失败 | 源码版临时副本 |
| `libexpat.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libgabi++.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libhardware.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libhttplive.so` | 否 | 否 | 到达连接点 | 移除 |
| `libjpeg.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libliveMedia.so` | 否 | 否 | 到达连接点 | 移除 |
| `liblog.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libm.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libmtal_dynamic.so` | 否 | 是 | 运行库加载失败 | 移除旧 JPEG 依赖后不再需要 |
| `libmtkcmpb.so` | 否 | 否 | 到达连接点 | 移除 |
| `libmtkmediaplayer.so` | 否 | 否 | 到达连接点 | 移除 |
| `libnativehelper.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libnetutils.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libpixelflinger.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `librtspplayer.so` | 否 | 否 | 到达连接点 | 移除 |
| `libsonivox.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libssl.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libstagefright.so` | 否 | 否 | 到达连接点 | 移除 |
| `libstagefright_amrnb_common.so` | 否 | 否 | 到达连接点 | 移除 |
| `libstagefright_avc_common.so` | 否 | 否 | 到达连接点 | 移除 |
| `libstagefright_enc_common.so` | 否 | 否 | 到达连接点 | 移除 |
| `libstagefright_omx.so` | 否 | 否 | 到达连接点 | 移除 |
| `libstagefright_yuv.so` | 否 | 否 | 到达连接点 | 移除 |
| `libsurfaceflinger_client.so` | 否 | 否 | 到达连接点 | 移除 |
| `libusbhost.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libvorbisidec.so` | 否 | 否 | 到达连接点 | 移除 |
| `libvospplayer.so` | 否 | 否 | 到达连接点 | 移除 |
| `libwpa_client.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |
| `libz.so` | 否 | 是 | 运行库加载失败 | 绑定源码版 |

## 候选版源码依赖复核

原厂 30 个文件以外，候选会话还载入 16 个绑定的 KitKat 平台库、1 份临时复制的源码版 libdtv_getline 以及新增的 libmt5880_ics_compat。逐一移走这 18 个文件也均在连接之前失败。下面一列只描述保留原有配置时去掉对应文件的结果。

| 文件 | 候选版单独移除 |
|---|---|
| `libETC1.so` | 运行库加载失败 |
| `libcrypto.so` | 运行库加载失败 |
| `libdtv_getline.so` | 运行库加载失败 |
| `libexpat.so` | 运行库加载失败 |
| `libgabi++.so` | 运行库加载失败 |
| `libhardware.so` | 运行库加载失败 |
| `libjpeg.so` | 运行库加载失败 |
| `liblog.so` | 运行库加载失败 |
| `libm.so` | 程序无法启动 |
| `libmt5880_ics_compat.so` | 程序无法启动 |
| `libnativehelper.so` | 运行库加载失败 |
| `libnetutils.so` | 运行库加载失败 |
| `libpixelflinger.so` | 运行库加载失败 |
| `libsonivox.so` | 运行库加载失败 |
| `libssl.so` | 运行库加载失败 |
| `libusbhost.so` | 运行库加载失败 |
| `libwpa_client.so` | 运行库加载失败 |
| `libz.so` | 运行库加载失败 |

单独去掉 libdl.so 的私有挂载后，原厂链接器仍能提供 dlopen、dlsym 等接口。候选版已取消该挂载，主系统保留自己的 libdl.so。移除旧 libmtal_dynamic.so 的前提是已经替换原厂 JPEG 库。

另见 [64 个原厂文件的用途和去向](ICS_COMPONENTS.md) 和 [替换为其他实现时的 ABI 风险](ICS_ABI_AUDIT.md)。
