# LaserTag：枪靶 Wi-Fi 联调版

枪端和靶端组成一套双板游戏。靶端同步了 `dengyingying-work` 的 `9726999`。

**枪、靶工程已在 Windows CCS 完成 Debug 和 Release 编译、链接、烧录与真实无线/光路验收。** 

## 当前功能

- 枪靶连通后自动开首局，靶端 PD1 用于重置并开始新局；屏幕显示倒计时、分数和命中图案。
- 枪端收到开局参数后装弹；按扳机先请求靶端准备，收到 READY 才执行一次射击反馈，再发送 SHOT。
- 靶端依据真实光敏事件判命中，不会把收到 SHOT 直接当作命中。按局号和射击编号去重，重传不会重复计分。
- 子弹耗尽、倒计时结束或通信异常时停止本局；按靶端重置键开始下一局。
- 保留枪端震动、枪声音效、弹量显示；靶端有 PF2 LED、六段轮换音效和命中图案。

当前靶端固定为 60 秒、20 发。

靶端使用6路光敏输入，任一路新命中均可计分。

## Wi-Fi：

```text
枪端 TM4C ─ UART1 ─ ESP-01S（STA / TCP Client）
                          │
                    LaserTag_AP
                          │
靶端 TM4C ─ UART3 ─ ESP-01S（SoftAP / TCP Server）
   ├─ ST7735 游戏显示
   ├─ 重置按钮
   └─ 光敏传感器 / LED / DFPlayer
```

配置在 `gun_A/wifi/wifi_config.h`，两端共同使用：

| 参数 | 默认值 |
|---|---|
| 热点名称 | `LaserTag_AP` |
| 演示密码 | `12345678` |
| 靶端 IP / TCP 端口 | `192.168.4.1:8080` |
| ESP AT 串口 | 115200，8N1 |

靶端自动创建热点并设定 AP IP，枪端自动连接，不依赖手机或互联网。

本次把 C 的游戏管理、通信和显示集成在靶板上，使用已有靶端屏幕。支持一枪一靶。

## 接线

两端分别使用一块 TM4C123GH6PM 和一块 ESP-01S。下表 RX/TX 均从 TM4C 角度命名，交叉连接。

| 模块 | 枪端 | 靶端 |
|---|---|---|
| ESP TX → MCU RX | PB0 / UART1 RX | PC6 / UART3 RX |
| MCU TX → ESP RX | PB1 / UART1 TX | PC7 / UART3 TX |
| 屏幕 SCK / MOSI | PA2 / PA5 | PA2 / PA5 |
| 屏幕 CS / DC / RESET | PA3 / PA6 / PA7 | PB1 / PB2 / PB3 |
| DFPlayer | PE5 / UART5 TX | PD6 RX、PD7 TX / UART2 |
| 扳机 | PD0，外部下拉，按下高电平 | — |
| 换弹键 | PD1，按下低电平；联网局中禁用手动补弹 | — |
| 震动驱动 | PD2，经外部驱动电路 | — |
| 光敏 AO 1 / 2 / 3 | — | PB4 / AIN10、PB5 / AIN11、PD0 / AIN7 |
| 命中 LED | — | PF2 |
| 重置键 | — | PD1 |
| 调试串口 | — | PA0 / PA1，UART0 |

靶端开始按钮接 PD1 和 GND，程序启用内部上拉与 25 ms 消抖。ESP 使用稳定 3.3 V 电源、3.3 V 串口和共地，EN/CH_PD、RST 保持高电平；正常启动 GPIO0、GPIO2 保持高电平，具体上拉以模块/转接板为准。不要把 ESP 电源或信号直接接 5 V。电机、扬声器不能直接由 GPIO 驱动。

靶端 Wi-Fi 特意使用 UART3：PB1 已被屏幕占用，PD6/PD7 已被 DFPlayer 占用。不要照旧版文档把靶端 ESP 接到 UART2。
