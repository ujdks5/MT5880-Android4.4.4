#!/usr/bin/env python3
"""Validate the actual boot archives and package checked ext4 and sparse images."""
import gzip
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

def require(condition, message):
    if not condition:
        raise SystemExit(message)

def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for data in iter(lambda: f.read(1024*1024), b''):
            h.update(data)
    return h.hexdigest()

def read_boot(path, product, trial):
    image = path.read_bytes()
    magic, ks, ka, rs, ra, ss, sa, ta, page = struct.unpack_from('<8s8I', image)
    require((magic, ka, ra, ss, sa, ta, page) ==
            (b'ANDROID!',0x10008000,0x11000000,0,0x10f00000,0x10000100,2048),
            'Unexpected MT5880 boot header')
    require(not image[64] and len(image) <= 16*1024**2, 'Boot size or command line')
    kernel = image[page:page+ks]
    stock = Path('vendor/hisense/mt5880/stock')
    require(kernel == (product/'kernel').read_bytes() == (stock/'kernel').read_bytes(), 'kernel mismatch')
    pos = page + (ks+page-1)//page*page
    rd = image[pos:pos+rs]
    digest = hashlib.sha1(kernel+struct.pack('<I',ks)+rd+struct.pack('<II',rs,0)).digest()
    require(digest == image[576:596], 'Incorrect mkbootimg ID')
    data = gzip.decompress(rd)
    pos = 0
    files = {}
    modes = {}
    while True:
        require(data[pos:pos+6] == b'070701', 'Invalid newc archive')
        fields = [int(data[i:i+8],16) for i in range(pos+6,pos+110,8)]
        pos += 110
        name = data[pos:pos+fields[11]-1].decode()
        pos = (pos+fields[11]+3) & ~3
        if name == 'TRAILER!!!':
            break
        require(name not in files, 'Duplicate ramdisk entry ' + name)
        modes[name] = fields[1]
        files[name] = data[pos:pos+fields[6]]
        pos = (pos+fields[6]+3) & ~3
    props = files['default.prop'].splitlines()
    for p in (b'ro.secure=1', b'ro.adb.secure=1', b'service.adb.tcp.port=5555'):
        require(p in props, 'missing ' + p.decode())
    defaults = [('adb_keys','MT5880_ADB_PUB','.android/adbkey.pub'),
                ('mt5880-wpa.conf','MT5880_WIFI_CONF','.config/mt5880/wpa.conf')]
    for name, var, default in defaults:
        require(files[name] == Path(os.environ.get(var,Path.home()/default)).read_bytes(),
                name + ' differs from private input')
    require(re.search(rb'(?m)^\s*psk=[0-9a-f]{64}$',files['mt5880-wpa.conf']), 'Expected WPA2 PSK')
    require(b'import /init.mt5880.rc' in files['init.rc'] and
            (b'import /init.system.rc' in files['init.rc']) == trial and
            ('init.system.rc' in files) == trial, 'Wrong init profile')
    for name in ['sbin/busybox','sbin/adbd','sbin/healthd','sbin/mt5880_dhcp.sh','sbin/busyboot_net.sh',
                 'sbin/mt5880_av.sh','system/bin/linker','system/bin/wpa_supplicant',
                 'init','init.mt5880.rc','mt7601Usta.ko','dtv_driver.ko','snd-mtk.ko']:
        require(files[name] == (product/'root'/name).read_bytes(), 'Mismatch ' + name)
    # DT_NEEDED alone misses a static binary accidentally linked as PIE
    # with a PT_INTERP pointing into /system.
    for name in ('init', 'sbin/adbd', 'sbin/healthd', 'sbin/busybox'):
        exe = product/'root'/name
        headers = subprocess.check_output(['readelf', '-lW', exe], text=True)
        require(modes[name] & 0o100 and 'INTERP' not in headers and not needed(exe),
                'Expected a standalone executable: ' + name)
    require(files['sbin/ueventd'] in (b'../init', b'/init'), 'Broken ueventd link')
    for name in ('sbin/sh','system/bin/sh'):
        require(files[name] == b'/sbin/busybox', 'Broken shell symlink')
    require(b'BusyBox v1.37.0' in files['sbin/busybox'] and
            not needed(product/'root/sbin/busybox'), 'Expected static BusyBox 1.37.0')
    require(b'import /p5-extra.rc' not in files['init.rc'], 'Old P5 debug startup enabled')
    require(re.search(rb'service media /system/bin/mediaserver\n(?:    .*\n)*?    group [^\n]*\b2901\b', files['init.rc']),
            'Missing media GPU access')
    modules = Path('device/hisense/mt5880/prebuilt/modules')
    for module in [*stock.glob('*.ko'), modules/'ump.ko', modules/'mali_dual.ko']:
        require(files[module.name] == module.read_bytes(), 'Unexpected stock module '+module.name)
    if trial:
        profile = files['init.system.rc']
        require(profile == Path('device/hisense/mt5880/init.system.rc').read_bytes(),
                'Stale system startup profile')
        require(b'mount ext4 /dev/block/mmcblk0p6 /system ro noload' in profile and
                b'mount tmpfs tmpfs /data ' in profile and b'mount tmpfs tmpfs /cache ' in profile,
                'Unexpected trial mount configuration')
        for service in ('mt_panel', 'mt_avc', 'mt_input', 'mt_standby'):
            require(('service '+service+' ').encode() in profile, 'Missing service '+service)
        require(b'service mt5880_dtv /sbin/sh /system/bin/mt5880_dtv.sh' in profile and
                b'on property:sys.mt5880.stage=drivers' in profile and
                b'on property:sys.mt5880.ready=1' in profile, 'DTV startup missing')
    for name, content in files.items():
        if name.endswith('.ko'):
            require(b'vermagic=3.0.13 ' in content, 'Wrong kernel ABI: ' + name)
        if name.startswith('system/') and content.startswith(b'\x7fELF'):
            for lib in needed(product/'root'/name):
                require('system/lib/'+lib in files, 'Missing ramdisk library ' + lib)
    return re.search(rb'export BOOTCLASSPATH (\S+)', files['init.environ.rc'])[1].decode().split(':')

