# MT5880 Android 4.4.4 构建修改与调优记录

更新日期：2026-12-23

## 构建条件（MT5880，KTU84P，API 19）

先阅读[构建说明](../../README.zh-CN.md)和[换板指南](BSP.zh-CN.md)。构建机使用 Linux x86_64、JDK 7、Python 2.7 和 3、ext4 工具与支持 ARM 的 QEMU。脚本中的工具路径需要按主机环境配置。

准备好设备依赖、网络配置和 ADB 公钥后，在移植源码根目录运行 `JOBS=20 ./device/hisense/mt5880/build.sh`。省略 JOBS 也是 20。只编译指定模块可运行 `JOBS=20 ./device/hisense/mt5880/build.sh mksh`，此时不打包镜像。

### 私有运行库复核（2026-12-23）

[逐项替换与预链接测试](ICS_ABI_AUDIT.md) 确认原厂运行库依赖固定地址。已修复有效信号源请求进入 getline 时的崩溃。KitKat 使用普通源码版 ELF，客户端在 tmpfs 中为同一产物附加 ICS 预链接标记。16 个平台库按清单绑定，libdl 接口由旧 linker 内建。QEMU 有效请求已走到 RPC 连接，其他固定地址引用和真机播放仍待验证。此次未调整 APK 校验。

[逐项移除复测](ICS_USAGE.md) 显示，旧私有目录内的 libdl.so 在会话中没有被映射。已去掉该挂载，主系统文件保持不变。

### 电视功能与原厂依赖（2026-12-23）

本轮使用 `JOBS=20 ./device/hisense/mt5880/build.sh` 增量重建。完整系统使用配套的 `boot-system.img` 与 `system.img`。前者通过 `init.system.rc` 只读挂载 p6，/data 和 /cache 仍为临时文件系统。独立的 `boot.img` 只用于诊断。电视当前的旧 p5 启动脚本会单独取出调试包，不能据此假定只换 p6 可以启动。

旧 `dtv.tar.gz` 为调试时的临时运行目录，带有这台电视的 EEPROM 样本、运行库、测试程序和覆盖系统文件的脚本。新镜像不带该归档或 EEPROM 样本。已从启动流程移除旧 `p5-extra.rc` 和 `mt_desktop.sh`，不执行 p6-start、临时替换 app_process、切换 adbd 或挂载替换显示库。保留系统原有的认证 ADB。TvProbe 由 `vendor/hisense/mt5880/tvprobe/TvProbe.java` 编译，安装在 `/system/etc/mt5880-p5/tvprobe.jar`，只供手动诊断。JAR 封装不同，classes.dex 和设备一致。

| 功能 | 从源码构建的部分 | 原厂依赖 |
| --- | --- | --- |
| DTV 启动 | `mt5880_av.sh` 加载模块，`mt5880_dtv.sh` 准备私有目录，检查字体、就绪文件和 DTVService 套接字。仅给 dtv_svc 预加载 `dtv_ipc.c` 生成的 `libmt5880_dtv_ipc.so`，补上 shmat、shmdt。私有 libdtv_getline 和 libcurl 由源码编译 | dtv_driver.ko、mtk_mmap.ko、dtv_svc 和 libnetmagic.so |
| 背光与待机 | `avc19/lights.c` 分别构建 lights HAL 与 panel-broker。后者通过 /dev/mtal 控制背光。mt_standby 监听电源键 | 原厂面板和按键驱动、DTV 初始化 |
| 功放与音频 | mt5880_speaker 控制功放，audio.primary.mt5880 通过 tinyalsa 播放 PCM | /dev/mtal、snd-mtk.ko 和 DTV 音频初始化 |
| HDMI、VGA 与 H.264 | 设置中的 TvSourceActivity、tv-input、avcserve 和 `avc19/plugin.cpp` 生成的 libstagefrighthw.so。KitKat 的 libstagefright_omx 和 libstagefright_foundation 也由源码构建 | ICS 的 libandroid_runtime.so 提供输入和播放接口，客户端经 RPC 连接 dtv_svc |
| 图形 | gralloc、hwcomposer、SurfaceFlinger、libhwui 和 libandroid_runtime。移除会遮蔽 Mali 的 libGLES.so 软件链接，启用 GLES 2.0、禁用 Zygote 预加载 GL 和不稳定的离屏截图 | ump.ko、mali_dual.ko、libUMP、libMali 及 EGL/GLES 1、2 用户态库。GPU 节点归 1000:2901，权限 0660 |

