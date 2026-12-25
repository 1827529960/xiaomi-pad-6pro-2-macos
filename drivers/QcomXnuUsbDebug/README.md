# QcomXnuUsbDebug（USB 部分）

来自 [FFT-infra/QcomXnuUsbDebug](https://github.com/FFT-infra/QcomXnuUsbDebug) `ab6e3635c4b915c248e04fc042ffaea28026b207` 的 `usb/` 与 `tests/test_dwc3.c`，内容未改动。

`Dwc3.c` 是轮询式 DWC3 设备端，提供一个 CDC ACM 串口，不用中断，也不初始化 PHY。它由 Asahi Linux 的 m1n1 改写而来，MIT 许可（`usb/LICENSE.m1n1`）；`Dwc3Regs.h` 保留 Texas Instruments 的声明。该组件的内核与 SoC 部分针对 SM8550 和 Darwin 22，这里没有使用：供电、时钟、PHY 和 SMMU 由 `drivers/QcomDwc3` 完成，串口上传输什么由 `package/UsbLogSession.h` 决定。

测试：`python3 scripts/check-usb-log.py`。
