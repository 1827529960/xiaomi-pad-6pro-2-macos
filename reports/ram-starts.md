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

## 第 7 次：2026-12-26 14:59（+08），键盘保护套可用

| 项目 | 值 |
| --- | --- |
| 源码 | `3646c90`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 vc-text=1 build-tag=a` |
| 启动镜像 SHA-256 | `0352a0758004a66a920a683e36236573a1fe42d9376cfc7db74132eb902ff2f4` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 键盘保护套：供电前两根总线都是低电平，L12C 和 L13C 供电后都变高；转接芯片回答版本 `XM2022-214-1503A`，I2C 失败 0 次。这就是 verssionhack 移植里写入超时的原因：没有给它供电。
- 系统接受了键盘和触控板两个设备，触控板由 `AppleMultitouchTrackpadHIDEventDriver` 接管。约 570 秒时有 88 次按键上报、20600 次触控板上报，坐标范围 x 323–2681、y 0–1787。保护套的媒体键（亮度、音量等）还没有收到过上报。
- 帧率：显卡大多在 900 MHz（最高档），占用率 3–85%；画面变化时每秒 48–112 帧，复制一帧的中位数是 5 毫秒，9966 帧全部成功。第一分钟里有些帧要 30–50 毫秒。
- `WindowServer` 只启动一次，没有退出，1574 秒时仍在运行，没有内核停止。
- 内存：机主看到 9.62 GB，与日志一致（`vm_page_bootstrap` 630656 页 × 16 KB = 9.62 GiB）。

  | 部分 | GiB |
  | --- | --- |
  | 平板的物理内存 | 12.00 |
  | 低位 2 GiB（`0x80000000` 起）没有交给 macOS：基带、音频处理器、安全固件、开机画面和本移植的 DMA 缓冲区都在这里，内核的“窗口外内存”也只接受 4 GiB 以内的跨度，覆盖不到它 | −2.00 |
  | 高位内存里固件保留的一段（`0x839900000`–`0x840000000`） | −0.10 |
  | 其余差额，启动时已被占用（没有逐项核实） | −0.28 |
  | macOS 可用 | 9.62 |

  原装 Android 可用 11.28 GiB（`MemTotal` 11828188 kB），它能用低位那 2 GiB 里没有被固件占用的部分。

机主报告的五个问题，和从日志里查到的原因：

| 问题 | 查到的原因 | 状态 |
| --- | --- | --- |
| 亮度不能调 | 驱动只允许 iPadOS 的 `backboardd` 设置背光，macOS 由 `WindowServer` 和 `corebrightnessd` 设置 | 已改，还没有在平板上运行 |
| 提示 `WindowServer` 意外退出 | 这次启动里它没有退出过。第 8 次读到的报告全部是显卡修好之前留下的 | 不是新故障 |
| Wi-Fi 打不开 | 镜像里没有启用 Wi-Fi（`wifi=0`） | 已移植，还没有在平板上运行 |
| Safari 意外退出 | 启动约 1.7 秒后自己中止（SIGABRT），日志里没有原因；“照片”两次同样中止 | 原因在第 8 次查明 |
| Win+Q 不能退出访达 | macOS 的访达本来就没有“退出”命令 | 不是故障 |

针对这次结果的改动（还没有在平板上运行）：

- Wi-Fi：QCA6490 用 Linux v7.0.14 的 ath11k 驱动，经 UniXNU/Ath12kWifi 的公共层编入内核（`scripts/build-liuqin-ath11k.py`）；PCIe 上电部分取自在同型号平板上能用的 jcs66 移植；macOS 一侧的 en0（`package/ShengEthernet.cpp`、`package/WifiNet.cpp`）取自官方 UniXNU-sheng。固件从平板自己的 modem 分区只读读取。目前只支持开放网络和 WPA2 密码网络，不支持 WPA3 和隔空投送。
- 原来只提供网卡名和地址的 `LiuqinIdentityEthernet` 由上面的 en0 代替，地址不变。
- `usb=4` 时，把 macOS 写的崩溃报告的摘要（异常、终止原因、进程留下的信息、调用栈）送进 USB 日志（`package/CrashReportLog.c`），用来查 Safari 和“照片”。
- 音频处理器和 Wi-Fi 会同时读 modem 分区，读取代码加了锁。

## 第 8 次：2026-12-26 15:43（+08），查明 Safari 中止的原因，Wi-Fi 停在内存检查

| 项目 | 值 |
| --- | --- |
| 源码 | `682f72a`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 vc-text=1 build-tag=a` |
| 启动镜像 SHA-256 | `52053fc4f9576c65f6e3e3fa5b1f1d9afd8cb20e07e8f9d2c2342d1ac4c0f3e9` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 亮度：macOS 的请求被接受。118 秒时拖动滑块，在约一秒里连续收到 1834 到 0 再回到 102 的请求。机主随后确认亮度调节正常。
- Wi-Fi：五路供电就绪，QCA6490 的 PCIe 链路和寄存器窗口建立（48.37 秒），随后停在“WiFi DMA page outside SM8475 output range”。原因是移植来的代码按 4 KB 一页计算内核页号，而这个内核一页是 16 KB。检查在改动任何内存属性之前就停下了，macOS 照常启动，en0 也已注册。
- Safari 和“照片”：崩溃报告通过 USB 日志读出，这次新产生的两份与以前的停在同一处。它们启动时会查询 OpenGL 渲染器，`AppleMetalOpenGLRenderer` 只认 AMD、NVIDIA、Intel 的显卡，或支持 Apple5 系列的显卡；两者都不是时它直接中止进程（`GLDDeviceRec::initWithDisplayMask`）。`WallpaperLegacyExtension` 也停在这里。
- `WindowServer` 的约 25 份报告都停在“没有 Metal 设备”，是显卡修好之前的启动循环留下的。平板的时钟每次启动都从同一天开始，所以报告上的日期不能用来判断是哪一次启动。
- 触控板和触摸继续有上报，没有内核停止。