def needed(path):
    return re.findall(r'NEEDED.*?\[(.*?)\]',subprocess.check_output(['readelf','-d',path],text=True))

def run(*args):
    subprocess.run(args,check=True)

def check_clients(system, stock):
    prefix = 'lib/mt5880/ics/'
    manifest = 'etc/mt5880-ics-shared.txt'
    require(sha(system/manifest) == sha(stock.parent/'ics-shared.txt'), 'Stale ICS share list')
    paths = {}
    private = stock/'ics/system'
    for src in [private/'bin/linker', *sorted((private/'lib').glob('*.so'))]:
        name = prefix + str(src.relative_to(private))
        require(sha(system/name) == sha(src), 'Stale ICS client dependency ' + name)
        paths[src.name] = name
    require(paths.get('linker') == prefix+'bin/linker', 'Missing ICS linker')
    # ICS prelinking resolved this call before the device was shipped. The
    # runtime's GOT must agree with the Thumb export in our source build.
    runtime = (system/paths['libandroid_runtime.so']).read_bytes()
    require(struct.unpack_from('<I', runtime, 0x1701ac)[0] == 0x9ec006e9,
            'Recheck the stock ICS getline prelink address')
    symbols = subprocess.check_output(['readelf', '-W', '--dyn-syms',
                                       system/'lib/mt5880/libdtv_getline.so'], text=True)
    require(re.search(r'\b000006e9\s+\d+\s+FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+getline$', symbols, re.M),
            'Wrong ICS getline entry point')
    compat = 'libmt5880_ics_compat.so'
    shared = (system/manifest).read_text().splitlines()
    for lib in shared + ['mt5880/ics/lib/'+compat]:
        key = Path(lib).name
        require(re.fullmatch(r'lib[\w.+-]+\.so', key) and key not in paths and
                lib in (key, 'mt5880/'+key, 'mt5880/ics/lib/'+compat), 'Invalid ICS share '+lib)
        require(sha(system/'lib'/lib) == sha(system.parent/'obj/lib'/key), 'Stale source build '+lib)
        paths[key] = 'lib/'+lib
    expected = {key for key, name in paths.items() if name.startswith(prefix+'lib/')}
    require({f.name for f in (system/prefix/'lib').iterdir()} == expected, 'Unexpected staged ICS files')

    # Runtime is opened explicitly, compat is preloaded. Follow both dependency
    # graphs plus the two executables, including dependencies of the shared files.
    pending = ['libandroid_runtime.so', compat]
    for name in ('bin/avcserve', 'bin/tv-input'):
        require(struct.unpack_from('<H', (system/name).read_bytes(), 16)[0] == 2,
                'ICS linker needs ET_EXEC for ' + name)
        pending.extend(needed(system/name))
    seen = {'linker'}
    while pending:
        lib = pending.pop()
        # The ICS linker provides libdl internally, without mapping a file.
        if lib == 'libdl.so' or lib in seen:
            continue
        require(lib in paths, 'Missing ICS dependency '+lib)
        seen.add(lib)
        pending.extend(needed(system/paths[lib]))
    require(seen == paths.keys(), 'Unused client files '+str(sorted(paths.keys()-seen)))
    return [manifest] + list(paths.values())

