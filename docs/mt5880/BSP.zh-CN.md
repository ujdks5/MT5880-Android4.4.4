# 为另一台电视更换板级依赖

[English](BSP.md) · [中文首页](../../README.zh-CN.md) · [44 个文件清单](FACTORY_FILES.md)

参考板是海信 LED42L288。使用同一套板级文件时可直接按首页构建。换板时，请在独立工作目录中保留原厂备份和恢复方法，确认主板版本、面板型号、内核配置及实际分区表。仅凭 MT5880 型号无法确认兼容性。

## 1. 按用途放置文件

仓库不要求原厂 BSP 使用特定目录结构，也没有统一提取脚本或绑定原机哈希的清单。先在目标板 BSP 中按用途找到对应文件，再对照[清单](FACTORY_FILES.md)放入仓库。以下示例仅演示两个文件如何对应，源路径需自行改成实际位置。

```bash
S=vendor/hisense/mt5880/stock
D=device/hisense/mt5880
cp /path/to/board/kernel/uImage "$S/kernel"
cp /path/to/board/gpu/ump.ko "$D/prebuilt/modules/ump.ko"
```

- 内核、电视与音频模块、DTV 服务和 Mali 用户态库放入 `$S`。GPU、UMP 和无线模块放入 `$D/prebuilt/modules/`。内核、六个模块和相应用户态组件应来自相互兼容的版本。保留 `dtv_svc`、`linker` 的可执行权限。
- 原厂目录不同但接口相同时，沿用仓库目标名即可。模块名、SONAME 或依赖不同，需同步修改 [vendor-mt5880.mk](../../vendor/hisense/mt5880/vendor-mt5880.mk)、[Android.mk](../../vendor/hisense/mt5880/Android.mk)、[aosp_mt5880.mk](../../device/hisense/mt5880/aosp_mt5880.mk) 和加载脚本。重命名无法改变二进制接口。
- 使用干净的 `$S/ics/system/` 放置同一固件的 `bin/linker` 及客户端需要的 `lib/*.so`。清理上块板遗留的文件，构建会收录该目录下所有 `.so`。私有文件安装在 `/system/lib/mt5880/ics/`，只用于 tv-input 会话和 avcserve。请勿覆盖 KitKat 的全局 linker 和平台库。

## 2. 逐项核对板级配置

下表的 D 为 `device/hisense/mt5880`，V 为 `vendor/hisense/mt5880`。表内数值只属于参考板。

| 部分 | 要核对的文件和参数 |
| --- | --- |
| 引导与分区 | D 下的 `BoardConfig.mk`、`init.system.rc`、`fstab.mt5880`、`package.py`。本板使用 Linux 3.0.13 uImage，基址 0x10000000、页大小 2048，p5 为 16 MiB boot，p6 为 500 MiB ext4 system。同步核对启动头、偏移、命令行、分区容量和模块 vermagic。 |
| 显示与 GPU | D 下的 `etc/script/mt5880_av.sh`、`init*.rc` 和 V 下的 `gralloc.cpp`、`hwcomposer.cpp`。核对加载顺序、OSD 尺寸、帧缓冲、设备权限及 UMP 与 Mali 接口。`ump_link_copy.py` 对本板的链接副本修正符号表，换库后复核是否仍需修正。 |
| 网络与遥控器 | D 下的 `etc/script/busyboot_net.sh`、`etc/wifi/`、`etc/mtkinp_events.kl`。当前模块是 MT7601U，接口为 wlan0 或 ra0，驱动为 WEXT。换芯片时同步调整固件、接口名、服务和打包文件名。 |
| 电视、面板与音频 | D 下的 `etc/script/mt5880_dtv.sh` 和 V 下的 `avc19/`、`audio_hw.c`、`inputs/tv-input.c`。核对主次设备号、MTAL ioctl、GPIO、功放、PCM 设备和输入编号。与 Settings 的 TvSourceActivity 保持一致。 |
| EEPROM | 本板只读采样 0、3、4 号区，长度依次为 2976、4096、192 字节，供服务使用临时副本。按目标板重新确认节点和长度，保留目标机自己的校准数据。 |

## 3. 核对 ICS 接口，再构建

[ics-shared.txt](../../vendor/hisense/mt5880/ics-shared.txt) 列出 16 个可复用的 KitKat 平台库和源码版 getline 库。旧 linker 提供 libdl 接口。部分旧库含预链接地址，换固件时须重新核对符号、依赖和地址。参考板的 `libandroid_runtime.so` 在文件偏移 `0x1701ac` 处保存 `0x9ec006e9`，对应基址 `0x9ec00000` 和带 Thumb 标志的 getline 入口。详见 [ABI 试验](ICS_ABI_AUDIT.md)。

若目标板不同，联动检查 V 下 `Android.mk` 的 `0x6e8` 段偏移、D 下 `etc/script/mt5880_dtv.sh` 的 PRE 标记、`package.py` 及 `tests/qemu/{check.sh,compat.c}`。若厂商 RPC 接口已改变，还需移植客户端。打包时仍会核对镜像内容、加载地址和接口约束，遇到失败应按目标板修正对应配置。

换板使用全新输出目录，避免混入旧板产物。按[首页](../../README.zh-CN.md)准备密钥和工具后执行 `JOBS=20 device/hisense/mt5880/build.sh`，再运行离线测试。离线通过后仍须在目标板分别确认启动、ADB、显示、背光、音频、输入切换与解码。仓库没有通用刷机步骤。
