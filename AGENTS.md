基于你目前已经打通的 **AOSP 4.4.4 源码 + Clang 22 / GCC 15 编译链**，以及 **MT5880（1GB RAM / 2GB eMMC / Linux 3.0.13 / `vfpv3-d16` 无 NEON）** 的实际硬件边界，下面把**原生守护/网络协议层（Native）**和**Java 框架层（Framework / Runtime）**所有值得做的现代化移植与优化做一份完整的汇总清单。

---

### 一、 原生守护与网络协议层（Native / C/C++ 层）

这一层是 **Clang 22 + GCC 15** 最能发挥威力的地方。核心原则是：**冻结 Linux 3.0.13 内核与闭源驱动，保留原版 OpenSSL 1.0.1 保底，其余开源组件能升则升、用隔离路径隔离断代库**。

#### 1. TLS 与加密底座（三套共存架构）
| 模块 | 部署位置 / 策略 | 作用与关键注意事项 |
| :--- | :--- | :--- |
| **原版 OpenSSL 1.0.1** | 保留 `/system/lib/libssl.so`、`libcrypto.so` | **不动**，专门给厂商闭源二进制（如 `dtv_svc`、Wi-Fi/DRM 闭源 `.so`）保底，防止 ABI 崩溃。 |
| **OpenSSL 3.5 LTS** | 隔离路径 `/system/opt/openssl3/` | 专供新编译的 `curl`、`dropbear`、`ffmpeg`、Kodi 等调用；原生支持 **TLSv1.3、QUIC 客户端、现代密码套件**。 |
| **CA 根证书 (`cacerts`)** | `/system/etc/security/cacerts/` | 将现代 `cacert.pem` 转换为 Android `.0` 哈希格式覆盖，解决绝大多数老设备访问现代 HTTPS 报错“证书过期/不受信任”。 |

#### 2. 系统基础运行库（源码层直接升级替换 `/system/lib/`）
所有库编译时必须守住同一条底线：**强制关闭 NEON/ARM SIMD 汇编（避免 `vfpv3-d16` 触发 `SIGILL`）**，统一使用 `-Os` + LTO 压榨 2GB eMMC 空间。
* **`zlib` → `zlib-ng`（开启 `ZLIB_COMPAT`）**：替换 `libz.so`。APK/DEX 解压、PNG 解码、HTTP gzip 全面受益，IO 与安装提速最明显。
* **`sqlite3`**：替换 `libsqlite.so` 和 `/system/bin/sqlite3`。保留原 `Android.mk` 中的 `SQLITE_ENABLE_ICU` 等宏，查询优化器与 WAL 性能显著提升。
* **`libjpeg-turbo`**：替换 `libjpeg.so`（编译务必加 `-DWITH_SIMD=0`）。直接加速 `libskia` 图片解码。
* **`freetype`**：替换 `libft2.so`。改善字体栅格化性能与渲染质量。
* **`libexpat`**：替换 `libexpat.so`。修复老版本 XML 解析的大量内存越界与 UAF 漏洞，提升 DLNA/配置解析稳定性。
* **`libwebp`**：替换 `libwebp.so`（关闭 NEON）。解决现代 WebP 静图/动图解码慢或闪退问题。
* **`libpng`**：升至 `1.6.x`（关闭 `PNG_ARM_NEON`），并全量重编依赖它的开源模块（`skia`、`android_runtime`、`bootanimation`）。若个别闭源 `.so` 报错缺失 `1.2` 旧符号，再做保留/垫片。

#### 3. 命令行工具链与网络协议扩展（`/system/opt/bin/` 或原子替换）
* **基础 Shell 与工具**：最新 **`mksh`**（原子替换 `/system/bin/sh`）+ **`toybox`**（保留 `/system/bin/toolbox` 给 `init.rc` 显式调用，防止脚本参数不兼容）。
* **缺失工具补全**：独立编译 **`curl`**（链接隔离版 OpenSSL 3.5 LTS，可顺带开启 `nghttp2`/`nghttp3` 实现 **HTTP/2 & HTTP/3**）、**`openssl`** 二进制、**`dropbear`**（轻量 SSH/SCP）+ **`sftp-server`**、**`ffprobe`**、**`mawk`**、**`less`**、**`unzip`/`xz`**、**`strace`**、**`tcpdump`**。
* **DNS 隐私协议（按需）**：Android 4.4 无原生 DoT/DoH，可跑独立极简代理（如 `dnsproxy`）监听 `127.0.0.1:53` 实现。

