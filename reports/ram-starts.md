# 临时启动记录（12 GB + 256 GB，华星屏）

都用 `fastboot boot` 从内存启动。前两次没有写入任何分区；第 3 次之前经机主同意把系统镜像写入 `userdata`，其余分区没有改动。前三次的屏幕内容由照片抄录，略去栈帧与内存页数；第 4 次起取自 USB 日志。

## 第 1 次：2026-12-25 15:44（+08）

UEFI、屏幕和内核交接正常。内核随后在 `IODTGetICellCounts()` 停止，因为导出的 `/arm-io/gpu` 节点带有 `interrupts`。`ac23e16` 停用了这个节点。

## 第 2 次：2026-12-25 16:25（+08）

| 项目 | 值 |
| --- | --- |
| 源码 | `44cc7b07abe481f05e230ee7b2d651c28f295df6`，UniXNU 核心 `733ec93` |
| 附加参数 | `scripts/package.sh … --kernel-arg native-ufs-diagnostics=1`（只多读寄存器，让存储失败时显示全部状态） |
| boot.img SHA-256 | `ce26893d545cbe43ea47a8995f5064766b595a410ca637fd0240e4b483860fef` |

内核越过上次的停止点，走完存储之前的驱动启动调用，然后停在预期的位置：平板上没有 macOS 系统镜像。

```text
UFS ROOT FAILURE: root manifest rejected
stage=root manifest result=00000000
HC cap=1587031f ver=00000300 hcs=0000010f hce=00000001 db=00000000 is=00000000
DMA=810660000 UTRL=0 SMMU smr=800000e0 s2cr=00000049 cbar=00010000 sctlr=00000000
CMD n=7 type=01 op=28 lun=00 ocs=00 rsp=21000000 scsi=0000 power=33
PROTOCOL reject=0 residual=0 sense=000000 SMMU slot=112 id1=6000004b
QUEUE rsr=0 ahit=0 polls=32 dbSeen=1 isSeen=1 isBefore=400 contiguous=20c000
FAULT global=0->0 syn=0 cb=400->0 syn=0 far=0 id2=5111 cba2r=1
UIC pa=00000000 dl=00000000 net=00000000 tr=00000000 dme=00000000
GPT/read lba=2a1600 userdata=2a1600..3adf3fa magic=e6142b1a b9846bd4 manifest=1
WINDOWS found=0 prepared=0 published=0 bytes=0 policies=0 verify=ffffffff
IO reads=0 failures=0 pubPhase=0 window=4294967295
```

- `userdata=2a1600..3adf3fa` 与安卓里实测的分区起止（2758144、61731834）完全一致，说明 GPT 读取正确。
- `power=33`：交接时 UFS 芯片处于断电状态，驱动发 START STOP UNIT 唤醒后才读到数据。
- 最后一条命令是 READ(10)，返回正常；SMMU 没有报错，UniPro 错误寄存器全为 0。
- `manifest=1`：分区开头是安卓的数据，没有 `SHNGROOT` 标记。

这次只证明了少量读取。写入、持续读取和根卷挂载都没有验证；触摸、USB、GPU 等驱动只能确认没有让内核停止，功能没有验证。

## 第 3 次：2026-12-25 17:06（+08），已写入系统镜像

| 项目 | 值 |
| --- | --- |
| 源码 | `44cc7b07abe481f05e230ee7b2d651c28f295df6`，UniXNU 核心 `733ec93` |
| 附加参数 | `data-reset=1 exec-log=1 vc-text=1 build-tag=a`（`data-reset=1` 只用于首次安装，会重建数据卷） |
| 启动镜像 SHA-256 | `9011b9c1ea7761278262e7139d533c4de6dc0c6178093dd2b8ae648267704161` |
| 写入 | `fastboot flash userdata`，稀疏格式分 22 段，每段都返回 OKAY，共 427.657 秒 |

macOS 的用户态已经运行：launchd 正常启动各个服务，它们从 `disk2s1`（APFS）读取文件，多数正常退出。启动后约 9 分钟仍在运行，内核没有停止。

没有出现桌面。`WindowServer` 能打开显示设备，然后自行中止，launchd 再次启动它，如此循环：

```text
exec: pid 482 WindowServer
request_power_change fId 17 second_external 0 powerstate 1 fdisplaytype 0
AMFI: Denying core dump for pid 482 (WindowServer)
exit: pid 482 WindowServer status 0x6 reason 2:6 flags 0
```

照片里没有显卡驱动的日志，当时不知道 Adreno 730 有没有启动。第 4 次的日志给出了答案：显卡驱动没有启动成功，`WindowServer` 等不到 Metal 设备。