def check_tv(system):
    stock = Path('vendor/hisense/mt5880/stock')
    gpu = ['lib/libUMP.so', 'lib/libMali.so', 'lib/egl/libEGL_mali.so',
           'lib/egl/libGLESv1_CM_mali.so', 'lib/egl/libGLESv2_mali.so']
    probe = 'etc/mt5880-p5/tvprobe.jar'
    groups = 'etc/permissions/desktop-ump.xml'
    require(not (system/'etc/mt5880-p5/dtv.tar.gz').exists(), 'Unexpected P5 debug archive')
    for name in gpu:
        path = system/name
        require(sha(path) == sha(stock/path.name), 'Stale TV prebuilt ' + name)
    for name in gpu:
        for lib in needed(system/name):
            require((system/'lib'/lib).is_file(), 'Missing GPU dependency ' + lib)
    require(not os.path.lexists(system/'lib/egl/libGLES.so'), 'Combined GLES driver masks Mali')
    require(sha(system/groups) == sha(stock.parent/'desktop-ump.xml'), 'Missing UMP group')
    props = (system/'build.prop').read_text().splitlines()
    for prop in ('ro.opengles.version=131072', 'ro.zygote.disable_gl_preload=1',
                 'debug.sf.mt5880_no_capture=1'):
        require(prop in props, 'Missing GPU property ' + prop)
    with zipfile.ZipFile(system/probe) as jar:
        dex = jar.read('classes.dex')
        require(dex.startswith(b'dex\n035\0') and b'LTvProbe;' in dex, 'Invalid TvProbe DEX')
    require('libhwui.so' in needed(system/'lib/libandroid_runtime.so'), 'HWUI disabled')
    codecs = ET.parse(system/'etc/media_codecs.xml')
    avc = codecs.findall("./Decoders/MediaCodec[@type='video/avc']")
    name = 'OMX.MTK.Video.Decoder.H264'
    require(avc and avc[0].get('name') == name and
            any(c.get('name') == 'OMX.google.h264.decoder' for c in avc[1:]),
            'Expected MT5880 AVC decoder followed by software fallback')
    plugin = system/'lib/libstagefrighthw.so'
    exports = subprocess.check_output(['readelf', '-W', '--dyn-syms', plugin], text=True)
    require(re.search(r'FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+createOMXPlugin$', exports, re.M)
            and name.encode() in plugin.read_bytes(), 'Missing MT5880 OMX plugin entry')
    clients = check_clients(system, stock)
    return gpu + clients + [probe, groups, 'bin/avcserve', 'bin/tv-input', 'bin/panel-broker',
            'bin/mt_standby', 'bin/mt5880_speaker', 'lib/hw/lights.mt5880.so',
            'lib/libhwui.so', 'lib/libandroid_runtime.so', 'lib/libstagefrighthw.so',
            'lib/libstagefright_omx.so', 'lib/libstagefright_foundation.so',
            'lib/libstagefright.so', 'lib/libmedia_jni.so', 'lib/libstagefright_soft_h264dec.so',
            'etc/media_codecs.xml', 'fonts/DroidSansFallback.ttf']

