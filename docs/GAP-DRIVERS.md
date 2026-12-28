# 缺口驱动补齐计划（手写笔 / USB-C host / 自动旋转 / 外接显示 / 摄像头）

状态：**计划，尚无代码与真机证据**。每项落地后按 `AGENTS.md` 更新 `porting.toml` 与 `reports/ram-starts.md`。
全局约束：保持 `gpu_backend = "m2v"`、`LIUQIN_VENDOR_HW = 0`、16 KiB 页默认；不启用 DTS 里 disabled 的 GPU/GMU/GPU SMMU 节点；不改 `touch-fw = 0`；不在仓库里提交构建产物或真实 `unique_chip_id`。

## 现状盘点（源码依据）

| 缺口 | 仓库里已有 | 缺什么 |
| --- | --- | --- |
| 手写笔 | `drivers/ShengNovatekTouch/NvtProtocol.h:125` 定义 `NVT_DATA_TYPE_AUX 0x1d`；`drivers/ShengNovatekTouch/README.md`：“The caller routes stylus packets (0x1d) separately”；`package/TouchProbe.cpp` 只上报手指 | 0x1d 帧解析、压感/倾斜/按键/笔尖映射、作为 HID 数位板设备上报、与触屏坐标对齐 |
| USB-C 外设 | **实现已经在树里**：`drivers/QcomDwc3/QcomDwc3.cpp`（802 行）含 `QcomDwc3Xhci : AppleUSBXHCI`（host 模式）、UCSI 角色/伙伴检测（`cableChanged()`，DFP→device，UFP→host）、`QcomDwc3Nub::route()`、VBUS override、retimer/QMP 诊断槽；启动参数 `usb-host=<秒>`（789 行，强制先起 host，用于空口把控制器拉起来）与 `usb-back=<秒>`（549 行，到点回到按线缆判断）；`usb=4` 的 `native_usb_stats[44..50]` 记录 `role applied/wanted/core`、`role changes`、`xHCI load/start`、`USBCMD`、`USBSTS`、`PORTSC` | 不需要新写驱动；缺的是**真机验证**：带参数起一次镜像，确认 `QcomDwc3Xhci` 真的 attach/start、`AppleUSBXHCI` 的端口能出设备（键鼠 → `IOUSBHostHIDDevice`，U 盘 → 存储栈），再看 VBUS 5 V 供电与限流；README 仍标 ❌ 是保守说法 |
| 自动旋转 / 自动亮度 | `package/ShengSensorsVfs.h`、`package/ShengSensorsRegistryData.h`（仅头文件，仅互相引用）；`package/QcomQshAls.h`（未被引用）；`package/AdspProbe.cpp`、`QcomQrtr.h`、`QcomFastrpc*`、`ShengAdsp.h`（ADSP 加载与通信通路已有） | SLPI/ADSP 传感器客户端（QMI/SSC 或 QSH）、加速度计与光线传感器数据通路、macOS 侧能消费的 HID 传感器事件、SLPI 固件版本匹配策略（公开镜像默认禁用 SLPI） |
| 外接显示器（DP Alt-Mode） | 仅 `package/ShengDp.h`、`ShengDpCore.h`、`ShengQmpDpTables.h`、`ShengDpuObservation.h`（6S Pro/sheng 接口，**没有任何实现被编译或引用**） | SM8475 的 DP 控制器驱动：QMP PLL/PHY、AUX/DPCD/EDID、link training、HPD、PD 协商进 alt-mode、DPU 第二扫描通路、macOS 外接显示器接入 |
| 摄像头 | `package/ShengUvcProto.h`（sheng 的 UVC 1.1 Bulk-IN 描述符模板，**未被引用**） | CSI-2 接收（IMX596 前摄 / S5KJN1 后摄）、Spectra ISP / ADSP 相机通路、macOS 相机服务接入；可分两步：先离线 RAW 采集 + 软件 ISP 出图，再谈系统相机 |

