# 菜单栏状态软件

[ErhaiStatus](https://github.com/yzddmr6/ErhaiStatus)（作者 yzddmr6，BSD-2-Clause-Patent）在菜单栏显示 CPU、内存、网速和功耗，点开是详细面板。这里不带它的源码，只有让它认识小米平板 6 Pro 的部分：

- `profile.json5`：设备配置，说明各项读数从哪个驱动读。
- `battery-class.patch`：改一行，按所有电池服务共有的类 `IOPMPowerSource` 找电池；平板的电池服务不叫 `AppleSmartBattery`。
- `power-draw.patch`：菜单栏和电源卡不用展开就写明“功耗”（整机用电）；插着电源时另外写明“输入”（充电器送进来的）。原来插电时只显示输入。用电池时菜单栏也默认显示功耗。

平板侧的读数由 `package/LiuqinStatus.cpp`（各簇和显卡频率、温度、过热时的限频、重启到 Fastboot）和 `package/ShengBattery.cpp`（`PowerTelemetryData`：输入、电芯、整机功率）发布。没有人看面板时它们不产生任何工作。

在 Mac 上构建（取固定提交，打补丁，跑它自己的测试）：

```sh
scripts/build-status-app.sh <输出目录>
```

装到平板上：`ErhaiStatus.app` 放进“应用程序”，`profile.json5` 放到 `~/Library/Application Support/ErhaiStatus/`。
