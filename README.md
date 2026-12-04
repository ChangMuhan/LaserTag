# LaserTag 靶端 · TM4C123G

当前 CCS 工程已接入 [panjiaying-work 的枪靶联调协议](https://github.com/ChangMuhan/LaserTag/blob/b77fb8043e2101b0beeb5918f8d24c0b0eb2a16a/docs/DUAL_END_INTEGRATION.md)。靶端通过 ESP-01S 建立热点和 TCP 服务，配套枪端使用该提交的枪端工程。

## 接线

| 功能 | 靶板引脚 |
| --- | --- |
| ESP TX → MCU RX | PC6 / UART3 RX |
| ESP RX ← MCU TX | PC7 / UART3 TX |
| 上一档 / 下一档 / 确认 | PC4 / PC5 / PE0 |
| 光敏 AO 1 / 2 / 3 | PB4 / PB5 / PD0 |
| ST7735 SCK / MOSI | PA2 / PA5 |
| ST7735 CS / DC / RESET | PB1 / PB2 / PB3 |
| DFPlayer RX ← MCU TX | PD7 / UART2 TX |
| DFPlayer TX → MCU RX | PD6 / UART2 RX |
| 命中指示灯 | 板载 PF2 |

三个按键分别接 GPIO 与 GND，开启内部上拉。ESP-01S 使用 3.3 V 供电和串口电平，与靶板共地，并运行支持 SoftAP 和 TCP AT 指令的固件。通信配置见 `wifi_config.h`，默认热点为 `LaserTag_AP`，演示密码 `12345678`，服务地址为 `192.168.4.1:8080`，ESP 串口为 115200、8N1。两端配置应一致。

## 编译与联调

1. 在 CCS 中对当前靶端工程 Clean / Build，然后烧录靶板。使用上游同期的枪端固件烧录另一块板。
2. 先给靶板上电，再给枪板上电。连接后在靶板选择 EASY / NORMAL / HARD，按确认开局。三档分别对应 60 / 45 / 30 秒与 20 / 12 / 8 发，命中 6 次达标。
3. 光敏仍使用当前工程的三路 ADC、低于 650 判亮及约 250 ms 释放过滤。任一路检测到新命中可为当前一发计分，每发最多计一次。让三路输入均接入有效传感器。
4. 联调检查命中、未命中、持续照射、最后一发、倒计时结束和断线。枪端上游代码的光输出仍取决于实物驱动是否已接入。

靶端的 `CONFIG → RESET` 握手同步开局和弹量。每发通过 `ARM → READY → SHOT → RESULT` 关联光敏事件与射击编号。结束后靶端用 `STOP` 同步游戏结束，连接恢复后可在靶端确认新局。