其余 README 缺口（不在这五项内，可作后续批次）：夜览 / 120 Hz / 多档缩放、快充 PD/PPS 与充电泵、硬件视频编解码、扬声器保护、键盘盖 Caps LED / 媒体键 / 四指手势、低电量模式验证、深度睡眠与待机功耗、麦克风录音确认、登录页屏幕键盘、macOS 27.3 正式版、Apple 账户登录。

## 波次与依赖

### W1 手写笔（最自包含，先做）

1. **抓帧**：在 `package/TouchProbe.cpp` 加诊断开关（例如内核参数 `touch=...` 或已有诊断变量），把 `0x1d` 帧原始字节 dump 到 `BootLog` / USB 日志；在平板上用笔靠近屏幕、落笔、压感变化、倾斜、按侧键各录一段。
2. **解析**：依据实抓字节与 `drivers/ShengNovatekTouch/NvtProtocol.*` 里的 NVT 帧结构，实现 `NvtStylus.c/h`：解出 x/y（面板原始坐标）、pressure、tilt、pen ID / in-range / 按键 / 橡皮擦。
3. **上报**：在 `package/TouchProbe.cpp` 新建第二个 `IOHIDDevice`（Digitizer / Tablet Pen：Absolute X/Y、Tip Pressure、X/Y Tilt、Barrel Switch、Invert、In Range），复用触屏的坐标旋转与缩放（`1800×2880` 面板横用，注意 `dpu-scanout=0`、`fb-gpu=1` 下的坐标变换）与去抖。
4. **磁吸充电**：笔的磁吸充电通常由硬件自动完成；是否需要在 `package/ShengBattery.cpp` / `ThermalProbe` 暴露笔充电状态，待抓 I2C/PMIC 数据再定，不先写。
5. **验证**：macOS 系统设置里出现“数位板/手写笔”输入设备；用系统“备忘录”或“预览”验证落笔、压感线宽、倾斜、侧键。真机无笔时至少用抓帧日志确认解析正确。
6. **工作量**：2–3 周（依赖抓帧样本与真机）。

### W2 USB-C host 模式（键鼠 / U 盘 / 扩展坞）

实现已在 `drivers/QcomDwc3/QcomDwc3.cpp`，本项是验证 + 修缺口：

1. **带参数起一次镜像**：`usb-host=60 usb=4`（先强制 host 60 秒，观察 `QcomDwc3Xhci` 能否 attach/start；`usb-back=N` 可回到按线缆判断）。看 `native_usb_stats[44]`（role applied | wanted<<8 | core<<16）、`[45]`（role changes）、`[46]`（xHCI load<<16 | start）、`[47..50]`（USBCMD/USBSTS/PORTSC）。
2. **外围设备验证**：Type-C OTG 转接 + USB 键鼠 → macOS 是否出现 `IOUSBHostHIDDevice`；U 盘（FAT/exFAT）→ 存储栈是否挂载；`ioreg -p IOUSB` 看枚举。
3. **按日志修缺口**：若 xHCI 没 start，查寄存器窗口/SMMU/中断/供电（`XHCI_DESIRED_POWER` 已返回 3）；若设备枚举后掉线，查 VBUS 5 V 供电与限流；若 UCSI 把 host 识别成 device，看 `gUcsi.partner`/`kUcsiPartner*` 判定。
4. **回归**：USB 日志串口（`QcomXnuUsbDebug`）、安装程序、fastboot 不受影响。
5. **工作量**：验证 1–3 天；缺口修复视日志 1–3 周。

### W3 传感器 → 自动旋转 + 自动亮度（SLPI）

