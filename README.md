# Android 4.4.4 for Hisense MT5880 TVs

**English** · [简体中文](README.zh-CN.md) · [Port to another board](docs/mt5880/BSP.md) · [Engineering notes in Chinese](docs/mt5880/README.md)

This reduced AOSP KitKat tree targets the **Hisense LED42L288**. It builds `aosp_mt5880-userdebug` with KTU84P (API 19), Dalvik, Linux 3.0.13 and 32-bit ARMv7-A. The tree includes the reference board's kernel, drivers and vendor libraries. Building requires no connection to a TV.

**Test status** — An earlier development build ran on the reference TV. The current candidate passed an incremental build, image readback and offline QEMU tests. It has yet to boot on hardware. TVs with the same SoC can have different panels, partition maps and vendor interfaces. Read the [board porting guide](docs/mt5880/BSP.md) before changing hardware.

## Features and limits

| Area | Current scope |
| --- | --- |
| Network and debugging | MT7601U Wi-Fi, WEXT, WPA2-PSK, DHCP and authenticated ADB over TCP port 5555. Use a trusted LAN. |
| UI and graphics | Launcher2, Settings, TvIme, remote key mapping, Mali dual-core driver, UMP, EGL, OpenGL ES 2.0 and HWUI. Unstable offscreen capture is disabled. |
| TV controls | Backlight, standby, speakers, PCM audio and HDMI 1, HDMI 2 and VGA selection use the vendor DTV service. Broadcast scanning and channel management have no UI in this build. |
| H.264 acceleration | MediaCodec routes video through `OMX.MTK.Video.Decoder.H264`, avcserve and the DTV service to a separate video plane. A five-reference-frame 1080p clip reached end of stream on the development TV. |
| System tools | mksh R59c provides the system shell. Early boot uses static BusyBox 1.37.0 with musl. TvProbe, the input client and IPC compatibility libraries build from source. |
| Storage | The trial profile mounts the system read-only. It uses 256 MiB of tmpfs for `/data` and 32 MiB for `/cache`. Installed apps and settings disappear on reboot. |

**1080p playback.** On the reference TV, a 1920×1080 High@5.0 sample at 29.97 fps with five reference frames finished 180 frames in 6,548 ms. Decoder interrupts increased from 864 to 1,044. Two forced six-reference-frame runs stalled at about 66 ms. A seven-reference-frame run produced no new decoder interrupts. For this hardware and driver combination, the [SPS checks](vendor/hisense/mt5880/avc19/hd_sps.h) reject 1080p streams with six or more reference frames or a decoded picture buffer above five frames. The high-level path also requires progressive 8-bit 4:2:0, a 1920×1088 coded frame, up to 30 fps and Level 5.0 or lower. This tree provides no 4K or HEVC hardware decode path.

**CPU.** The TV reports no NEON capability and executing NEON instructions caused `SIGILL`. The build uses softfp and VFPv3-D16. Apps and libraries that require NEON need a compatible implementation.

## Build

The tested x86_64 Linux environment used Solus 4.9, GCC/G++ 15.2, GNU Make 4.4.1, JDK 7 (Zulu 7u292), Python 2.7.18 and Python 3. Install Bash, Bison, Flex, zip/unzip, OpenSSL, readelf, e2fsck, debugfs, img2simg, ADB and GNU ARM binutils. The Python 2 directory must provide a command named `python` with zlib and zipfile.

- Install Android NDK r25c (25.2.9519653) and host Clang 22.1.8 at `/usr/bin/clang` and `/usr/bin/clang++`. The NDK provides the sysroot, LLD and utilities. Install system ARM GCC/G++ 15.2 and GNU ARM binutils (the `arm-none-eabi-` tools), plus `/usr/bin/llvm-objcopy` 22.
- Only `libclcore.bc` and `libclcore_debug.bc` use in-tree Clang 3.1 to build from source with KitKat RenderScript's `+long64` semantics and bitcode format. All other Clang calls use host 22.1.8. Parts of Bionic and LLVM use the system ARM GCC/G++ 15 compilers and link with Clang and LLD.
- Run the following from the repository root. Adjust paths to your host. To move target output to a larger volume, set `MT5880_TARGET_DIR` to a dedicated directory before the first build.

```bash
export MT5880_JDK=/opt/jdk7
export MT5880_PY2_BIN=/opt/python2.7/bin
export NDK_R25C="$HOME/Android/Sdk/ndk/25.2.9519653"
adb start-server
device/hisense/mt5880/create_test_keys.sh
python3 device/hisense/mt5880/wifi_config.py
JOBS=20 device/hisense/mt5880/build.sh
```

The signing script creates local development keys. The Wi-Fi helper prompts for an SSID and passphrase and overwrites `~/.config/mt5880/wpa.conf`. To reuse existing files, skip the corresponding setup commands and set `MT5880_WIFI_CONF` and `MT5880_ADB_PUB` to absolute paths. The default ADB **public key** is `~/.android/adbkey.pub`. Boot images contain the Wi-Fi PSK and authorized ADB public key. Keep images, private keys and local configuration out of public releases.

For a module-only build, run `JOBS=20 device/hisense/mt5880/build.sh mksh tv-input avcserve libstagefrighthw`. Run the command without module names to refresh images.

## Outputs and tests

Find the images under `out/mt5880-port/images/`. A full system pairs `boot-system.img` with the same build's `system.img` (Android sparse) or its expanded `system.raw.img` (ext4). The standalone `boot.img` is for boot and network diagnostics only. The build script does not flash a device.

```bash
(cd out/mt5880-port/images && sha256sum -c SHA256SUMS)
# Optional, requires qemu-arm-static and working user and IPC namespaces
device/hisense/mt5880/tests/qemu/check.sh
```

Set `QEMU_ARM` to override the emulator path. For a TV already running a compatible build, use `adb connect TV_IP:5555` followed by `adb -s TV_IP:5555 shell`, replacing `TV_IP` with the TV's LAN address.

## Further reading and contact

[Board file inventory](docs/mt5880/FACTORY_FILES.md) · [Build changes (Chinese)](docs/mt5880/BUILD_CHANGES.md) · [ICS library decisions (Chinese)](docs/mt5880/ICS_COMPONENTS.md) · [Distribution notes](NOTICES.md)

Public redistribution rights for the factory binaries remain unconfirmed. Review them before publishing. Contact [ezra8kaparker@hotmail.com](mailto:ezra8kaparker@hotmail.com).