机主报告的两个新问题：

| 问题 | 查到的原因 |
| --- | --- |
| 合上键盘保护套不休眠 | 驱动合盖时只发一次 80 毫秒的电源键（iPadOS 的做法），macOS 的 `loginwindow` 忽略短于 350 毫秒的按压；也没有把盖子的状态告诉电源管理 |
| 短按电源键没有反应 | 同样是按压太短被忽略。另外系统睡眠没有登记唤醒源，睡下去也会立刻返回 |

针对这次结果的改动（还没有在平板上运行）：

- Wi-Fi 的内存检查和属性设置改用内核自己的页大小。
- 显卡不再声明 `IOGLBundleName`，macOS 改用自带的软件 OpenGL 渲染器（`GLRendererFloat`）。在 Mac 上只用这个渲染器试过“照片”要求的像素格式，能取得。
- 电源键的短按延长到 420 毫秒（取自官方 UniXNU-sheng）；合盖和开盖直接告诉电源管理，背光随盖子熄灭和恢复。
- 系统睡眠登记两个唤醒源：打开盖子和电源键（`package/LiuqinSleep.cpp`，取自官方 `ShengSleep.cpp`，引脚换成这台平板的）。睡眠时只停处理器，各芯片不断电；键盘、触控板和触摸不能唤醒。
- 去掉与代码默认值相同的启动参数 `log-bluetooth=0`，给测试参数留出位置。

## 第 9 次：2026-12-26 16:07（+08），Wi-Fi 联网，Safari 能打开网页