原厂组件位于 `vendor/hisense/mt5880/stock` 和 `device/hisense/mt5880/prebuilt/modules`。原有 64 个 ICS 文件中，16 个改用 4.4.4 源码产物，1 个由链接器内建，17 个已移除，`stock/ics/system/` 只保留旧 linker 与 29 个库。[逐项清单](ICS_COMPONENTS.md) 记录了每个文件的去向及保留原因。稀疏 system.img 从 125,068,040 字节减至 118,080,236 字节，原始分区大小不变。

运行时只在 `/mnt/mt5880-ics` 中为 avcserve 和 tv-input 的会话进程提供旧 linker 和库，KitKat 的 mediaserver 与 Zygote 沿用平台库。旧 linker 要求这两个客户端为 ET_EXEC。DTV 私有目录在 tmpfs 中，启动脚本只读取本板 EEPROM 的 2976、4096、192 字节，移除临时设备节点后才启动中间件。中间件修改副本不会持久化。

验收时 `package.py` 回读两份 ramdisk、系统文件和字体链接，检查驱动、私有库、服务、TvProbe 和稀疏镜像往返转换。QEMU Cortex-A9 关闭 NEON 后验证了图形、音频、灯光、OMX 插件及 ICS RPC 入口可加载。旧库会报 text relocations。原厂字体初始化的离线测试中，缺 DroidSans.ttf 或 DroidSansFallback.ttf 时返回 -102，两者齐全时返回 0。未刷机，未在线验证 EEPROM 读取、面板、待机、功放、输入切换和硬解。

### 兼容库与独立启动工具

