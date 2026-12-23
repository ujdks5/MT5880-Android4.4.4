# MT5880 私有客户端能否只保留原厂 libandroid_runtime.so

2026-12-23，使用本机构建的 KitKat 产物和 QEMU ARM Cortex-A9（关闭 NEON）检查。范围限于 [ICS 清单](ICS_COMPONENTS.md) 的 30 个文件，不含主系统的 DTV、内核或 Mali 驱动。测试没有连接电视。

**结论**　当前 4.4.4 产物无法直接达成这一目标。仅保留原厂运行库的测试首先缺少 libbluedroid.so。再补入主系统没有的六个原厂库、其余使用 KitKat 时，加载出现 SIGSEGV。全部换用 KitKat 时，标准运行库缺少 a_inps_bind。当前保留 30 个文件，尚不能据此推断理论最小集合。

## 固定地址与接口差异

29 个共享库中有 27 个带 Android 旧版 PRE 标记。libandroid_runtime.so 的预链接基址为 0xa9700000，初始化数组及部分函数指针表已经写入绝对地址。即便源码实现重新提供同名函数，旧调用点仍可能跳到原来的地址。

原厂运行库有 1,655 个不同的未定义动态符号。比对本机 system/lib 目录下除同名运行库之外的 149 个共享库及源码版 libdtv_getline 后，251 个缺少同名导出。单独编译默认未安装的旧版 HarfBuzz 后，可提供其中 3 个名称。名称相同也不能保证参数约定、对象布局、符号可见性和预链接地址兼容。251 只是静态差异数，不能据此推算两个客户端要实现多少个函数。

按旧版库的基址、原导出偏移与消费方未定义符号交叉匹配，原厂运行库还有 61 个 GOT 表项指向已换版的 libusbhost、libnetutils、libnativehelper、libETC1、libjpeg、libm。整个保留集合有 529 个待核对位置，包含其他库中的 C++ 数据引用。这些是潜在风险，未证明电视路径会执行全部引用。此前通过的 23 个 dlsym 检查只证明入口可解析。

## 逐项替换实验

每次在独立临时根目录里替换一个文件，补入可用的 KitKat 传递依赖，主系统没有同名产物时测试移除。下表只列首先遇到的问题。多个库同时调整时，首个缺失的符号可能变化。

| 文件（共享库省略 .so） | 现象 |
|---|---|
| linker、libc、libstdc++ | 分别换用 4.4.4 后加载崩溃，三者一起替换也崩溃 |
| libandroid_runtime | 单换缺 atrace_setup，整套 4.4.4 缺 a_inps_bind |
| libapk_security、libbluedroid、libdbus、libnfc_ndef | 原厂运行库直接依赖，分别移除均加载失败 |
| libGLESv2_dbg、libemoji | 分别由旧 EGL、Skia 间接引入，移除后加载失败 |
| libharfbuzz | 额外源码编译成功，装入当前组合时缺 u_getIntPropertyValue_51 |
| libEGL | 缺 android::CallStack 构造函数 |
| libGLESv1_CM、libGLESv2 | 缺 egl_get_string_for_current_context |
| libui | 缺 atrace_setup |
| libbinder | 缺 report_sysprop_change |
| libcutils、libstlport | 缺 __strncpy_chk |
| libdvm、libutils | 缺 tgkill |
| libcamera_client | 缺 IGraphicBufferProducer::asInterface |
| libgui | 缺 Fence::getFlattenedSize |
| libhardware_legacy | 缺 __system_property_serial |
| libhwui | 缺 abs |
| libicui18n、libskia | 缺 ICU 51 C++ 接口 |
| libicuuc | 缺 __strncat_chk |
| libmedia | 缺 IPCThreadState::getCallingPid |
| libsqlite | 缺 malloc_usable_size |
| libstagefright_foundation | 缺 RefBase::renameRefs |

## 两个不带 PRE 标记的库

原厂 libandroid_runtime.so 的 DT_NEEDED 同时列出 libapk_security.so 和 libbluedroid.so。两个库均无 PRE 标记。分别从离线测试目录移走其中一个，dlopen 均在加载依赖时失败。是否需要固定地址和是否必须提供该库是两个独立问题。

| 库 | 原厂运行库通过 R_ARM_JUMP_SLOT 引用的函数 | 当前判断 |
|---|---|---|
| libapk_security.so | checkMtkSignedAPK | 厂商接口，当前 4.4.4 公共库无对应导出 |
| libbluedroid.so | bt_enable、bt_disable、bt_is_enabled | [AOSP 4.0.4 的实现](https://android.googlesource.com/platform/system/bluetooth/+/android-4.0.4_r2.1/bluedroid/bluetooth.c) 包含三个入口，尚未验证本板适配 |

## APK 安装与私有依赖

主系统 PackageManagerService 的 GET_CERTIFICATES 为 true，安装扫描、同包升级和共享 UID 有证书与签名校验。参见 [AOSP 4.4.4 的 PackageManagerService](https://android.googlesource.com/platform/frameworks/base/+/android-4.4.4_r1/services/java/com/android/server/pm/PackageManagerService.java) 及 [AOSP 应用签名说明](https://source.android.com/docs/security/features/apksigning)。

两个电视客户端的源码没有直接调用 checkMtkSignedAPK。原厂 libandroid_runtime.so 将 libapk_security.so 列为 DT_NEEDED，且为 checkMtkSignedAPK 保留 R_ARM_JUMP_SLOT。单独移走该库后 dlopen 失败。未确认厂商检查的默认策略，未修改任何签名检查。

## 已修复的会话崩溃

在隔离环境给 tv-input session 输入合法请求 1，原有源码版 getline 的地址与预链接调用点不一致，触发 SIGSEGV。原厂对照组能走到 RPC 连接。现在使用本机 Clang 22.1.8 指定 Thumb 入口偏移 0x6e9，启动时在私有 tmpfs 副本附加原厂基址 0x9ec00000 的 PRE 标记。KitKat dtv_svc 继续使用无标记的普通 ELF。打包核对入口与原厂 GOT，未改动原厂二进制。

运行 `device/hisense/mt5880/tests/qemu/check.sh` 可复查入口、有效请求和 RPC 连接尝试。无 DTV 服务器时 connect 返回 ENOENT，客户端以 3 退出，与原厂对照一致。这只验证到发起连接。实际选源、音视频响应和硬解未在电视上验证。

## 进一步精简的条件

优先取得匹配版本的 MTK 客户端源码或 DTV RPC 协议定义，用 KitKat 重编输入和播放客户端。若必须沿用原厂运行库，需要逐项解决预链接地址与旧 ABI 兼容性，并测试实际调用，尤其是播放初始化、送帧、暂停、时间戳和停止。不要把只通过加载的组合认定为可用固件。