def main(product, dest):
    os.umask(0o077)
    dest.mkdir(parents=True,exist_ok=True)
    system = product/'system'
    for name in ['boot.img','boot-system.img']:
        jars = read_boot(product/name, product, name != 'boot.img')
        for jar in jars:
            require((product/jar.lstrip('/')).is_file(), 'Missing boot class ' + jar)
    required = ['lib/hw/'+hal+'.mt5880.so' for hal in ('gralloc','hwcomposer','audio.primary')]
    for name in required:
        path = system/name
        symbols = subprocess.check_output(['readelf','-Ws',path],text=True)
        require(re.search(r'OBJECT\s+GLOBAL.*\bHMI$',symbols,re.M), 'Missing HMI ' + name)
        for lib in needed(path):
            require((system/'lib'/lib).is_file(), 'Missing HAL library ' + lib)
    private = ['lib/mt5880/'+name for name in
               ('libmt5880_dtv_ipc.so','libdtv_getline.so','libcurl.so','libnetmagic.so')]
    for name in ['bin/dtv_svc'] + private:
        path = system/name
        if path.name in ('dtv_svc', 'libnetmagic.so'):
            require(sha(path) == sha(Path('vendor/hisense/mt5880/stock')/path.name), 'stale ' + name)
        else:
            require(sha(path) == sha(product/'obj/lib'/path.name), 'Stale source build ' + name)
        for lib in needed(path):
            require(any((system/d/lib).is_file() for d in ('lib/mt5880','lib')), 'Missing DTV library '+lib)
    ipc = system/'lib/mt5880/libmt5880_dtv_ipc.so'
    exports = subprocess.check_output(['readelf', '-W', '--dyn-syms', ipc], text=True)
    for sym in ('shmat','shmdt'):
        require(re.search(r'FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+' + sym + r'$', exports, re.M),
                'Missing DTV IPC export ' + sym)
    required += private + ['bin/dtv_svc', 'bin/mt5880_dtv.sh', 'bin/logwrapper']
    required += check_tv(system)
    opt_tools = ['bin/toybox', 'opt/bin/curl', 'opt/bin/curl.bin',
                 'opt/openssl3/bin/openssl', 'opt/openssl3/bin/openssl.bin']
    required += opt_tools + ['opt/openssl3/lib/libssl.so.3', 'opt/openssl3/lib/libcrypto.so.3']
    for name in opt_tools:
        data = (system/name).read_bytes()
        if name.endswith(('/curl', '/openssl')):
            require(data.startswith(b'#!/system/bin/sh\n') and
                    ('exec /system/'+name+'.bin "$@"').encode() in data, 'Wrong launcher ' + name)
        else:
            require(data.startswith(b'\x7fELF\x01\x01') and struct.unpack_from('<I', data, 24)[0],
                    'Missing ELF entry point ' + name)
    required += ['bin/mksh', 'etc/mkshrc',
                 'bin/linker', 'lib/libc.so', 'lib/libz.so', 'lib/libcrypto.so',
                 'lib/libssl.so', 'lib/libdvm.so']
    required += [jar[len('/system/'):] for jar in jars]
    profile = Path('device/hisense/mt5880/init.system.rc').read_text()
    services = dict(re.findall(r'^service (\S+) (\S+)', (product/'root/init.rc').read_text()
                               + '\n' + profile, re.M))
    for service in re.findall(r'^\s*start (\S+)', profile, re.M):
        require(service in services, 'Undefined trial service ' + service)
        exe = services[service]
        if exe.startswith('/system/'):
            required.append(exe[len('/system/'):])
    require(os.readlink(system/'bin/sh') == 'mksh', 'Expected /system/bin/sh -> mksh')
    require(b'MIRBSD KSH R59 2020/10/31' in (system/'bin/mksh').read_bytes(),
            'Unexpected mksh version')
    for lib in needed(system/'bin/mksh'):
        require((system/'lib'/lib).is_file(), 'Missing mksh library ' + lib)
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        tmp = Path(tmp)
        raw = tmp/'system.raw.img'
        sparse = tmp/'system.img'
        converter = 'out/host/linux-x86/bin/simg2img'
        run(converter,product/'system.img',raw)
        require(raw.stat().st_size == 524288000,'Incorrect p6 size')
        # Old make_ext4fs leaves padding bits clear. Only touch a new image copy.
        check = subprocess.run(['e2fsck','-fy',raw])
        require(check.returncode in (0,1),'Cannot repair new filesystem')
        run('e2fsck','-fn',raw)
        for name in opt_tools:
            info = subprocess.check_output(['debugfs', '-R', 'stat /'+name, raw], text=True)
            require(re.search(r'Type:\s+regular\s+Mode:\s+0755\b', info),
                    'Incorrect executable permissions in image: ' + name)
        for name in sorted(set(required)) + ['etc/audio_policy.conf','lib/egl/libGLES_android.so',
                                'bin/wpa_supplicant','build.prop','fonts/Roboto-Regular.ttf']:
            copy = tmp/'extracted'
            run('debugfs','-R','dump /%s %s' % (name,copy),raw)
            require(sha(copy)==sha(system/name),'Missing or stale '+name)
            copy.unlink()
        link = subprocess.check_output(['debugfs', '-R', 'stat /bin/sh', raw], text=True)
        require('Fast link dest: "mksh"' in link, 'Incorrect /system/bin/sh in image')
        applets = Path('external/toybox/mt5880-applets').read_text().split()
        require(len(set(applets)) == len(applets), 'Duplicate Toybox links')
        for folder in ('bin', 'opt/bin'):
            listing = subprocess.check_output(['debugfs', '-R', 'ls -p /'+folder, raw], text=True)
            require('/toolbox' not in listing, 'Old toolbox in image under '+folder)
        for applet in applets + ['opt/bin/toybox']:
            path, target = (('bin/'+applet, 'toybox') if '/' not in applet else
                            (applet, '../../bin/toybox'))
            link = subprocess.check_output(['debugfs', '-R', 'stat /'+path, raw], text=True,
                                           stderr=subprocess.DEVNULL)
            require('Fast link dest: "'+target+'"' in link, 'Broken Toybox link '+path)
        print('Verified %d Toybox links and opt/bin compatibility link' % len(applets))
        directory = 'lib/mt5880/ics/lib'
        listing = subprocess.check_output(['debugfs', '-R', 'ls -p /'+directory, raw], text=True)
        names = {row.split('/')[5] for row in listing.splitlines() if row.startswith('/')}
        require(names - {'.', '..', ''} == {f.name for f in (system/directory).iterdir()},
                'Unexpected private libraries in system image')
        dtv = subprocess.check_output(['debugfs', '-R', 'ls -p /etc/mt5880-p5', raw], text=True)
        require('/dtv.tar.gz/' not in dtv, 'Debug archive in system image')
        font = subprocess.check_output(['debugfs', '-R', 'stat /fonts/DroidSans.ttf', raw], text=True)
        require('Fast link dest: "Roboto-Regular.ttf"' in font, 'Invalid DTV font link')
        egl = subprocess.check_output(['debugfs', '-R', 'ls -p /lib/egl', raw], text=True)
        require('/libGLES.so/' not in egl, 'Stale GLES alias in image')
        run('img2simg',raw,sparse)
        roundtrip = tmp/'roundtrip'
        run(converter,sparse,roundtrip)
        require(sha(raw)==sha(roundtrip),'Sparse image round-trip mismatch')
        names = ['boot.img','boot-system.img','system.img','system.raw.img']
        for name in names[:2]:
            shutil.copyfile(product/name,tmp/name)
        checksums = ''.join(sha(tmp/n)+'  '+n+'\n' for n in names)
        (tmp/'SHA256SUMS').write_text(checksums)
        for n in names+['SHA256SUMS']:
            (tmp/n).replace(dest/n)
        print(checksums)

if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