| 项目 | 值 |
| --- | --- |
| 源码 | `65b8ec2`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a platform-sleep-wake-after=300` |
| 启动镜像 SHA-256 | `615522608de84922305182f34df51194c3836e1f5d5c56b668dcb38b99c319ff` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- Wi-Fi：QCA6490 的固件和这台平板的校准文件 `bdwlang.elf` 从 modem 分区读出并启动，登记 102 个频道，开机扫描到 23 个网络。机主从菜单栏连接一个 5 GHz 的 WPA2 网络，关联、四次握手、密钥和 DHCP 在 1.4 秒内完成。前两分钟收到 27 万个数据包，丢弃 0 个；最高一秒 14893 帧。链路是 80 MHz、VHT、单空间流。
- Safari：启动后没有再中止，网页进程正常，从多个网站取得内容。
- 合盖睡眠：盖子和电源键已登记为唤醒源（43.8 秒）。1011.0 秒合上盖子触发“Clamshell Sleep”，等满卡住的“音乐”和“TV”的 30 秒后，处理器在 1040.5 秒第一次真正睡下，0.76 秒后由开盖唤醒（INTID 240，关核失败 0 次），屏幕在唤醒通知后 20 毫秒亮起，Wi-Fi 没有断开。
- 开着盖子用电源键睡眠：进入睡眠后每次都在 1 毫秒内被叫醒，macOS 每 10 秒重试一次，2 分 45 秒里共 16 次，直到机主按键（屏幕约 1 秒后亮起）。叫醒它的是盖子引脚的一次误触发（INTID 240）：代码只看盖子此刻是否开着，不看它有没有动过。已改为睡眠中合上过再打开才算开盖。
- 锁屏界面按电源键没有反应：macOS 的 `loginwindow` 锁屏时不理会电源键，解锁后同一个键立刻能触发睡眠。已改为：短按之后 0.7 秒内 macOS 没有反应，由按键驱动请求睡眠。
- 取消睡眠后屏幕不亮：两次分别在 3.3 秒和 3.4 秒时取消，macOS 立刻要求恢复亮度，但背光驱动要等“系统已醒”的通知才放开，这个通知在 30 秒等待之后才来，屏幕因此多黑了约 27 秒。显卡的调频看到屏幕是黑的，这期间停在 220 MHz。已改为：睡眠途中 macOS 重新要求亮度时，等显示器出两帧画面就恢复背光。改动还没有在平板上运行。
- 声音：扬声器有声（机主用网易云音乐确认），但偏响，第 1 格相当于 MacBook Air 的第 3 格。原来的曲线第 1 格是 −31.6 dB；已换成 UniXNU-sheng 的 macOS 曲线，第 1 格 −40 dB，第 3 格 −30.5 dB。功放直接播放数据，没有加载扬声器保护固件和出厂校准，长时间大音量有损坏扬声器的风险。
- 触控板四指滑动没有反应，三指正常；机主记得联网前的启动里四指可以用。保护套每次上报最多带三根手指的位置（21 字节），第 7、8、9 次启动里没有一次声称超过三指，驱动从第 7 次起没有改过。所以之前那几次很可能是四指只报了三指，被 macOS 当成三指手势；四指按下时保护套实际发来什么还没有看过。之后的镜像会在三指以上时记录原始上报。
- “音乐”和“TV”卡住，很可能是在等 `fairplayd`：它每 10 秒启动一次，停在自己的断言（`FairPlayCryptoUtilities.cpp:233`）后退出。
- `MTLAssetUpgraderD`（装新应用后为它预编译着色器的后台程序）不认识这个显卡，中止两次；应用本身不受影响。Safari 的 `CacheDeleteExtension` 中止一次。
- 联网后时钟自动校准，此后报告上的日期可用。

## 第 10 次：2026-12-26 16:45（+08），开着盖子能睡下，电源键能唤醒，“照片”能打开

| 项目 | 值 |
| --- | --- |
| 源码 | `a75093d`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a platform-sleep-wake-after=300` |
| 启动镜像 SHA-256 | `770740f0e9278eae11fc6bb4d8d7b61eb31c4080dd5654cb82d758d04fe92597` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面在 63 秒出现，Wi-Fi 在 48.8 秒就绪，没有内核停止。
- 开着盖子用电源键睡眠：188.3 秒开始，处理器睡了 41.3 秒，由电源键叫醒（INTID 513），约 0.2 秒后屏幕亮起。期间盖子引脚误触发一次，没有把它叫醒；关核失败 0 次。
- 睡眠途中取消（合盖 4 秒后打开一次，按电源键两次）：处理器都还没有睡下，屏幕都在约 0.2 秒内恢复，没有再出现第 9 次的长时间黑屏。
- “照片”能打开，正常退出，机主确认。
- 声音：新的音量曲线在用，机主把音量降到第 2、3 格；响度是否合适还没有答复。
- 唤醒后不要求密码：四次睡眠里系统一次都没有进入锁定状态；第 8、9 次启动的每一次睡眠都在 0.2 秒内锁定。原因在 `loginwindow` 的日志里：它靠“显示器将要睡眠”的回调锁屏，登录时向 `WindowServer` 登记一次。这一次登记失败，`SLSDisplayManagerRegisterPowerStateNotification` 返回 1002（连接无效），10 秒里试了 18 次都一样，之后不再重试；第 9 次启动第一次就成功。设置没有问题（`sysadminctl -screenLock status`：立即要求密码），用 Ctrl+Command+Q 手动锁屏正常。当时预计重新启动会恢复，第 11 次启动证明不会；原因见第 11 次。
- 四指滑动仍然没有反应。记录到 5 组三指以上的原始上报，每次上报最多三根手指，编号只有 0 到 2，计数不超过 3。其中一组能看出有第四根手指：编号 2 在 (1306, 1006) 抬起，8 毫秒后同一编号出现在 (876, 1766)。所以保护套同时只报三根手指，第四根要等前面的抬起才报出来。macOS 收到的是三指移动，而触控板设置里“三指轻扫”是关的、“四指轻扫”是开的（`TrackpadThreeFinger*SwipeGesture = 0`、`TrackpadFourFinger*SwipeGesture = 2`，12 月 26 日 16:42 改的），所以三指、四指都没有反应。改回“用三指轻扫”应当都能用，待机主确认。
- “关于本机”的芯片一栏（机主希望显示平板自己的芯片）：设备树没有芯片名，macOS 没有名字可显示。已加上 `product-soc-name = "Snapdragon 8+ Gen 1"`（做法取自 UniXNU-sheng `58f8ebb`），还没有在平板上运行。
- 掉电快（USB 接着 Mac，屏幕亮度最大）：USB 供 7.7 W（4.8 V、1.6 A），电池另外放电 6.6 至 7.4 W，整机约 14 W；电池现在的满电容量是 6437 mAh（设计 8600）。都是平板自己的电量计和充电芯片的读数。
  - 停掉网易云音乐后，电池放电从 6.6 W 降到 4.4 W，之后在 3.5 至 4.3 W 之间；它的图形进程此前占 60 % 至 100 % 的一个核。
  - 触控板设置页一直在播放手势演示视频，两个解码进程合计占约一个核：本机没有硬件解码，视频都由处理器解。
  - `WindowServer` 占约一个核，每秒送出 23 至 43 帧。
  - 显卡在 736 个样本里有 633 个停在最高的 900 MHz，实际只忙 35 % 至 57 %。调频每 16 毫秒看一次、只看这一段，一帧（约 8 毫秒）落在里面就算很忙；另外每次按键或移动指针都会让它在最高频率停 1.2 秒。已改为看最近三段、以忙三分之二为目标，输入时只保证 710 MHz（`GpuLevelPolicy.h`），还没有在平板上运行，省多少电没有测。