当时在源码里找到的缺陷是另一处，位置更靠后：驱动从不上报“显卡能看到 CPU 缓存”，Turnip 因此不提供带缓存的一致内存，metal2vulkan 会拒绝这块显卡。`drivers/LiuqinAdreno/LiuqinAdrenoCoherence.cpp` 改为先在硬件上验证读写两个方向，再据此上报。这项修改到第 4 次启动时还没有机会执行。

## 第 4 次：2026-12-25 18:13（+08）

| 项目 | 值 |
| --- | --- |
| 源码 | `c7134b051468ca1cad0573280ced1c5581be5303`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 vc-text=1 build-tag=a` |
| 启动镜像 SHA-256 | `3140f219c58ab09d81c1b90b9260ad9eb3af1ce302dbf94abf7f32c23c167f4d` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

内核日志第一次经 USB 串口（`usb=4`）传到电脑，启动后约 28 秒开始收到。`WindowServer` 仍然每 31 秒左右中止一次，没有桌面。显卡驱动停在这里：

```text
LIUQIN ADRENO: parent ARC votes ok result=0 a=0x8 b=0x9
LIUQIN ADRENO: CX clocks result=0 a=0x901000000000 b=0x6
LIUQIN ADRENO: GPU SMMU actual IDs result=0 a=0x4c017e1840000016 b=0x5511
LIUQIN ADRENO: FAIL GMU SMMU result=1 a=0x0 b=0x0
```

在 `start_smmu()` 里找到一处必然失败的地方：它要把一块 8 KB 的缓冲区改成不经 CPU 缓存，而核心的 `NativeAdrenoSetPagesCacheMode()` 只接受整页。macOS 内核的页是 16 KB，8 KB 不足一页，每次都会被拒绝。这份代码来自 iPadOS 移植，那边的内核页是 4 KB，所以没有出现过。这一步之前的几项检查失败时也只返回，不写名称，所以这次是不是停在更早的地方，要看下一次启动的日志。在电脑上用同一个函数测试：16 KB 页时传入 8 KB 返回 `0xe00002c2`，取整到一页后成功；4 KB 页时两种都成功。修复后所有缓冲区都占整页，`start_smmu()` 和下一步 `PongAdrenoCpPrepare()` 的失败点会写出自己的名称。修复还没有在平板上运行过。

同一份日志里的其他结果：

- 存储：这次没有带 `data-reset=1`，第 3 次建立的数据卷原样可用（显卡组件 41 个文件中 40 个内容相同，1 个因为换了镜像而重写）。
- 内存：`616930 free pages`，每页 16 KB，约 9.4 GB。
- 处理器：8 个核心都在运行，频率驱动已启动。
- 触摸：华星固件启动成功，内核收到 2 帧触摸数据；坐标和手势没有检查。
- 按键、背光驱动初始化完成，没有测试按键动作和亮度调节。
- 电量计：62%，4050 mV。
- 蓝牙：芯片通电，固件 `BTFW.HSP.2.1.0-00680-VER_PATCHZ-1` 加载完成；没有测试配对和连接。

## 第 5 次：2026-12-25 18:36（+08），显卡启动，桌面运行

| 项目 | 值 |
| --- | --- |
| 源码 | `a1165daa71b07e4d7c120a622f2c946abf274d76`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 vc-text=1 build-tag=a` |
| 启动镜像 SHA-256 | `1e7354a14ac2fc84a290e4ebbee22b1365996ae517bfa774a36ab7c2375293a0` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

启动前用 `liuqin-usb-log.py --fastboot` 让正在运行的平板重启，约 5 秒后进入 fastboot，不需要按键。

显卡驱动从头到尾都成功了，第 4 次停住的那一步也在其中：

```text
LIUQIN ADRENO: GMU native4K context result=0 a=0x1 b=0x6
LIUQIN ADRENO: GPU 48b ctx/SQE ready result=0 a=0x3000000024 b=0x700000004
LIUQIN ADRENO: GMU fw/HFI result=0 a=0x1f98000000001 b=0x4
LIUQIN ADRENO: GMU power result=0 a=0x1e00000000 b=0x4
LIUQIN ADRENO: CP_ME_INIT drained result=0 a=0xa b=0x1
LIUQIN ADRENO: PAS13 ZAP auth result=0 a=0x700000000 b=0x0
LIUQIN ADRENO: GPU IRQ 332 result=0 a=0xa003 b=0x0
LIUQIN ADRENO: GPU sees CPU caches result=0 a=0x100000040 b=0x40004000400
LIUQIN ADRENO: CP ready; nonsecure fence ok result=0 a=0x1 b=0x76737a
LIUQIN METAL: AGXAccelerator registered (NativeAdrenoMetal / A730 0x07030002)
```

