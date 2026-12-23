# LED42L288 board files · 板级文件清单

[English guide](BSP.md) · [中文换板指南](BSP.zh-CN.md)

The 44 files below are included for this board. Paths describe this repository only.
以下 44 个文件已随参考板放入仓库。表中只列仓库目标目录，其他电视的 BSP 路径和文件数量可以不同。

- **S** = [vendor/hisense/mt5880/stock](../../vendor/hisense/mt5880/stock)
- **M** = [device/hisense/mt5880/prebuilt/modules](../../device/hisense/mt5880/prebuilt/modules)

| Role / 用途 | Directory / 目录 | Files / 文件 | Count / 数量 |
| --- | --- | --- | ---: |
| Linux 3.0.13 uImage / 内核 | S | `kernel` | 1 |
| TV, memory and audio / 电视、内存和音频 | S | `dtv_driver.ko`, `mtk_mmap.ko`, `snd-mtk.ko` | 3 |
| DTV service / 电视服务 | S | `dtv_svc`, `libnetmagic.so` | 2 |
| Mali userspace / 图形库 | S | `libUMP.so`, `libMali.so`, `libEGL_mali.so`, `libGLESv1_CM_mali.so`, `libGLESv2_mali.so` | 5 |
| GPU modules / 图形驱动 | M | `ump.ko`, `mali_dual.ko` | 2 |
| Wi-Fi / 无线网卡 | M | `mt7601Usta.ko` | 1 |
| ICS loader / 私有加载器 | S/ics/system/bin | `linker` | 1 |
| ICS client libraries / 私有客户端库 | S/ics/system/lib | [Full list below / 详见下表](#ics) | 29 |

## ICS


```text
libEGL.so
libGLESv1_CM.so
libGLESv2.so
libGLESv2_dbg.so
libandroid_runtime.so
libapk_security.so
libbinder.so
libbluedroid.so
libc.so
libcamera_client.so
libcutils.so
libdbus.so
libdvm.so
libemoji.so
libgui.so
libhardware_legacy.so
libharfbuzz.so
libhwui.so
libicui18n.so
libicuuc.so
libmedia.so
libnfc_ndef.so
libskia.so
libsqlite.so
libstagefright_foundation.so
libstdc++.so
libstlport.so
libui.so
libutils.so
```

[ICS dependency decisions / 逐项保留原因](ICS_COMPONENTS.md) · [ABI tests / 替换试验](ICS_ABI_AUDIT.md)
