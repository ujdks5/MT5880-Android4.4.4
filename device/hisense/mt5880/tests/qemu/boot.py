#!/usr/bin/env python3
"""Boot the published trial ramdisk and p6 in an isolated KitKat Goldfish VM.

Goldfish supplies its own ARM kernel. This checks early userspace and mounts,
not the MediaTek bootloader, kernel drivers, framework, or suspend/resume.
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[5]


def partition(kind, start, length):
    return struct.pack('<B3sB3sII', 0, b'', kind, b'', start, length)


def make_card(raw, card):
    # A small dummy p5 and an exact 500 MiB copy of p6 on a virtual SD card.
    if raw.stat().st_size != 500 * 1024**2:
        raise ValueError('Unexpected p6 size')
    with card.open('wb') as disk:
        disk.truncate(512 * 1024**2)
        for sector, entries in [
            (0, partition(5, 2048, 1046528)),
            (2048, partition(0x83, 2048, 2048) + partition(5, 4096, 1042432)),
            (6144, partition(0x83, 2048, 1024000)),
        ]:
            disk.seek(sector * 512 + 446)
            disk.write(entries.ljust(64, b'\0') + b'\x55\xaa')
    subprocess.run(['dd', 'if='+str(raw), 'of='+str(card), 'bs=1M',
                    'seek=4', 'conv=sparse,notrunc', 'status=none'], check=True)


def probe_ramdisk(work, original):
    # Only the disposable VM gets test services. Check that the unpacked
    # staging tree corresponds to the exact ramdisk from boot-system.img.
    import gzip
    import shutil
    trial = ROOT/'out/mt5880-port/build/target/product/mt5880/obj/MT5880_TRIAL'
    if (trial/'ramdisk.img').read_bytes() != original:
        raise ValueError('Trial ramdisk does not match the published image')
    root = work/'probe-root'
    shutil.copytree(trial/'root', root, symlinks=True)
    with (root/'init.system.rc').open('a') as f:
        f.write("""
on boot
    start tb_probe

service tb_probe /sbin/sh /probe.sh
    disabled
    oneshot

service tb_child /system/bin/setprop sys.mt5880.child ok
    disabled
    oneshot
""")
    (root/'probe.sh').write_text("""#!/sbin/sh
set -e
exec >/dev/kmsg 2>&1
/system/bin/setprop sys.mt5880.probe ok
/system/bin/start tb_child
/sbin/busybox sleep 1
test "$(/system/bin/getprop sys.mt5880.probe)" = ok
test "$(/system/bin/getprop sys.mt5880.child)" = ok
/system/bin/getprop | /system/bin/grep -Fq '[sys.mt5880.probe]: [ok]'
test ! -e /system/bin/toolbox
/system/bin/md5 /dev/null | /system/bin/grep -q '^d41d8cd98f00b204e9800998ecf8427e'
echo 'MT5880 Toybox property and service probe PASS'
""")
    archive = subprocess.check_output([ROOT/'out/host/linux-x86/bin/mkbootfs', root])
    return gzip.compress(archive, compresslevel=1)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator', required=True, type=Path, help='AOSP KitKat emulator-arm')
    ap.add_argument('--kernel', required=True, type=Path, help='Goldfish kernel-qemu-armv7')
    ap.add_argument('--images', type=Path, default=ROOT/'out/mt5880-port/images')
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument('--debug-boot', action='store_true',
                      help='verify the standalone boot.img without a p6 mount')
    mode.add_argument('--probe-toybox', action='store_true',
                      help='add a property/service test to a temporary ramdisk copy')
    args = ap.parse_args()
    images = args.images.resolve()
    subprocess.run(['sha256sum', '-c', 'SHA256SUMS'], cwd=images, check=True)
    name = 'boot.img' if args.debug_boot else 'boot-system.img'
    boot = (images/name).read_bytes()
    magic, ks, _, rs, _, _, _, _, page = struct.unpack_from('<8s8I', boot)
    if magic != b'ANDROID!' or page != 2048:
        raise ValueError('Invalid boot image header')
    offset = page + (ks + page - 1) // page * page
    with tempfile.TemporaryDirectory(prefix='mt5880-goldfish-') as tmp:
        work = Path(tmp)
        (work/'.android').mkdir()
        (work/'system').mkdir()
        ramdisk = boot[offset:offset+rs]
        if args.probe_toybox:
            ramdisk = probe_ramdisk(work, ramdisk)
        (work/'ramdisk.gz').write_bytes(ramdisk)
        raw = images/'system.raw.img'
        make_card(raw, work/'card.img')
        subprocess.run(['debugfs', '-R', 'dump /build.prop system/build.prop', raw],
                       cwd=work, check=True)
        # Old emulator also expects an independent NAND image. Never give
        # it a writable handle to the published files.
        subprocess.run(['cp', '--sparse=always', raw, work/'system.img'], check=True)
        for scratch in ('userdata.img', 'cache.img'):
            with (work/scratch).open('wb') as f:
                f.truncate(64 * 1024**2)
        env = dict(os.environ, HOME=tmp, ANDROID_PRODUCT_OUT=tmp, ANDROID_SDK_HOME=tmp,
                   ANDROID_EMULATOR_HOME=str(work/'.android'))
        # Match the stock 3.0.13 kernel without SELinux only in this VM.
        cmd = ['timeout', '-k', '2', '18', 'unshare', '-Urn', args.emulator.resolve(),
               '-sysdir', work, '-datadir', work, '-kernel', args.kernel.resolve(),
               '-ramdisk', work/'ramdisk.gz', '-system', work/'system.img',
               '-sdcard', work/'card.img', '-data', work/'userdata.img',
               '-cache', work/'cache.img', '-partition-size', '512', '-memory', '610',
               '-no-window', '-no-audio', '-no-boot-anim', '-gpu', 'off', '-show-kernel',
               '-qemu', '-append', 'selinux=0 androidboot.selinux=disabled']
        proc = subprocess.run(cmd, env=env, cwd=work, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors='replace')
        log = proc.stdout
        expected = ("init: starting 'adbd'", "init: starting 'mt5880_av'")
        if not args.debug_boot:
            expected += ('EXT4-fs (mmcblk0p6): mounted filesystem without journal. Opts: noload',)
        if args.probe_toybox:
            expected += ('MT5880 Toybox property and service probe PASS',)
        failed = ('Kernel panic', "process 'adbd', pid", 'CANNOT LINK EXECUTABLE',
                  'cannot expand', 'rebooting into recovery')
        if args.debug_boot:
            failed += ('EXT4-fs (mmcblk0p6): mounted',)
        if (proc.returncode != 124 or not all(s in log for s in expected)
                or any(s in log for s in failed)):
            print(log[-5000:])
            raise SystemExit('Goldfish early boot check failed')
        print('\n'.join(expected))
        print(f'Goldfish early boot PASS for {name} (no MT5880 drivers)')


if __name__ == '__main__':
    main()
