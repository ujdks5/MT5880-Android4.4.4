# Porting to another TV board

[中文版](BSP.zh-CN.md) · [Build instructions](../../README.md) · [44-file inventory](FACTORY_FILES.md)

The included files target the Hisense LED42L288. For that board, start with the README. For another TV, work in a separate checkout, retain the factory backup and recovery procedure, and identify the board revision, panel, kernel configuration and partition map. The MT5880 name alone does not establish compatibility.

## 1. Map files by function

The vendor BSP can have any directory layout. There is no common extraction script or fixed reference hash list. Locate the components by function and use the [inventory](FACTORY_FILES.md) for destination names. These two examples illustrate the mapping. Substitute your actual source paths.

```bash
S=vendor/hisense/mt5880/stock
D=device/hisense/mt5880
cp /path/to/board/kernel/uImage "$S/kernel"
cp /path/to/board/gpu/ump.ko "$D/prebuilt/modules/ump.ko"
```

- Put the kernel, TV and sound modules, DTV service and Mali userspace libraries in `$S`. Put the GPU, UMP and wireless modules in `$D/prebuilt/modules/`. Use a compatible kernel, six modules and corresponding userspace components. Preserve executable permissions for `dtv_svc` and `linker`.
- If only the source paths differ, use the existing destination names. Changes to module names, SONAMEs or dependencies also require edits to [vendor-mt5880.mk](../../vendor/hisense/mt5880/vendor-mt5880.mk), [Android.mk](../../vendor/hisense/mt5880/Android.mk), [aosp_mt5880.mk](../../device/hisense/mt5880/aosp_mt5880.mk) and the startup scripts. Renaming a binary cannot make its ABI compatible.
- Start with a clean `$S/ics/system/`. Supply `bin/linker` and the client libraries under `lib/*.so` from the same firmware. Remove leftovers from the previous board because the build includes every matching library. The private files go under `/system/lib/mt5880/ics/` for tv-input sessions and avcserve. Leave the global KitKat linker and platform libraries intact.

## 2. Review the board configuration

D denotes `device/hisense/mt5880` and V denotes `vendor/hisense/mt5880`. The values below describe the reference board only.

| Area | Files and parameters to review |
| --- | --- |
| Boot and partitions | In D, review `BoardConfig.mk`, `init.system.rc`, `fstab.mt5880` and `package.py`. This board uses a Linux 3.0.13 uImage, base 0x10000000, 2048-byte pages, a 16 MiB boot on p5 and a 500 MiB ext4 system on p6. Match the header, offsets, command line, capacities and module vermagic to your board. |
| Display and GPU | In D, check `etc/script/mt5880_av.sh` and `init*.rc`. In V, check `gralloc.cpp` and `hwcomposer.cpp`. Review module order, OSD sizes, framebuffer, permissions and UMP/Mali interfaces. Reassess the symbol table adjustment in `ump_link_copy.py` for the link-time library copy. |
| Network and remote | In D, review `etc/script/busyboot_net.sh`, `etc/wifi/` and `etc/mtkinp_events.kl`. The reference Wi-Fi module uses MT7601U, wlan0 or ra0 and WEXT. For another chip, update firmware, interface names, services and packaged filenames together. |
| TV, panel and audio | Check D's `etc/script/mt5880_dtv.sh` and V's `avc19/`, `audio_hw.c` and `inputs/tv-input.c`. Match device numbers, MTAL ioctls, GPIOs, amplifier, PCM devices and input IDs. Keep input IDs consistent with TvSourceActivity in Settings. |
| EEPROM | The service gets temporary copies of regions 0, 3 and 4 read from this board, respectively 2976, 4096 and 192 bytes. Review device nodes and lengths. Preserve the target TV's own calibration data. |

## 3. Check the ICS interfaces and rebuild

[ics-shared.txt](../../vendor/hisense/mt5880/ics-shared.txt) lists 16 shared KitKat platform libraries and the source-built getline library. The old linker supplies libdl functions. Some libraries contain prelinked addresses. Check dependencies, symbols and addresses for the target firmware. In the reference `libandroid_runtime.so`, file offset `0x1701ac` holds `0x9ec006e9`, corresponding to base `0x9ec00000` and the Thumb entry for getline. See the [ABI experiments in Chinese](ICS_ABI_AUDIT.md).

If the layout differs, review V's `Android.mk` section offset `0x6e8` together with the PRE marker in D's `etc/script/mt5880_dtv.sh`, `package.py` and `tests/qemu/{check.sh,compat.c}`. Port the clients if the vendor RPC interface changed. Packaging still checks image contents, load addresses and ABI assumptions. Resolve failures against the target board's actual configuration.

Use fresh output directories to avoid mixing artifacts. Follow the [README](../../README.md) to prepare keys and tools, run `JOBS=20 device/hisense/mt5880/build.sh`, then run the offline tests. Boot, ADB, display, backlight, audio, input switching and decoding still need individual tests on the target. There is no universal flashing procedure.
