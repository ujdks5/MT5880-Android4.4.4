# MT5880 BoardConfig - AOSP 4.4
TARGET_BOOTLOADER_BOARD_NAME := mt5880
TARGET_BOARD_PLATFORM := mt5880
TARGET_BOOTLOADER_NAME := mt5880

TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv7-a
TARGET_CPU_VARIANT := generic
# No upper VFP register bank, even on an ARMv7-A CPU.
override ARCH_ARM_HAVE_VFP_D32 :=
# RenderScript runtime (libbcc/libRS/libclcore.bc) is unused on this TV.
ANDROID_ENABLE_RENDERSCRIPT := false
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
USE_OPENGL_RENDERER := true

# Kernel (Option B: reuse existing ICS zImage)
TARGET_BOOTLOADER_KERNEL_DIR := vendor/hisense/mt5880/stock
TARGET_PREBUILT_KERNEL := vendor/hisense/mt5880/stock/kernel
TARGET_BOOTLOADER_BOOT_DIR := boot
TARGET_RECOVERY_ROOT_DIR := recovery

# Use device-provided init.rc (Busyboot L0 disables /system-dependent critical services)
TARGET_PROVIDES_INIT_RC := true

# Match stock 4.0.4 boot.img layout (bootinfo.txt)
BOARD_KERNEL_BASE := 0x10000000
BOARD_KERNEL_PAGESIZE := 2048
BOARD_MKBOOTIMG_ARGS := --ramdisk_offset 0x01000000 --tags_offset 0x00000100

# Use ext4 for user images (system/userdata/cache) — matches the device's
# existing ext4 system partition and the default AOSP 4.4 init mount type.
# Without this, the build defaults to YAFFS, which the 4.4 init cannot mount.
TARGET_USERIMAGES_USE_EXT4 := true

# ext4 image build requires an explicit partition size (YAFFS did not).
# system partition = 500M (from mtdparts mt53xx-emmc:...500M(system)...)
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 524288000

# Flash block size for the assert-max-image-size size check (ext4 path).
# eMMC logical block size. Without this, img_blocksize=0 causes a div-by-zero.
BOARD_FLASH_BLOCK_SIZE := 512

# Original boot header has an empty cmdline. U-Boot provides the complete
# mtdparts, console, USB and memory parameters. p5 is boot, p6 is system.
BOARD_KERNEL_CMDLINE :=

BOARD_BOOTIMAGE_PARTITION_SIZE := 16777216
BOARD_WPA_SUPPLICANT_DRIVER := WEXT
WPA_SUPPLICANT_VERSION := VER_0_8_X
TARGET_NO_RECOVERY := true
TARGET_SHELL := mksh