## 第 11 次：2026-12-26（芯片名称、显卡调频；不锁屏的原因）

| 项目 | 值 |
| --- | --- |
| 源码 | `345b7e9`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a platform-sleep-wake-after=300` |
| 启动镜像 SHA-256 | `cd217fb5de10ae9f883c4ad0dd9dca9090af0c7f1f97bafb6e7944182c32488b` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，Wi-Fi 在 47.8 秒就绪，没有内核停止。“关于本机”的芯片一栏显示 Snapdragon 8+ Gen 1。
- 显卡会降频了：静止时 439 MHz，轻负载时平均 440 至 740 MHz，换档被拒绝 0 次。触控板设置页播放演示视频时（每秒 57 帧，忙 57 %）仍停在 900 MHz：第一档能装下时，旧规则要等负载更低才下降。规则已改为“下一档装得下就下降”（`GpuLevelPolicy.h`），还没有在平板上运行。
- 掉电：USB 照样供 7.7 W，电池另外放电 0.2 至 0.5 W（放着网易云音乐）、约 0.3 W（静止），整机约 8 W；第 10 次为 11.6 至 14 W。两次打开的窗口不同，不是严格的前后对比。
- 不锁屏仍在，原因已查明。登录窗口（`loginwindow`）在登录时向 `WindowServer` 登记“显示器将要睡眠”的通知，每 0.5 秒试一次，满 10 秒就永远放弃。各次启动的日志：第 5 至 8 次第一次就成功；第 9 次试了 18 次，9.68 秒时才成功；第 10 次在 10.14 秒放弃，而连接到 16.1 秒才接通；第 11 次约 12 秒后才接通，期间 Wi-Fi 对时让时钟跳了两天多，它以为已经过了 152947 秒，试了 16 次后放弃。登录后的头两分钟处理器几乎占满，`WindowServer` 来不及应答。从第 9 次起为什么更慢没有查明。
- 对策：`board.toml` 的 `text_fixups` 改 `loginwindow` 的两条跳转指令，让它一直试到成功；还没有在平板上运行。
- 机主上次打开的“远程登录”在重启后又关了：启动时的服务策略每次都重写 launchd 的开关文件，把机主的选择一起盖掉。当时改为文件里策略的开关齐全时不再重写，第 12 次启动证明没有用；原因见第 12 次。
- 音量每次启动都回到最大（机主发现）：音量只存在声音插件的内存里，初值写死为最大；音频服务也没有替这个设备保存（`DeviceSettings.plist` 里 `ShengAudioDevice` 的 `controls` 是空的）。已改为插件自己用 `WriteToStorage` 保存、启动时读回，没有保存过时用一半音量（`scripts/check-audio-storage.py` 在 Mac 上核对过），还没有在平板上运行。

## 第 12 次：2026-12-26（睡眠后重新锁屏，菜单栏状态软件的数据）

| 项目 | 值 |
| --- | --- |
| 源码 | `fb7c162`，UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a platform-sleep-wake-after=300` |
| 启动镜像 SHA-256 | `c6e670f23755c4f1b3186d81a949d3dd1a00d0f4f4f238090d1db50b69009493` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内；另经 SSH 放入 `/Applications/ErhaiStatus.app` 和它的配置文件（机主同意） |