#### 4. 原生守护进程定向增强
* **`adbd`**：若需要无线调试走 TLSv1.3，可从高版本 AOSP 移植 `STLS` + BoringSSL/OpenSSL 握手逻辑进 `adbd`，或直接用 `dropbear`/TLS 隧道套壳 `5555` 端口。
* **`netd` / `mediaserver`**：保持接口兼容的前提下，修复老旧内存安全漏洞，清理无用特性。

---

### 二、 Java 框架与运行时层（Framework / Runtime 层）

这一层的核心原则是：**保留 Dalvik（1GB RAM 下不要硬切 ART）、不碰老旧 Chromium 30 WebView，集中做“网络层心脏搭桥”和“常驻内存瘦身”。**

#### 1. 全局 TLSv1.3 网络栈回填（收益最大）
* **新版 `Conscrypt`（静态链接 `BoringSSL`）**：
  * 将 `Conscrypt` 编译出 **`libjavacrypto.so`**（静态封装 BoringSSL，不与系统 OpenSSL 1.0.1 冲突）与 `conscrypt.jar`。
  * 在 `libcore` 的 `Security` 初始化阶段（或 `ZygoteInit` / `SystemServer`）将其注册为最高优先级的 JSSE Provider（`Security.insertProviderAt(..., 1)`）。
  * **效果**：全系统所有走标准 `HttpsURLConnection`、`OkHttp` 的 Java App 直接获得 **TLSv1.2 / TLSv1.3** 与现代密码套件支持。
* **`external/okhttp` 适度升级**：升级到支持现代连接池与 HTTP/2 的兼容分支，进一步改善 Java 层的弱网连接复用效率。
* **明确边界**：Java 层**不**强塞 HTTP/3（QUIC）。在 1GB RAM + 无 NEON 的 3.0.13 内核上性价比极低，HTTP/3 留在 Native 隔离路径的 `curl` 或单个 App 内置 Cronet 中解决即可。

#### 2. 常驻服务精简（针对 1GB RAM 的流畅度质变）
在 AOSP 源码（`SystemServer.java`、产品 `mk` 配置）中直接砍掉智能电视完全用不到的手机专属后台服务，能稳定省出几十 MB 常驻内存，大幅减少 OOM 杀后台：
* **蜂窝电话栈**：`TelephonyService`、`Sms`、`RIL` 相关守护进程与 Java 服务。
* **无用系统服务**：位置/GPS 服务（`LocationManagerService`）、打印服务（`PrintManagerService`）、NFC、传感器轮询、多余的蓝牙 Profile（如 HFP/PBAP/MAP）。
* **系统应用层**：剔除臃肿的手机桌面、壁纸、图库、邮箱等预装 APK，只保留精简 TV Launcher 与核心设置项。

#### 3. 明确的“不要动”清单（避免高成本负收益）
* **不要替换 Dalvik → ART**：API 断代 + GC 内存开销上升，1GB RAM 机器只会更卡。
* **不要强升系统 WebView（`chromium_org`）**：跨代移植工作量巨大且极吃内存，网页需求直接交由独立轻量浏览器解决。
* **不要硬升 `ICU`（`libicuuc.so` / `libicui18n.so`）或 `libskia.so`**：前者体积庞大（吃爆 2GB eMMC）且与 `libcore` 强绑定；后者 C++ ABI 断代且深度耦合 OpenGL ES 2.0 `hwui` 管线。

---

### 三、 推荐落地与验证顺序

1. **先做零风险底座**：更新 `cacerts` 根证书 → 编译替换 `zlib-ng`、`sqlite3`、`libexpat`、`libjpeg-turbo`（关 NEON）、`freetype`、`libwebp`（全部用 `.new` + `chmod` + `mv` 原子替换后重启）。
2. **再补工具与隔离库**：部署 `/system/opt/openssl3/`（OpenSSL 3.5 LTS）+ `curl` + `dropbear` + `toybox` + `mksh`（`sh.new` 原子替换）。
3. **最后动 Java 核心**：编入静态链接 BoringSSL 的 `Conscrypt`（`libjavacrypto.so` + `conscrypt.jar`）并精简 `SystemServer` 无用服务，重刷或重启 Zygote。
4. **统一验收指令**：
   * 查无符号/指令崩溃：`adb logcat -d | grep -iE "SIGILL|SIGBUS|cannot locate symbol|UnsatisfiedLinkError"`
   * 查 Native TLSv1.3：`/system/opt/bin/curl -sS https://www.howsmyssl.com/a/check | grep -o '"tls_version":"[^"]*"'`（应返回 `"TLS 1.3"`）
   * 查 `Conscrypt` 加载：`adb logcat -d | grep -iE "conscrypt|javacrypto|ssl"`（无异常报错）