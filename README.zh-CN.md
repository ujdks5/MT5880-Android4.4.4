# 海信 MT5880 电视 · Android 4.4.4

[English](README.md) · **简体中文** · [更换板级依赖](docs/mt5880/BSP.zh-CN.md) · [移植记录](docs/mt5880/README.md)

面向海信 **LED42L288** 的精简 AOSP KitKat 源码树。产品为 `aosp_mt5880-userdebug`，基于 KTU84P（API 19），使用 Dalvik、Linux 3.0.13 和 32 位 ARMv7-A。仓库带有这块主板的内核、驱动和厂商运行库，构建时无需连接电视。

**验证范围**　早期调试版在这台电视上运行过。当前候选版完成了本地增量构建、镜像回读和 QEMU 离线测试，尚未在实机启动。即使 SoC 相同，面板、分区和厂商接口也可能不同。换板前请先看[板级适配指南](docs/mt5880/BSP.zh-CN.md)。

## 功能与限制

| 功能 | 当前范围 |
| --- | --- |
| 调试与网络 | MT7601U、WEXT、WPA2-PSK、DHCP，启用公钥认证的 TCP ADB，端口 5555。仅在可信局域网使用。 |
| 界面与图形 | Launcher2、Settings、TvIme、遥控器键位，Mali 双核驱动、UMP、EGL、OpenGL ES 2.0 和 HWUI。当前禁用不稳定的离屏截图。 |
| 电视功能 | 已接入背光、待机、扬声器、PCM 音频以及 HDMI 1、HDMI 2 和 VGA 选择。通过原厂 DTV 服务控制硬件，尚未实现广播搜台和频道管理界面。 |
| H.264 硬解 | MediaCodec 经 `OMX.MTK.Video.Decoder.H264`、avcserve 和 DTV 服务输出到独立视频层。实机调试版的 1080p 五参考帧样片播放至结尾。 |
| 系统工具 | 系统 shell 为 mksh R59c。早期启动环境使用静态 BusyBox 1.37.0 和 musl。TvProbe、输入客户端和 IPC 兼容库均从源码编译。 |
| 存储 | 试运行配置只读挂载系统分区，使用 tmpfs 提供 256 MiB 的 `/data` 与 32 MiB 的 `/cache`。重启后应用和设置不会保留。 |

**1080p 的边界**　实机 High@5.0、1920×1080、29.97 fps、5 参考帧的样片完成 180 帧，耗时 6548 ms，解码中断计数从 864 增至 1044。强制送入 6 参考帧样片时两次均停在约 66 ms，7 参考帧时没有新增解码中断。当前硬件和驱动组合无法可靠处理这些码流。[SPS 检查](vendor/hisense/mt5880/avc19/hd_sps.h) 对 1080p 拒绝 6 个及以上参考帧或 DPB 大于 5 的码流。高等级路径还要求逐行、8 位 4:2:0、编码尺寸 1920×1088、帧率不超过 30 fps、Level 不高于 5.0。没有提供 4K 或 HEVC 硬解路径。

**CPU**　实机没有报告 NEON，执行 NEON 指令触发 `SIGILL`。构建使用 softfp 和 VFPv3-D16，依赖 NEON 的应用或库需要提供兼容实现。

## 构建

验证环境为 x86_64 Linux（Solus 4.9）、GCC/G++ 15.2、GNU Make 4.4.1、JDK 7（Zulu 7u292）、Python 2.7.18 和 Python 3。准备 Bash、Bison、Flex、zip/unzip、OpenSSL、readelf、e2fsck、debugfs、img2simg、ADB 和 GNU ARM 汇编器。Python 2.7 所在目录须提供带 zlib 和 zipfile 的 `python` 命令。

- 安装 Android NDK r25c（25.2.9519653）和主机 `/usr/bin/clang`、`/usr/bin/clang++` 22.1.8。NDK 提供 sysroot、LLD 和工具。安装系统 ARM GCC/G++ 15.2、GNU ARM binutils（`arm-none-eabi-` 前缀）和 `/usr/bin/llvm-objcopy` 22。
- 仅 `libclcore.bc` 和 `libclcore_debug.bc` 由树内 Clang 3.1 从源码生成，以兼容旧 RenderScript 的 `+long64` 和位码格式。其余 Clang 调用使用主机 22.1.8。Bionic、LLVM 等使用系统 `arm-none-eabi-gcc` 和 `arm-none-eabi-g++` 15 编译，链接用 Clang 和 LLD。
- 在源码根目录执行以下命令，按本机安装位置修改路径。首次构建前可设置 `MT5880_TARGET_DIR`，将目标产物放到空间充足的独立目录。

```bash
export MT5880_JDK=/opt/jdk7
export MT5880_PY2_BIN=/opt/python2.7/bin
export NDK_R25C="$HOME/Android/Sdk/ndk/25.2.9519653"
adb start-server
device/hisense/mt5880/create_test_keys.sh
python3 device/hisense/mt5880/wifi_config.py
JOBS=20 device/hisense/mt5880/build.sh
```

签名脚本在本地生成开发密钥。Wi-Fi 脚本会询问 SSID 和密码，覆盖 `~/.config/mt5880/wpa.conf`。已有配置时可以跳过对应准备步骤，用 `MT5880_WIFI_CONF` 和 `MT5880_ADB_PUB` 指定配置文件及 ADB **公钥**的绝对路径。公钥默认取自 `~/.android/adbkey.pub`。启动镜像含 Wi-Fi PSK 和已授权的 ADB 公钥，请勿公开镜像、私钥或本地配置。

只编译模块时可运行 `JOBS=20 device/hisense/mt5880/build.sh mksh tv-input avcserve libstagefrighthw`。更新镜像须再次运行不带模块名的构建命令。

## 产物与测试

产物位于 `out/mt5880-port/images/`。完整系统需要同一批的 `boot-system.img` 和 `system.img`（Android sparse）或其展开版本 `system.raw.img`（ext4）。单独的 `boot.img` 只用于启动和网络诊断。构建脚本不会刷机。

```bash
(cd out/mt5880-port/images && sha256sum -c SHA256SUMS)
# 可选，需要 qemu-arm-static 和可用的用户及 IPC 命名空间
device/hisense/mt5880/tests/qemu/check.sh
```

可用 `QEMU_ARM` 指定模拟器路径。已运行兼容系统的电视可通过 `adb connect TV_IP:5555` 和 `adb -s TV_IP:5555 shell` 调试，把 `TV_IP` 换成电视的局域网地址。

## 资料与联系

[构建改动](docs/mt5880/BUILD_CHANGES.md) · [44 个板级文件](docs/mt5880/FACTORY_FILES.md) · [旧版运行库取舍](docs/mt5880/ICS_COMPONENTS.md) · [授权与分发说明](NOTICES.md)

原厂二进制的公开再分发许可尚未确认，公开仓库前需单独核实。联系 [ezra8kaparker@hotmail.com](mailto:ezra8kaparker@hotmail.com)。