- 桌面在 61 秒出现，没有内核停止。
- 睡眠后重新锁屏了。`loginwindow` 的登记这次试了 32 次、到 16.67 秒才成功；按原来的 10 秒上限又会放弃。四次合盖和一次闲置熄屏都锁了屏，机主两次解锁成功。
- 睡眠：合盖四次，其中两次在处理器睡下之前就开了盖，另两次睡了 1.0 秒和 8.8 秒，由开盖叫醒；开着盖子闲置后自己睡下两次，各睡满 300 秒，由测试用的定时器叫醒，之后 Wi-Fi 能重新连上。关核失败 0 次。下一个镜像去掉了这个定时器。
- 状态服务 `LiuqinStatus` 的读数正常且随负载变化：三簇 300/650/787 MHz（最高 2016/2745/3187）、显卡 220 MHz（最高 900）、处理器 41 °C、显卡 38 °C。电池的 `PowerTelemetryData` 约每 3 秒更新，电量 5106 mAh（此前误报为 5）。
- 熄屏时整机 3.5 至 3.8 W，USB 供 7.7 W，其余约 4 W 充进电池。亮屏时没有重新测。
- 音量在启动后是一半，不再是最大。机主改过后存下了新值，第 13 次启动时保留了。
- “远程登录”仍被关掉，机主重新打开后读到了原因：launchd 重写开关文件时，把我们写的两条（`com.apple.watchdogd`、`com.apple.ReportMemoryException`）去掉了，所以下次启动认为策略不齐，又重写一遍。这两条在 macOS 27.3 上从来没有生效：第 4 至 12 次启动 `watchdogd` 都照常运行，第 5 至 12 次 `ReportMemoryException` 也是。已改为 macOS 上不再写这个文件（`BootWatchdogPolicy.c`），第 13 次启动证明有效。
- 锁屏界面亮着时显卡停在 900 MHz，忙 87 % 至 95 %；桌面静止时约 460 MHz，忙 1 %。原因后来从系统日志里查到：用的是“Macintosh”动态壁纸，一锁屏 `WallpaperMacintoshExtension` 就恢复逐帧绘制，解锁后几秒才停，锁屏期间每秒约 50 帧整屏重画；三段满载的起止都和它对得上。这是壁纸自己的行为，不是显卡驱动的问题，静态壁纸没有试过。

