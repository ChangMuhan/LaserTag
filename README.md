# LaserTag 靶端 · TM4C123G

当前 CCS 工程使用 [枪靶联调协议](https://github.com/ChangMuhan/LaserTag/blob/changmuhan-work/docs/DUAL_END_INTEGRATION.md)。靶端通过 ESP-01S 建立热点和 TCP 服务，配套枪端使用 `changmuhan-work` 的枪端工程，联调版本为 `083a84a`。

## 接线

| 功能 | 靶板引脚 |
| --- | --- |
| ESP TX → MCU RX | PC6 / UART3 RX |
| ESP RX ← MCU TX | PC7 / UART3 TX |
| 光敏 AO 1 / 2 / 3 | PB4 / PB5 / PD0 |
| 光敏 AO 4 / 5 / 6 | PE1 / PE2 / PE3 |
| ST7735 SCK / MOSI | PA2 / PA5 |
| ST7735 CS / DC / RESET | PB1 / PB2 / PB3 |
| DFPlayer RX ← MCU TX | PD7 / UART2 TX |
| DFPlayer TX → MCU RX | PD6 / UART2 RX |
| 命中指示灯 | 板载 PF2 |
| 外接重开按键 | PF4 和 GND，使用常开按键 |

ESP-01S 使用 3.3 V 供电和串口电平，与靶板共地，并运行支持 SoftAP 和 TCP AT 指令的固件。通信配置见 `wifi_config.h`，默认热点为 `LaserTag_AP`，演示密码 `12345678`，服务地址为 `192.168.4.1:8080`，ESP 串口为 115200、8N1。两端配置应一致。

## 编译与联调

1. 在 CCS 中对当前靶端工程 Clean / Build，然后烧录靶板。使用上游同期的枪端固件烧录另一块板。
2. 首次刷入新版或靶板单独断电后，请让两端都重新启动。每局 60 秒、20 发，分数持续累加，倒计时结束或弹量用完后结算。游戏中或结算后，可以按 PF4 外接键重开，沿用已有的枪靶连接。板载 `RESET` 会重启靶板并等待枪端重新连接。枪端确认新局后恢复 20 发，靶端从 0 分、60 秒开始。COM7 上的 `[MCU] RESET ACK - ROUND START` 表示靶端已收到确认。
3. 靶端每毫秒采样六路光敏输入，低于 650 连续采样 5 次判亮，释放过滤约 250 ms。靶端可以把开窗前最多 80 ms 内的新触发与本发的发射确认配对。每路模块的 VCC 接 3.3 V，GND 接靶板地，AO 接上表对应引脚。六路均接好再进行命中测试，避免悬空输入误触发。任一路检测到新命中可为当前一发计分，每发最多计一次。
4. 联调检查命中、未命中、持续照射、最后一发、倒计时结束和断线。枪端上游代码的光输出仍取决于实物驱动是否已接入。

进入游戏后，靶屏显示倒计时、当前分数和命中图标。游戏结束时显示最终分数。

靶端的 `CONFIG → RESET` 握手同步开局和弹量。每发通过 `ARM → READY → SHOT → RESULT` 关联光敏事件与射击编号。结束后靶端用 `STOP` 同步游戏结束。

调试时，通过 LaunchPad 的 USB 虚拟串口（当前电脑为 COM7）以 115200、8N1 打开终端。靶板会在 UART0 输出带 `[ESP]` 前缀的 UART3 AT 文本回复，例如 `OK`、`0,CONNECT`、`ERROR`。ESP 仍接 PC6 / PC7。
