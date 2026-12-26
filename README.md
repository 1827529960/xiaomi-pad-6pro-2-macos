> 此源码仅经过构建测试，未经实机测试，请勿刷入设备。
> Build-tested only; not tested on real hardware. Do not flash.

# UniXNU-liuqin（Xiaomi Pad 6 Pro / SM8475）

> **本仓库是 12 GB + 256 GB 版本的适配**，基于 [Dimerry/UniXNU-liuqin](https://github.com/Dimerry/UniXNU-liuqin) `9b65699`（8 GB + 128 GB）。下文其余内容来自上游，凡写 8 GB / 128 GB 之处以本节为准。

| 项目 | 本仓库的值 | 来源 |
| --- | --- | --- |
| 内存布局、`owned_memory_size = 0x180000000` | 12 GB；已与本机 `/proc/iomem` 核对：高位内存 `0x800000000–0x8398FFFFF`、`0x840000000–0xA7FFFFFFF` 可用 | [1696108518/UniXNU-liuqin-ipados27](https://github.com/1696108518/UniXNU-liuqin-ipados27) 的 12 GB 真机 |
| `userdata` `last_lba = 61731834` | 256 GB | 本机只读实测（`sda35`，241,556,238,336 字节），与 [jcs66/UniXNU-liuqin-ipados27](https://github.com/jcs66/UniXNU-liuqin-ipados27) 的 256 GB 真机一致 |
| `data_gib = 200` | 根镜像余量 23.9 GiB | 按分区大小计算 |
| `ir3-debug=noaliastex` 与 `patches/adrenometal/` | Adreno 730 花屏修复 | jcs66，iPadOS 27 真机验证；macOS 上未验证 |
| `drivers/SoftwareAES` 源码 | 上游只留了空的子模块指针，构建会静默跳过 AES 驱动 | [UniXNU/SoftwareAES](https://github.com/UniXNU/SoftwareAES) `6354bd7`（即指针所指版本） |
| `touch-fw=0` | 华星（CSOT）屏 | 本机实测面板 `mdss_dsi_m81_42_02_0b`；天马屏（`m81_36_02_0a`）须用 `touch-fw=1`，用错会左右颠倒 |
| UniXNU 核心 | 固定 `733ec93` | 之后的 `main` 与 `patches/unixnu/0004` 冲突 |
| `ShengUfs`、`QcomDwc3`、`ShengHidInput` 的芯片与面板参数 | SM8475 / 1800×2880 | 官方驱动写的是平板 6S Pro（SM8550）的值。存储、USB 取自 jcs66（同型号真机），触摸按本机面板尺寸；`scripts/check-liuqin.py` 会拦截改回去的情况 |

面向小米平板 6 Pro（`liuqin` / `23046RP50C`，Qualcomm SM8475）的 **UniXNU Format 2 设备仓库**，已重新移植到官方 `UniXNU/UniXNU` 与 `UniXNU/uefi-sheng` main（本次本地构建基线：核心 `733ec93`、UEFI `f8cd578`；对照官方 `UniXNU-sheng` main `358df51`）。

仓库只保存源码、配置、补丁、清单与必要的设备初始化数据；不包含 IPSW、Apple 二进制、内核/启动镜像、userdata 镜像、Data seed 或任何构建输出。

目标配置为 **macOS 27.3（`26C5035r`，arm64e）**，面向 **8 GB RAM + 128 GB 存储** 的 `liuqin`，默认选择 Tianma 面板触控固件（`touch-fw=1`）。

## 当前验证状态

| 项目 | 状态 |
| --- | --- |
| 内核 / package / UEFI 固件 | 已在本地 macOS 27.3（arm64e）完成构建测试 |
| userdata / payload / boot.img | 已按本地流程构建测试（产物未提交） |
| 实机启动 | 临时启动 19 次（2026-12-25 至 26，`fastboot boot`），见 [reports/ram-starts.md](reports/ram-starts.md)：第 5 次显卡启动成功，账户自动登录，桌面程序（程序坞、访达、菜单栏）运行，`WindowServer` 不再中止；第 6 次桌面改为横屏，触摸坐标进入系统（方向和位置待机主确认）；第 7 次键盘保护套的按键和触控板可用；第 8 次 macOS 能调节亮度；第 9 次 Wi-Fi 联网，Safari 能打开网页；第 10 次开着盖子能睡眠并由电源键唤醒，“照片”能打开；第 14 次试新的 Wi-Fi 协议栈（分支 `wifi-full-stack`，为 WPA3 准备）和自动屏幕键盘，两样都没有用起来；第 15 次改正后，新协议栈能联网（WPA2） |
| 硬件功能 | UFS 读写、根卷和数据卷（重启后保留）、8 核、系统可用内存 9.62 GiB（低位 2 GiB 没有交给 macOS，见第 7 次记录）、电量计、USB 日志串口正常；GPU（Metal，经 metal2vulkan）启动并持续送出画面；触摸固件和蓝牙固件能启动，触摸、键盘保护套的按键和触控板上报被系统接受；侧面按键能唤醒变暗的屏幕。亮度、Wi-Fi（WPA2）、Safari 和“照片”可用；电源键睡眠和唤醒可用（睡过 41 秒），合盖睡眠、开盖唤醒成功过一次（0.76 秒），更长的睡眠**未验证**；第 10 次启动里**唤醒后没有要求密码**（登录时 `loginwindow` 登记睡眠通知失败，见记录）；触控板最多报三根手指，手势要设为“用三指轻扫”；掉电快：屏幕最亮、放着音乐时整机约 14 W；扬声器有声，但**没有扬声器保护，请勿长时间大音量播放**；“音乐”和“TV”会卡住 |
| 刷机 / 安装 | **禁止；本仓库源码未经实机验证，请勿刷入** |

`porting.toml` 只记录当前源码实现状态与已知限制；`reports/` 中保留的是上游早期 iPadOS 27.0.1 / 12 GB + 512 GB 基准的历史记录，不代表当前 macOS 27.3 / 8 GB + 128 GB 配置已完成实机验证。

## 当前板级配置

主要配置位于 `board.toml`：

- 设备：`liuqin`，SoC `SM8475`，SoC 源 `soc/sm8475`（本地 vendored，官方无公开 `UniXNU-sm8475-common`），kit `sheng`
- OS profile：`macos-27.3-26C5035r`
- 默认配置：`configs/liuqin_macos_defconfig`（16 KiB CPU + 4 KiB GPU 混合页表，`CONFIG_XNU_CRYPTO_BOOTSTRAP="source"`，`CONFIG_XNU_NATIVE_CS_HASH_CACHE=n`）
- 可选回退：`configs/liuqin_macos_4k_defconfig`（纯 4 KiB CPU 页面）
- 硬件 SKU：8 GB + 128 GB；`userdata` 几何按该 SKU 固定：
  - `first_lba = 2758144`（`0x2A1600`）
  - `last_lba = 30491642`（`0x1D15CDA`）
  - `lba_bytes = 4096`
  - 分区容量 `113,596,411,904` 字节（105.79 GiB）
- 触控：默认 `touch-fw=1` 选择 Tianma 固件（`firmware/novatek/novatek_nt36532_m81_fw_tm.bin`）；同时保留 CSOT 固件 `novatek_nt36532_m81_fw_csot.bin`（`touch-fw=0`）
- 组件：`ArmDTPlatform`、`ArmCpu`、`XnuPrelink`、`DarwinBoot`、`ShengUfs`、`VerifiedRoot`、`RamBlock`、`GopFramebuffer`、`AppleKeyStoreState`、`SoftwareAES`、`Adreno740`、`AdrenoMetal`、`AirNir`、`QcaBluetooth`、`QcomDwc3`、`QcomGeniSpi`、`ShengHidInput`、`ShengNovatekTouch`
- GPU 后端：`gpu_backend = "m2v"`（official `NativeMetal` 只支持 Adreno 740/750；liuqin 为 Adreno 730，保留审核过的 metal2vulkan/Turnip 路径）
- payload：256 MiB `LIUQINESP` 卷；`root_policies` 指向 `build/sheng-source-storage/root-policies.bin`；Data seed 默认 `data_gib = 80`，使用打包 Data ramdisk 与持久化 Data（`data-persist=2`）
- Data 卷 UUID：`F7F986C9-5BA6-4248-B29F-D978C43D4D25`
- ADT：`Mac17,11` / `K114cAP`，`chip_id = "6050"`，`owned_memory_size = "0x180000000"`（12 GB 机型，与上表一致），`unique_chip_id = "required"`（构建时提供合成十六进制 ID；默认 `00000001` 是公开值，硬件 UUID 由它算出，用默认值的机器都一样，也不会有序列号。要登录 Apple 账号，请自己生成一个随机值，用 `UNIXNU_UNIQUE_CHIP_ID` 传入，之后每次构建都用同一个，不要提交）
- 内核参数共 955 字节（低于 1000 字节上限），默认包含 `native-source-storage=1`、`native-ufs-root=1`、`touch=4 touch-fw=1`、`dpu-scanout=0`、`fb-gpu=1`、`gpu-metal=1`、`gpu-dcvs=1`、`audio=5`、`wifi=1`、`bluetooth=1`、`data-persist=2`、`log=1`、`build-tag=lq-mac27`
- 显示路径：默认走 GPU 呈现（`dpu-scanout=0`）；上游 SM8550 DPU 9.0 直扫路径不适用于 liuqin，SM8475 DPU 8.1 自动探测补丁在源码变化后暂未重新移植。共享 `GopFramebuffer` 的未选可选显示/DPU/standby 钩子由构建脚本提供 hidden weak 默认空实现。

## 仓库结构

| 路径 | 内容 |
| --- | --- |
| `board.toml` | Format 2 板级配置、userdata 几何、组件、内核归档/补丁序列、UEFI overlay、payload/ADT 配置 |
| `feeds.toml`、`unixnu.lock`、`local.toml.example` | SoC 源声明、依赖锁文件与本地覆盖示例 |
| `configs/` | `liuqin_macos_defconfig`（默认 16KiB）、`liuqin_macos_4k_defconfig`（4KiB 回退） |
| `dts/`、`soc/sm8475/` | `liuqin.dts`；vendored SM8475 SoC 配置、`sm8475.dtsi` 及 XNU 补丁 |
| `drivers/` | 设备侧驱动源码：`ShengUfs`、`ShengNovatekTouch`、`ShengHidInput`、`QcomDwc3`、`QcaBluetooth`、`SoftwareAES`（均同步自官方 main 并保留许可）、`QcomXnuUsbDebug`（USB 日志串口的控制器部分，MIT）、`LiuqinAdreno`、`LiuqinGpu`（一加移植的显卡内核接口，还没进镜像）、`LiuqinWifi`（QCA6490 上电和 ath11k 的接口部分）；`IONetworkingFamily` 是 Apple 公开的头文件（APSL），编译 en0 用 |
| `package/` | 内核侧板级源码：上游 main 同步的 `BootLog.c`、`BootDiagExport.c`、`BootWatchdogPolicy.c`、`BootReset.c`、`BootLatencyTrace.c`、`SourceStorage.cpp`、`SourceRootBinding.cpp`、`SourceRootPolicies.cpp`、`KeyStoreProbe.cpp` 等，以及保留的 liuqin 硬件探测/后端实现；`UsbLog.c` 是 `usb=4` 的 USB 日志串口 |
| `firmware/` | `uefi-sheng` overlay（`Platforms/Xiaomi/liuqinPkg`、`Resources/Configs/liuqin.toml`）、Novatek 触控固件、蓝牙固件清单与 `README.md` |
| `hal/` | macOS 音频服务插件 `ShengAudioPlugIn.c` 与 `Info.plist` |
| `patches/` | `unixnu/` 设备侧 UniXNU 补丁、`gopframebuffer/` 与 `adrenometal/` 显示和 Metal 插件补丁（竖屏面板横屏显示等）、`xnu-12377/` 与 `xnu/` 设备内核补丁、`ram-desktop.patch` |
| `status/` | 菜单栏状态软件 ErhaiStatus 在本机的设备配置和一行补丁（不带它的源码），构建用 `scripts/build-status-app.sh` |
| `scripts/` | 构建/准备脚本（DTB、显示/GOP、Adreno、Wi-Fi、音频、蓝牙、日志、Data seed、userdata、root policy 准备、静态检查等）、ABI JSON fixture、`policies/macos-27.3-26C5035r` 签名策略头与校验记录 |
| `reports/` | 上游历史 iPadOS 27.0.1 / 12 GB + 512 GB 记录（非当前 macOS 验证） |
| `porting.toml` | 当前源码实现状态、构建流程与未验证限制的 13 个区域记录 |
| `.github/workflows/` | `macos-lab.yml`（Format 2 构建流程，仅上传报告）、`porting-record.yml` |
| `AGENTS.md`、`LICENSE` | 当前开发规则说明与 BSD-2-Clause-Patent 许可；各驱动/组件保留自身许可 |

## 标准 Format 2 构建流程

本仓库是设备仓库，需要外部 UniXNU 核心与 `uefi-sheng` 仓库配合。本次本地构建使用工具链 Python 3.13（系统 Python 3.9 缺少 `tomllib`）以及 macOS + Xcode（iPhoneOS SDK）、Homebrew `llvm`/`lld`、`mtools`、`dtc`、`nasm`、`glslang`、`shaderc`、`spirv-tools`、`ipsw`、`openssl@3`、`unifdef`、`zstd`、`cmake`、`ninja`、`rustup`/`bison` 等主机工具。

在外部 UniXNU main 检出目录内执行（`<device>` 指向本仓库，`<uefi>` 指向 `uefi-sheng` main 检出）：

```sh
# 0. 环境（本地示例：UNIXNU_DEVICE / UNIXNU_UEFI 指向本仓库与 uefi-sheng）
export UNIXNU_DEVICE=/path/to/UniXNU-liuqin
export UNIXNU_UEFI=/path/to/uefi-sheng
export UNIXNU_IPSW_BUILD=26C5035r UNIXNU_XNU_TARGET=macosx

# 1. 在 UniXNU 检出中应用设备侧补丁（scripts/package.sh 也会自动幂等应用），再配置、同步、检查
for patch in "$UNIXNU_DEVICE"/patches/unixnu/*.patch; do git apply "$patch"; done
./unixnu defconfig liuqin_macos_defconfig -D "$UNIXNU_DEVICE" --os macos-27
./unixnu fetch -D "$UNIXNU_DEVICE"
./unixnu status --json -D "$UNIXNU_DEVICE"

# 2. 内核（含设备补丁、归档与 prelink）
./unixnu build kernel -D "$UNIXNU_DEVICE"

# 3. 本地 root policy/Data seed 准备（写 defconfig；首次生成 Data seed 需要本地 seed 或管理员权限）
python3 "$UNIXNU_DEVICE/scripts/prepare-macos-install.py" --page-size 16k
#   可选：已有 Data seed 时传入
#   UNIXNU_DATA_RAMDISK=/path/to/liuqin-data.dbr python3 scripts/prepare-macos-install.py --page-size 16k

# 4. package / firmware
./unixnu build package -D "$UNIXNU_DEVICE"
./unixnu build firmware -D "$UNIXNU_DEVICE" --uefi "$UNIXNU_UEFI"

# 5. userdata（OS / SystemOS / App 镜像 + 三个 .vroot 块哈希对象）
python3 "$UNIXNU_DEVICE/scripts/build-userdata-macos.py" --page-size 16k

# 6. payload（使用合成 unique-chip-id 与本地 Data seed；不提交产物）
./unixnu build payload -D "$UNIXNU_DEVICE" --uefi "$UNIXNU_UEFI" \
  --unique-chip-id 00000001 --data-ramdisk build/liuqin-data.dbr

# 7. boot.img（192 MiB 以内）
./unixnu bootimg -D "$UNIXNU_DEVICE" --uefi "$UNIXNU_UEFI"
```

便捷封装：`scripts/package.sh --os macos --page-size 16k --gpu-backend m2v --uefi ../uefi-sheng` 会先运行 `prepare-macos-install.py`，再以 `unixnu release` 走内核/package/firmware/payload/bootimg 流程；`scripts/build-userdata-macos.py --page-size 16k` 单独生成 userdata。4 KiB CPU 回退请把 `--page-size` 与 defconfig 换成 `4k` / `liuqin_macos_4k_defconfig`。

说明：

- `CONFIG_XNU_SOURCE_STORAGE_TABLES="userdata"` 要求把 `OS.vroot`、`SystemOS.vroot`、`App.vroot` 块哈希对象放进 userdata 镜像；`prepare-macos-install.py` 从本地解密的 IPSW 卷生成 `build/verified-root-{OS,SystemOS,App}` 下的完整哈希表，并校验镜像 SHA-256 与 UUID 与 `scripts/policies/macos-27.3-26C5035r/*/verification.json` 记录一致；本地重新生成时使用 `tree/build/verified-root-host/keys` 中的 owner key（若不存在则由 `make-root-policies.py` 生成新 key），并通过 VerifiedRoot C 校验器对全部 4096 字节块逐块验证。
- `SourceRootPolicies.cpp` / `SourceRootBinding.cpp` 使用官方 main 的 VerifiedRoot 校验路径，已移除旧版 Cupid 阶段“跳过校验”的临时逻辑；`SourceRootBinding.cpp` 仅补充官方 main 缺失的 `native_owner_boot_manifest_provided`、`native_owner_cache_diagnostic` 与 `native_owner_publish_boot_manifest_seeded` 包装函数。
- `BootLog.c` / `BootDiagExport.c` 等上游 main 诊断源码引用了 liuqin 未选择的可选模块（Video/指纹/面板电源等）；`scripts/gen-liuqin-weak-defaults.py` 在构建时只为这些 weak_import 生成 hidden weak 默认符号，不改变已启用模块。
- Data seed 由 `scripts/make-macos-data-seed.py` 或传入的本地 `UNIXNU_DATA_RAMDISK` 保留生成，UUID 固定为 `F7F986C9-5BA6-4248-B29F-D978C43D4D25`；seed 与任何构建产物都不提交、不发布。
- `.github/workflows/macos-lab.yml` 采用相同的 Format 2 流程（先 defconfig，再 kernel/package/firmware/userdata/payload/bootimg），仅上传 `build-reports` 文本报告，不上传任何镜像；`porting-record.yml` 复用官方 `UniXNU/UniXNU` 校验工作流。
- **即使本地构建全部通过，当前源码也未经实机测试，禁止刷入设备。**

## 许可与来源

项目主体采用 BSD-2-Clause-Patent（见 `LICENSE`）；`drivers/`、`firmware/`、`hal/` 等目录中的组件保留各自上游许可与来源说明（官方 main 同步的 `ShengUfs`、`ShengHidInput`、`ShengNovatekTouch`、`QcomDwc3`、`QcaBluetooth`、`SoftwareAES` 保留其 `LICENSE`/`NOTICE`/`README.md`）。设备仓库结构源自早期 `UniXNU-liuqin` Format 2 布局，并针对 8 GB + 128 GB / Tianma / macOS 27.3 与官方 main 重新适配；上游版本与锁文件见 `unixnu.lock` 与 `feeds.toml`。