## 第 13 次：2026-12-26（远程登录和音量在重启后保留）

| 项目 | 值 |
| --- | --- |
| 源码 | `c2c7d96`（与 `fa38354` 只差这份记录），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a`（不再有 `platform-sleep-wake-after`） |
| 启动镜像 SHA-256 | `408ebfbb8641815298df34210f9de9a73e9880a6effebfcea33d00b41dcc78d4` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，没有内核停止。
- 远程登录：重启后没有人动过设置，启动约 48 秒时已经能用 SSH 登录，`com.openssh.sshd` 仍是 enabled。
- 音量：重启前机主调到 25 %，重启后还是 25 %。
- `loginwindow` 的登记这次第一次就成功。
- Apple 账号登录不上：`akd` 登记设备时服务器先回 503，后来登记成功，密码验证仍被拒，最后一次的错误码是 -36607。系统没有序列号；硬件 UUID 由公开默认的芯片编号 `00000001` 算出，和别的默认镜像一样。镜像 `b58601a3`（源码 `2c511cb`）给这台平板用自己的随机编号并补上序列号，还没有启动过，也不能肯定这就是全部原因。
- 蓝牙固件能加载，但系统里显示为关闭，没有试过打开和配对。

## 第 14 次：2026-12-26（新的 Wi-Fi 协议栈、屏幕键盘；两样都没有用起来，原因已查到）

| 项目 | 值 |
| --- | --- |
| 源码 | `e871890`（分支 `wifi-full-stack`），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a` |
| 启动镜像 SHA-256 | `936c2c6c4450ef78839035874651c4c611ed147b2cb73403786d46aedc4c9901` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，没有内核停止。Wi-Fi 固件、中断和 `wpa_supplicant` 都起来了，45.2 秒就绪，能扫描到网络。
- 加入网络每次都不成：macOS 等 10 秒就放弃，而认证从来没有开始过。协议栈每次加入前都会重开网卡；ath11k 此时要把信道表交给固件，并先等固件做完一次“国家码扫描”，最多等 20 秒。那次扫描要等第一次普通扫描才会开始，而普通扫描排在同一个线程后面，所以每次都等满 20 秒（72.4 至 92.4 秒、112.9 至 133.0 秒）。UniXNU/Ath12kWifi 在 ath12k 上关掉了这个扫描，移植到 ath11k 时漏了。已同样关掉，国家码改从扫描到的网络里取；每个信道停留的时间也缩短（此前扫一遍全部信道要 17 至 20 秒），日志会写出每次扫描的用时。还没有在平板上运行。
- 睡眠时 Wi-Fi 改为先关无线电、醒来再开：第 13 次启动里，连着网络睡下时芯片固件停止工作（`MHI_CB_EE_RDDM`），醒来后 Wi-Fi 没有恢复。还没有在平板上运行。
- 取下键盘盖后屏幕键盘没有出现（机主）。驱动报告了“盖已取下”，我们的后台程序运行了，系统的键盘程序（`Assistive Control`）也启动了，但没有显示面板。它从 `com.apple.universalaccess` 读“是否打开”和“哪种面板”；Apple 自己会写这个设置的程序都带 `com.apple.private.security.storage.universalaccess` 权限，我们的没有，写入多半被拒。已补上，并让它在日志里写明设置是否存下。还没有在平板上运行。