- 可单独运行 `JOBS=20 ./device/hisense/mt5880/build.sh libmt5880_dtv_ipc libmt5880_ics_compat libdtv_getline libcurl mt5880-busybox`。更新正式镜像请再运行一次不带模块名的构建。构建脚本使用树内文件，无需读取电视或外部调试包。
- `vendor/hisense/mt5880/Android.mk` 编译 `dtv_ipc.c` 和 `dtv_getline.c`。前者用 ARM Linux 系统调用实现 SysV 共享内存的连接与分离，后者实现两个原厂调用方导入的 getline。打包会校验共享库和 obj/lib 产物一致，并检查 IPC 两个动态导出。
- `external/curl` 使用 [curl-7_21_6](https://github.com/curl/curl/tree/curl-7_21_6) 的 lib 和 include，保留固件对应的 7.21.6 接口，使用平台 OpenSSL、zlib 和 ARM32 配置。原厂 ICS 缺少 ENGINE 和 SRP 导出，私有构建关闭这两项。此版 libcurl 只安装到 /system/lib/mt5880，供 dtv_svc 使用。
- `ics-shared.txt` 将 libssl、libcrypto、libm 等 16 个平台库绑定到客户端的 /vendor/lib，并在该目录单独准备 libdtv_getline 的临时副本。私有 `libmt5880_ics_compat.so` 编译 KitKat Bionic 的缓冲区检查函数并在失败时终止进程。仅编译检查函数自身时取消自动插入检查，以免递归调用。tv-input 父进程与主系统不预加载该库。
- `external/busybox` 与 `external/musl` 分别来自 [BusyBox 1.37.0](https://busybox.net/downloads/busybox-1.37.0.tar.bz2) 和 [musl 1.2.5](https://musl.libc.org/releases/musl-1.2.5.tar.gz)。`busybox.config`、`build-busybox.sh` 和 `busybox-cc` 在 obj/MT5880_BUSYBOX 独立构建静态 ARMv7 程序，使用本机 Clang 22、r25c Linux 头文件、LLD 和 builtins。ramdisk 的 sh 使用 BusyBox ash，挂载后 /system/bin/sh 仍为 mksh。原 1.18.5 的 catv 和 length 小工具在新版中已移除，当前引导脚本不使用它们。
- 运行 `device/hisense/mt5880/tests/qemu/check.sh` 可离线验证 BusyBox 脚本语法、两套环境的 getline、客户端缓冲区检查函数与 23 个厂商接口的加载，以及 KitKat 的 curl 初始化、共享内存双映射和分离。测试使用独立 IPC 和网络命名空间，不访问电视。

### 工具链和兼容性

- 设备脚本默认启用 `USE_NDK_CLANG=1`。除下述两个 RenderScript 位码库外，主机及设备的 Clang 编译入口均为 `/usr/bin/clang` 和 `/usr/bin/clang++` 22.1.8。树内 Clang 构建产物使用独立变量，避免生成 clang++ 链接时写到系统编译器目录。
- `NDK_R25C` 指向 Android NDK 25.2.9519653，需按本机 NDK 安装目录设置。Clang 目标为 `armv7a-linux-androideabi19`，使用 r25c sysroot 和 LLD，归档、裁剪和符号处理使用 r25c 的 llvm-ar、llvm-strip 和 llvm-objcopy。mksh 还链接了 r25c 的 ARM builtins 和 libunwind。工具链目录中的 14.0.7 是 NDK 自带运行库与 LLD 的版本。
- 平台优先使用树内 Bionic 头文件、启动对象和平台库。普通主机 GCC 模块仍由系统 GCC 构建。`build/core/binary.mk` 兼容列表中的 GCC 模块使用系统 ARM GCC/G++ 15。Clang 处理旧汇编语法时通过 `device/hisense/mt5880/toolchain/arm-as/as` 调用 GNU ARM 汇编器，可用 `MT5880_ARM_AS` 指定路径。C/C++ 基线为 ARMv7-A、softfp、VFPv3-D16，MT5880 不支持 NEON。
- 对相同的 ARM 目标传入 `+long64` 后，树内 Clang 3.1 前端的 `__SIZEOF_LONG__` 为 8，本机 Clang 22 仍为 4，树内 llvm-link 读取新位码时返回 `Unknown bitstream version`。仅 `libclcore.bc` 与 `libclcore_debug.bc` 使用树内 Clang 3.1 编译运行库 C 源码，配合树内 llvm-as、llvm-link 和 bcc_strip_attr 生成旧格式位码。修改 `frameworks/rs/driver/runtime` 后可运行 `JOBS=20 ./device/hisense/mt5880/build.sh libclcore.bc libclcore_debug.bc` 验证，再运行不带模块名的构建命令刷新镜像和 libbcc.sha1。已验证首次从源码编译触发 20 次旧 Clang 调用，使用 make 的 `-W frameworks/rs/driver/runtime/rs_allocation.c` 模拟修改后只触发 2 次，两份输出均与之前版本的 SHA-256 一致。
- 本轮修复了 HarfBuzz 24 位写入、WebRTC 内联汇编与函数类型、Skia 和 STLport 模板、音视频头文件、init 日志回调、RIL 声明及工具箱等兼容性问题。原厂 libUMP.so 的动态符号表头不被 LLD 接受，`ump_link_copy.py` 只修正链接副本的 sh_info。system 镜像仍使用原厂文件。

### mksh 与资源

- `external/mksh/src` 来自 [mksh R59c 源码包](https://deb.debian.org/debian/pool/main/m/mksh/mksh_59c.orig.tar.gz)，[发行包 SHA-256](https://raw.githubusercontent.com/freebsd/freebsd-ports/main/shells/mksh/distinfo) 为 `77ae1665a337f1c48c61d6b961db3e52119b38e58884d1c89684af31f87bc506`。上游版本字符串为 `R59 2020/10/31`。Android.mk 运行 build-android.sh，在中间目录调用上游 Build.sh，使用平台 CRT 和自生成信号表，避开 API 19 libc 仅 32 项的 sys_signame/sys_siglist。系统分区 `/system/bin/sh -> mksh`，保留 `/system/etc/mkshrc`。独立启动的 ramdisk 继续使用 BusyBox。
- 已从 AOSP `android-4.4.4_r1` 的 [frameworks/base](https://android.googlesource.com/platform/frameworks/base/+/android-4.4.4_r1/)、[Launcher2](https://android.googlesource.com/platform/packages/apps/Launcher2/+/android-4.4.4_r1/) 和 [Settings](https://android.googlesource.com/platform/packages/apps/Settings/+/android-4.4.4_r1/) 恢复缺失的 drawable。移走 1,069 个内容相同的透明占位文件，补入 5,252 个原始文件。逐字节核对五个 res/drawable* 目录组，framework-res 5,482 个、SystemUI 908 个、Keyguard 209 个、Launcher2 315 个、Settings 636 个，共 7,550 个全部一致。SystemUI 的 status_bar_closed_default_background 只出现在注释，核心资源的同名项已在 values/colors.xml 定义。
- 修复 64 位主机 aapt 识别红色九宫格边界时的符号扩展，保留原始 PNG。产品仍按 mdpi、nodpi 和配置的语言筛选 APK 资源。
- 纯电视仍保留 telephony-common 与 voip-common。之前镜像中两者共约 543 KiB。services.jar 和 Settings.apk 分别直接引用前者的 5 和 9 个类，前者直接引用后者的 8 个类。系统已设置 ro.radio.noril 和 ro.carrier=wifi-only，但 SystemServer 仍注册 TelephonyRegistry。

### 2026-12-23 分阶段验证记录

- 从空 target 开始分阶段构建，最终 `JOBS=20 ./device/hisense/mt5880/build.sh` 通过。执行跟踪中只有上述两个位码库调用树内 Clang，未发现调用 GCC 目录中的 ARM as。主机工具沿用已有缓存并重新编译了 aapt。最终版本通过增量重建。
- `out/mt5880-port/images/SHA256SUMS` 中四份镜像校验通过，ext4 只读检查与 sparse 往返比对均通过。从 system.raw.img 读回的 mksh、mkshrc、两个位码库、libbcc.sha1.so、原厂 libUMP.so 和五个资源 APK 均与目标目录一致，合计 613 个九宫格 PNG 均有 npTc 信息。
- QEMU 7.2 Cortex-A9 关闭 NEON 后，使用本次构建的 linker 和 libc 验证了 shell 启动、算术、UTF-8、信号及启动脚本语法。旧式 ARM sigsuspend 在该模拟器返回 EFAULT，管道和子进程测试单独通过测试库转用 rt_sigsuspend。该库未进入镜像。尚未刷机或验证实机启动。

## MT5880 无 NEON 构建

- 主机 GCC 15 编译主机工具。ARM 端保留 Clang 22 和 NDK r25c 的 LLD，GCC 模块使用系统的 `arm-none-eabi-gcc` 和 `arm-none-eabi-g++` 15.2。平台继续使用 Bionic 头文件和启动对象。切换工具链后请使用独立的干净目标目录，避免混用旧产物。
- `obj/MT5880_D16/libgcc.a` 取自系统 GCC 15 的 softfp 多库版本。构建脚本从源码重编异常展开部分以支持位置无关代码和 D0–D15，并恢复 KitKat 的编译器辅助符号可见性。静态 BusyBox 也使用此副本。源码来源和许可见 [gcc15](../../device/hisense/mt5880/toolchain/gcc15/README.md)。
- OpenSSL 1.0.1e 保留整数汇编。两个以 `_neon` 结尾的 GHASH 导出名指向 4 位表实现，便于旧客户端解析符号。RenderScript、WebP、Pixman、PixelFlinger 按板级能力选择源文件。
- 独立 C 工具可在编过 `device/hisense/mt5880/build.sh mksh` 后，使用 `device/hisense/mt5880/toolchain/ndk-d16-cc` 作为编译和链接驱动。它使用 NDK r25c 的 API 19 Clang 和上面的平台启动对象、运行库。第三方库的汇编需要单独检查。隔离的 OpenSSL 3.5 保留标量汇编，使用 `__ARM_ARCH__=6` 和 `__ARM_MAX_ARCH__=6` 排除 NEON 与 D32 分支，编译器仍以 ARMv7-A 为目标。没有修改全局 NDK。
- 平台源码构建的可执行文件、共享库和 BusyBox 在去符号前调用 [check-d16.py](../../device/hisense/mt5880/toolchain/check-d16.py)。单独编译时可运行 `python3 device/hisense/mt5880/toolchain/check-d16.py 文件名`。这项反汇编检查依赖 ARM 映射符号，不能证明去符号的闭源库、运行时生成的代码或 APK 中的预编译库完全兼容。

## 2026-12-26 启动和媒体回归检查

从空的目标目录执行 `JOBS=20 device/hisense/mt5880/build.sh`，主机工具可复用缓存。打包时检查 init、adbd、healthd 和 BusyBox 均无 PT_INTERP。试运行镜像 `boot-system.img` 将 p6 按只读方式挂载到 `/system`，并使用临时的 data 和 cache。基础调试镜像 `boot.img` 不加载这份挂载配置。

- MT5880 的 `/system/bin/toybox` 接管 71 个既有命令，另装 31 个常用命令链接。`/system/opt/bin/toybox` 是兼容链接。打包会从 ext4 逐项核对 [命令清单](../../external/toybox/mt5880-applets)，拒绝残留 Toolbox。显式调用 `/system/bin/toolbox 命令` 的外部脚本需要改为直接调用命令或使用 `toybox 命令`。
- 保留 [16 个 KitKat 命令实现](../../external/toybox/kitkat-applets)，包括支持旧参数的 hd 和使用旧版 SELinux API 的 restorecon。将它们编译成静态对象，注册进 Toybox 命令表。镜像中没有独立的 Toolbox 程序。其余同名命令遵循 Toybox 的选项和输出格式。早期 ramdisk 仍用静态 BusyBox。
- Bionic 为 MT5880 使用独立的 ARM 汇编 memmove 和 bcopy。重叠区按方向复制，不重叠时复用 memcpy。memcmp 和 __memcmp16 在寄存器内选择第一个不同元素，memset 为不足四字节的填充单独处理。
- zlib-ng 的 libz 共享库、静态库和 libunz 都使用 [ARM 标量汇编](../../external/zlib/arch/arm/mt5880.S) 处理 Adler-32 块、哈希表滑动和对齐的 LZ77 匹配。非对齐匹配和短校验保留通用实现。CRC-32 沿用现有软件实现。
- 系统 OpenSSL 1.0.1e 恢复 SHA-512 整数汇编。移除 NEON 分派时缺失的四字节已补齐，使用 ADR 按标签定位常量表。隔离版 OpenSSL 3 和 curl 的启动脚本只为各自进程设置库路径。

`vendor/hisense/mt5880/avc19/Android.mk` 选择 `plugin.cpp` 和 `server.c`，分别生成 libstagefrighthw.so 和 avcserve。媒体服务使用平台 OMXMaster 加载插件。插件提供 H.264 的 Surface 输出，视频走电视硬件层。原厂 dtv_svc、驱动和私有 ICS 库仍参与运行。打包检查解码器顺序、插件入口、服务程序、启动类路径和关键文件回读。

在完整构建之后可按以下顺序运行本地测试。将 QEMU_ARM 设为 qemu-arm-static 的实际路径，系统模拟器和内核路径也应按本机安装位置填写。

```bash
d=device/hisense/mt5880
JOBS=20 "$d/build.sh" mt5880-native-test
"$d/tests/qemu/check.sh"
"$d/tests/qemu/native.sh"
python3 "$d/tests/qemu/boot.py" --emulator /path/to/emulator-arm \
    --kernel /path/to/goldfish/arm/kernel-qemu-armv7
```

使用 `--debug-boot` 测试独立调试镜像并确认没有挂载 p6。试运行镜像的启动检查可额外加 `--probe-toybox`，只在临时 ramdisk 副本内启动测试服务，检查 getprop、setprop、start 及 md5。发布镜像的原样启动检查应单独运行。

前两组测试在 Cortex-A9 关闭 NEON 的用户态环境检查内存、字符串、原生服务依赖和 OMX 实例生命周期。最后一项用 KitKat Goldfish 内核、原始试运行 ramdisk 和模拟 SD 卡上的 p6，检查 ext4 只读挂载、adbd 和板级脚本启动。模拟器单独使用与原厂无 SELinux 内核相符的启动参数，发布镜像保持原命令行。模拟器没有 MT5880 的 DTV、Mali 和 Wi-Fi 硬件。仍需在电视上验证 sys.boot_completed、桌面、实际解码及电源键待机唤醒。