1. **打通数据源**：在 ADSP/SLPI 侧建立传感器客户端（QMI/SSC，或走 `QcomQshAls.h` 对应的 QSH/ALS 通路）；先只读加速度计与光线传感器；处理 SLPI 固件与底包匹配（公开镜像当前默认禁用 SLPI，需按底包验证后再开）。
2. **自动亮度**：把 ALS 读数发到 `package/AppleARMBacklight.cpp` / `BacklightProbe.cpp` 的背光控制，先实现内核内闭环（用户态可调开关），再谈 macOS 原生亮度联动。
3. **自动旋转**：加速度计数据必须以 macOS 认识的形式进入系统（参考 onepluspad-2pro 的 ADSP 传感器做法；本平台是 16 KiB 页 + 私有 HID/传感器服务，需要先在真机上看系统是否已有可用的 Accelerometer HID 服务）；同时开 `porting.toml` 里当前被禁用的相关项前要先确认不会与 `SLPI` 崩溃问题冲突。
4. **验证**：平板上开“自动旋转”，横竖持握切换；手遮光线传感器看背光变化。
5. **工作量**：3–6 周，风险：SLPI 固件版本与现有启动链失配可能导致启动崩溃（Fedora 项目记录过此问题）。

### W4 外接显示器（DP Alt-Mode）

1. **依赖**：先有 W2 的 Type-C/PD 通路（至少 HPD/alt-mode 协商）。
2. **DP 控制器**：按 `ShengDp.h` 的 Phase 1/2/3 接口与 Linux `msm/dp`（SM8475）实现 QMP PLL/PHY、AUX 通道、DPCD/EDID、link training、HPD；先用 TPG 测试图案（不依赖 macOS 显示栈）。
3. **接入显示**：在 `patches/gopframebuffer/` 的显示输出方案里做第二个扫描通路（当前主屏是 GPU 转 90°，外接屏是独立 MIPI-DSI→DP 或 DPU INTF）；让 macOS 识别为第二显示器，设置镜像/扩展。
4. **验证**：DP 转 HDMI/Type-C 显示器点亮，拔插恢复内屏。
5. **工作量**：6–12 周+；连 onepluspad-2pro 也没有视频输出，可参考但无可直接移植的 macOS 端实现。

### W5 摄像头（前后摄）

分两阶段，避免一开始就撞 macOS 私有相机栈：

- **阶段 A（离线采集）**：按 Linux 侧 S5KJN1（后摄 50 MP）/ IMX596（前摄）的 CSI-2 初始化序列，在 XNU 侧抓 RAW Bayer 帧落盘（经 USB 日志或写入用户卷），配软件 ISP 出 DNG/JPEG，验证传感器上电、时钟、MIPI 接收。
- **阶段 B（系统相机）**：把采集接入 macOS 相机服务（AVFoundation 只认 Apple 私有的 AppleCamIn/相机 kext 协议）；需要逆向导协议或用 UVC 类设备伪装（`ShengUvcProto.h` 只有协议模板，未接入），成本最高、不保证成功。
- **工作量**：A 3–6 周，B 数月且不确定。

## 每项的构建与上机流程

1. 改代码 → 本地提交 → 推到 fork 分支；更新 `porting.toml` 的 `findings`/`limits`（没有真机证据前不写 `device-verified`）。
2. 构建二选一：
   - GitHub Actions `macos-lab.yml`（`page_size=16k`、`export_boot=true`、`root_storage=false`；`boot.img` artifact 仅在 private 仓库可见）；
   - 租用的 Apple 芯片 Mac：`scripts/build-mac.sh tools` → `sources` → `driver`（只验证驱动编译）或完整 `images` → `system` → `pack` → `boot`（需约 120 GB 与 Mac 管理员密码）。
3. 真机：每次启动前单独征得同意，首次一律 `fastboot boot boot.img`（不写分区）；带 `usb=4` 等日志参数抓 `BootLog`。
4. 通过后写 `reports/ram-starts.md`（启动序号、命令、sha256、现象）与 `porting.toml` 证据；回归触摸、键盘盖、睡眠、GPU、Wi‑Fi 不低于现状。

## 执行顺序（建议）

1. **W1 手写笔**（自包含，先加抓帧诊断）
2. **W2 USB-C host**（现有代码最多，先键鼠后 U 盘）
3. **W3 传感器 + 自动旋转/亮度**
4. 小项并行：键盘盖媒体键/Caps LED、扬声器软件限幅、麦克风录音验证
5. **W4 外接显示**
6. **W5 摄像头**（先阶段 A）