## 第 15 次：2026-12-26（新的 Wi-Fi 协议栈能联网）

| 项目 | 值 |
| --- | --- |
| 源码 | `c200352`（分支 `wifi-full-stack`），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a` |
| 启动镜像 SHA-256 | `4ca073e539a2a3cfb9a9548302e3f2c9ec85f248a7b6ce3c1207bc0e89b95e52` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，没有内核停止。Wi-Fi 在 47.6 秒就绪；扫 25 个信道用 2.0 秒。
- 自动加入原来的 WPA2 网络（5745 MHz）：57.46 秒发出请求，57.76 秒完成，随后拿到地址。认证、关联和密钥握手都由新的协议栈完成。连接速率 600 Mbps（MCS 11，单流 80 MHz）；从平板 ping 路由器 20 次，无丢包，平均 2.1 毫秒。经 SSH 只读登录正常。
- 国家码在 134 秒从周围的网络取到 CN，信道从 98 个变为 24 个（2.4 GHz 11 个，5 GHz 13 个，没有 6 GHz），连接没有断。
- 屏幕键盘：设置已经在文件里（`virtualKeyboardOnOff = 1`、`AssistiveControlType = 2`），系统的键盘程序在运行。机主要的是平时隐藏、点输入框才从底部升起的键盘，所以桌面上改用一加项目 0.16.0 的触屏键盘（`userland/osk/TouchKeyboard.m`），锁屏和登录窗口仍用系统的。
- 睡眠后重连正常：193.3 秒按睡眠，无线电 90 毫秒内关闭；睡了约 66 秒，259.2 秒由电源键唤醒，无线电打开，260.8 秒已重新加入网络，芯片没有停止工作。之后合着睡了约 404 秒（888 至 1292 秒），唤醒后 1.4 秒重新加入网络。
- WPA3 还没有试。

## 第 16 次：2026-12-26 21:05（+08）（弹出式触屏键盘；没有出现，原因已查到）

| 项目 | 值 |
| --- | --- |
| 源码 | `e1e8ffe`（分支 `wifi-full-stack`），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a` |
| 启动镜像 SHA-256 | `c7c419c80d103a3bf44a4d9c7f11c7cc4d9b274069cf58f52dfa83f08cddbf55` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，没有内核停止；Wi-Fi 在 69.7 秒自动加入原来的网络。
- 上次重启前平板唤醒后没有解锁，macOS 自动登录后直接回到锁屏，所以开机就是锁屏，显示系统的黑色键盘（锁屏上不运行输入法，按设计如此）。机主用它输密码解锁成功。
- 解锁后机主看到的仍是黑色键盘。解锁通知在 0.6 秒内到达，触屏键盘程序也启动了，但创建虚拟 HID 键盘被拒（`IOServiceOpen` 返回 `0xe00002e2`），程序随即退出，守护程序改开系统键盘。拒绝来自沙盒：`sandboxd` 向 `tccd` 查询 `kTCCServicePostEvent`，回答是需要弹窗征得同意，而这一步不弹窗。
- 对策：在程序签名里声明 `com.apple.private.tcc.allow` = `kTCCServicePostEvent`，系统自己的屏幕键盘也是凭这项权限（日志里两次记录）。同一次启动里，`sandboxd` 的另外 4 次查询因签名声明获批。带这项改动的镜像 `boot-touchkb2-usblog.img`（SHA-256 `c16dc2d9…`）已构建并通过检查，与本次的镜像只差触屏键盘，还没有在平板上启动。
- USB 日志口插拔后不会恢复：21:22:56 平板断开外接电源，21:23:24 恢复；Mac 在 21:23:32 报告“persistent enumeration failures”，串口没有再出现，macOS 本身照常运行（Wi-Fi 能通）。经 USB 发的 `fastboot` 命令因此送不到。以前没有在运行中拔插过这根线，原因未查。