- 上次启动停住的原因因此得到证实：改动只有整页缓冲区和失败名称，`start_smmu()` 这次通过。
- “显卡能看到 CPU 缓存”是测出来的：读、写两个方向各 1024 个字都正确。
- `WindowServer` 只启动一次，没有中止。Metal 插件送出 256 帧，失败 0 帧；插件自己抽查的 4 帧没有不一致的行。
- 账户自动登录，`Dock`、`Finder`、`SystemUIServer`、`ControlCenter`、`MenuBarAgent` 都在运行。日志里没有显卡错误，也没有内核停止。
- `Dock` 在启动 32 秒后以退出码 1 退出一次，马上重新启动，之后一直在运行；`CacheDeleteExtension` 和 `WallpaperLegacyExtension` 各崩溃一次；部分小组件在刚登录时因为超时被系统结束（`ChronodWidgetExtensionWatchdog`）。这些原因都没有查。
- 经 USB 连着 Mac 时电池在充电：第 4 次启动时 62%，这次 67%。

机主看到的结果：**桌面显示出来了，但是竖屏，触摸没有反应**。亮度、声音没有检查。

- 竖屏：面板本身是竖的（1800x2880），显示驱动照原样上报，macOS 就按竖屏画桌面。官方的 Pad 6S Pro 面板天生是横的，所以上游没有旋转。
- 触摸：触控芯片正常，但是 `package/HidInputProbe.cpp` 缺少官方在 macOS 上默认的 `split=1`，而 `NativeHidInput.cpp` 已经按它处理，结果触摸屏设备没有建立，系统收不到触摸。
- 开机 764 秒后系统因为没有操作而让屏幕变暗，并反复进入和退出浅睡眠。1236 秒有一次按键，系统完整唤醒，背光 86 毫秒后恢复；1399 秒再次变暗。说明按键事件能到达 macOS。
- 日志记录到 5367 秒，没有内核停止。

针对前两点的改动（还没有在平板上运行）：显示驱动向 macOS 上报 2880x1800，每一帧在写到屏幕前旋转，由显卡完成，显卡不可用时由处理器完成（`patches/gopframebuffer/0001`、`patches/adrenometal/0002`）；触摸坐标用同一条规则旋转；补上 `split=1`。`gop-landscape=0` 可以退回竖屏。旋转程序用同一套翻译器在软件 Vulkan 上按平板的实际尺寸逐像素比对过，没有错误的像素。

## 第 6 次：2026-12-25 21:27（+08），横屏显示，触摸进入系统

| 项目 | 值 |
| --- | --- |
| 源码 | `2e4b582b22721a17c685ea9fd6c1ad7ea24df2af`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 vc-text=1 build-tag=a` |
| 启动镜像 SHA-256 | `0794ea81aeeb594f7f20bb90601e1c2c58101534e87abc7adb3a368d75972ded` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

```text
NativeLegacyDisplay: scanout 1800x2880 shown as 2880x1800
[hid] touch digitizer published
[hid] touch event service AppleUserHIDEventService, picture turned
[hid] touch report ...: panel 17935,8764 -> 9971,117 of 32767, result 0
```

- 横屏：macOS 按 2880x1800 画桌面。1821 帧全部成功，抽查的 4 帧旋转后没有不一致的行。
- 触摸：触摸屏设备建立成功，系统识别为 10 点触控（第 5 次是 0）。点按和一次拖动的坐标都按规则旋转，每次上报的结果都是 0。
- `WindowServer` 只启动一次，桌面程序都在运行，记录到 5411 秒没有内核停止。
- 182 秒时系统因为没有操作而睡眠、屏幕变暗，998 秒被唤醒，背光 106 毫秒后恢复；1060 秒再次变暗。
- 帧率偏低：静止时每帧复制 6–7 毫秒，唤醒后的 60 秒里画面一直在动，每帧约 40 毫秒（约每秒 25 帧）。原因还没有查清，当时的显卡频率没有记录。

机主看到的结果：**键盘保护套的按键和触控板没有反应**。这次的镜像里没有键盘驱动。画面方向和触摸位置是否准确，机主还没有回答。

针对这次结果的改动（还没有在平板上运行）：

- 新增键盘保护套驱动 `package/LiuqinKeyboard.cpp`。转接芯片 WN8030 在 I2C13 上，引脚、供电、时序和数据格式取自在同型号平板上能用的 Linux 移植；键盘和触控板设备（`KeyboardCover.cpp`、`Wn8030.c`）取自官方 UniXNU-sheng，改成本机触控板的坐标范围。默认启用，`keyboard=0` 关闭。日志不记录按了哪些键。
- verssionhack 的移植在同型号平板上试过键盘，I2C 写入超时，两根总线一直是低电平。本驱动先请求 L12C（1.8 V）和 L13C（3.3 V）两路供电，并在日志里记录供电前后的总线电平。
- 亮度第一次被设置之前，处理器和显卡的调频程序把屏幕当作已关闭，显卡停在 220 MHz。现在用启动时读到的亮度。
- 日志每 2 秒记录一次显卡频率和占用率，用来查帧率。