## 第 17 次：2026-12-26 21:29（+08）（触屏键盘能运行）

| 项目 | 值 |
| --- | --- |
| 源码 | `2df4447`（分支 `wifi-full-stack`），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a` |
| 启动镜像 SHA-256 | `c16dc2d9642a4d371b1418f59378a9774b255eeae3b2adc634c6664028c6be7d` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- USB 日志口在上次运行中断开，机主关机后手动进入 fastboot 再启动。这次自动登录后没有锁屏，没有内核停止；Wi-Fi 在 70.4 秒自动加入原来的网络。
- 触屏键盘 74.7 秒启动并留在运行：虚拟 HID 键盘创建成功（`IOHIDUserDevice`，由 `AppleUserHIDEventDriver` 接管），守护程序随后关掉了系统的黑色键盘。机主确认桌面上能弹出；打字和收起还没有回复。
- 锁屏时换成系统的黑色键盘、解锁后换回，日志里各有一次，和这个版本的设计一致。机主希望锁屏也用触屏键盘：下一个镜像里它在锁屏上方有自己的窗口，确认能显示后才关掉系统的键盘。

## 第 18 次：2026-12-26 21:55（+08）（锁屏也能用触屏键盘；查出发热原因）

| 项目 | 值 |
| --- | --- |
| 源码 | `d6e7b52`（分支 `wifi-full-stack`），UniXNU 核心 `733ec93` |
| 附加参数 | `usb=4 exec-log=1 build-tag=a` |
| 启动镜像 SHA-256 | `575cb487856067279d4fcbef250feef9bf31ae89e6093c938bcd2efa68814b70` |
| 写入 | 没有用 fastboot 写分区；macOS 照常写自己的数据卷和启动日志，都在 `userdata` 内 |

- 桌面正常，没有内核停止。锁屏上出现触屏键盘，机主用它输密码解了锁。机主指出两个问题：键盘在屏幕最上面，锁屏上收不回去。
- 机主反映处理器部分很烫。放音乐时处理器 94–96 °C、显卡 82–86 °C，4–6 号核心一直在最高的 2745 MHz：没有任何东西按温度降频。整机约 10–11 W，Mac 的接口只给约 7.7 W，所以插着线也在掉电（约 0.8–1 A），电池 43.5 °C，而 macOS 显示“正在充电”。
- 一整个核心被网易云音乐用掉：它的浏览器内核（CEF 116）用处理器合成动画，97 % 的时间在 Chromium 自己的代码里，它的显卡线程空闲。为什么不用显卡还没有查实。
- `com.apple.prngseedd` 不停重启（31 分钟 95 次）：它要用安全隔区，这台平板没有。`powerd` 找不到电池组，约每 4 秒写 8 行错误。

## 下一个镜像（还没有在平板上启动）

`boot-batch1-usblog.img`，源码 `332c8ef`，SHA-256 `83fb60e0446482e636b6c1cd7310c7209c2a97d81b2bb045fd59b81de5c59d31`，已构建并通过检查。和上一个镜像相比：锁屏键盘平时隐藏、可以收起、停在密码框上方；处理器按 85 °C、显卡按 80 °C 限频；电池如实报告，10 % 提醒、2 % 睡眠；低电量模式起作用；停用 `prngseedd`。之后按 [onepluspad-gap.md](onepluspad-gap.md) 分批移植。
