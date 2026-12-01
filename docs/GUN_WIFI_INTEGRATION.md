# 枪端 Wi-Fi 接入与测试

本版本从 changmuhan-work 的 3c266b7a4e99308561589e0f8f1598b7505d0a6d 引入枪端代码，在 panjiaying-work 上增加 ESP-01S TCP 客户端。保留本分支 common 与历史文档；本文件优先于旧接线说明。未修改同学的分支。

## 实现范围

- 非阻塞 AT 初始化、加入 AP、建立 TCP、CIPSEND 提示符和 SEND OK 验证、断线两秒后重试。
- 按 +IPD 字节长度收取二进制，支持 NUL、换行、拆包与粘包。
- UART RX 中断只写 1024 字节环形缓冲，主循环处理业务。
- 新局 RESET 确认；ARM/READY/RESULT 单笔射击；重复 READY 不重复开火。
- READY 每 1 秒重试，最多发 3 次；RESULT 等待 3 秒；5 秒无有效业务/心跳停止枪端。所有超时均不补射。
- STOP 立即禁止后续射击；Wi-Fi 状态显示在原枪屏底部。

**实机验证尚未完成。** 合并后已在 Windows CCS 中完成 Debug 和 Release 编译、链接，但尚未烧录测试。编译通过不等于 UART、供电、Wi-Fi 固件及光学时序已经通过实测。

枪端源代码原本只在射击时扣弹、播放音效和震动，没有可确认的激光 GPIO 开关逻辑。本次没有猜测激光引脚。A 同学应将真实激光驱动放在 `GunNet_TakeFire() && Ammo_Fire()` 分支中，避免扳机直接绕过通信许可。

## 接线

| 开发板 | ESP-01S |
|---|---|
| PB0 / UART1 RX | TX |
| PB1 / UART1 TX | RX |
| GND | GND |
| 独立稳定 3.3V | VCC |

不占 PD2；PD2 留给震动马达。DFPlayer 保持 PE5/UART5 TX。屏幕仍为 PA2/PA3/PA5/PA6/PA7。ESP 启动脚 EN、RST、GPIO0、GPIO2 由符合模块要求的转接底板配置，不接旧 board_pins.h 中的 PD2/PD3。ESP 不得接 5V VCC。独立稳压供电与板共地，不并联稳压输出。

串口 115200、8N1；用 `SysCtlClockGet()` 配置实际时钟，沿用枪端 50 MHz。新枪工程不编译旧 common/esp_at.c、timer.c、lcd.c，它们会冲突。旧 common/board_pins.h 的枪端定义不适用于此工程。

## 网络和靶端约定

修改 `gun_A/wifi/wifi_config.h` 中演示网络配置；不要提交私人 Wi-Fi 密码。默认靶端 AP `LaserTag_AP`、TCP server `192.168.4.1:8080`；枪端 STA/TCP client。靶端仍需实现本协议处理，只有硬件 AP 不足以开始游戏。

每帧：AA、type、payload length、checksum、payload。checksum 为其余全部字节累加后按位取反。多字节整数小端，与 common/protocol.h 一致。

| 类型 | 编号 | 负载 | 方向 |
|---|---|---|---|
| ARM | 0 | session:u16, shot:u16 | 枪→靶 |
| READY | 1 | session:u16, shot:u16 | 靶→枪 |
| RESULT | 2 | session:u16, shot:u16, hit:u8, score:u16 | 靶→枪 |
| RESET | 3 | session:u16 | 靶→枪 |
| HEARTBEAT | 5 | timestamp:u32 | 靶→枪，每秒一次 |
| ACK | 6 | original_type:u8, id:u16 | 枪→靶 |
| STOP（新增） | 7 | session:u16, reason:u8 | 靶→枪 |

ACK 的 id：RESET/STOP 是局号，RESULT 是射击编号。ACK 只确认消息处理，不代表物理命中。STATE 保留但本枪模块不据此更新弹量，避免陈旧快照覆盖本地扣弹。

1. TCP 建立后枪端锁定。靶发送非零新局号 RESET（单调递增且本次运行内不复用）；枪恢复 INITIAL_AMMO，回复 ACK。靶必须等 ACK 再开放游戏。
2. 重复同局 RESET 只 ACK，不再次补弹；掉线后也必须用新局号开始，不恢复旧局。
3. 按扳机先 ARM，靶端建立对应接收窗口后 READY。枪仅在匹配 READY 到达时触发一次原有射击动作。重发 ARM 保持相同编号；靶对重复 ARM 重发 READY/缓存结果，不重复开窗或计分。
4. 靶检测命中后 RESULT；未命中也必须 RESULT(hit=0)。窗口必须覆盖 Wi-Fi 延迟和实际激光时长，不能照搬旧 200ms 参数。枪端未拿到结果前不能再次射击。
5. 清靶、计时结束时靶发送 STOP，重发直到 ACK。同一连接内 STOP 不允许用旧 RESET 重新激活。
6. 枪端弹量 0 自动拒绝扳机。靶依据已完成的射击数量，在最后一发结果结算后结束并发送 STOP；不能在最后一发 ARM 到达时提前停止检测。
7. 联网模式禁用本地无限换弹；新局统一恢复弹量。当前 RESET 协议不携带难度弹量参数，因此本次保持原枪端 INITIAL_AMMO。可变弹量需要双方协商扩展协议后实现，不能假装已完成。

TCP 保障字节可靠传输，但业务仍需去重和超时。当前选择超时中止本局，避免不确定的射击被补发。若 ESP 在 CIPSEND 提示符后失去同步，普通 AT 重连可能不足，实机需复位/重新上电 ESP；本版本未接硬件复位线。

## Windows CCS

1. Git clone 后 checkout `changmuhan-work`；已有目录先保存个人修改，再 `git pull --ff-only`。
2. 用 CCS 导入根目录已有 `.project/.cproject/.ccsproject` 工程。沿用 A 的 TI ARM 20.2.7.LTS 工具链配置；按本机安装情况选择兼容版本。
3. 在工程 Build Variables 定义 `TIVAWARE_ROOT` 为本机 TivaWare 根目录，包含 inc、driverlib 文件夹。工程已移除 `D:/ti/...` 绝对路径。
4. 编译 Debug 或 Release：均使用 C99，保留 startup 和 linker cmd；只编译 gun_A、common/protocol.c 及启动代码。tests、third_party、旧公共硬件驱动已排除。
5. 不把本机编译器、完整 TivaWare、Debug/Release、.metadata、个人密码提交 Git。

## 电脑测试

在 Mac/Linux 仓库根目录运行：

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic -I. tests/test_gun_wifi.c gun_A/wifi/gun_net.c gun_A/wifi/wifi_link.c common/protocol.c -o /tmp/test_gun_wifi
/tmp/test_gun_wifi
```

电脑模拟靶端（Python 3，无第三方依赖）：

```sh
python tests/wifi_target_sim.py --session 1 --shots 4
```

模拟器是 TCP server，不会自动让电脑成为 ESP 热点。测试时将电脑和枪加入同一 2.4GHz 路由器，配置枪的 SSID/password 和电脑局域网 IPv4。Windows 防火墙允许该测试端口的局域网连接。模拟器固定在 READY 后 200ms 回模拟命中，不用于证明光敏检测正确。重连测试每次增加 --session。

## 必做实机验收

- 先单独检查 ESP AT/GMR、供电和 TX/RX，确认 AT 固件支持命令序列。
- 未联网扣扳机不扣弹；连接但未 RESET 仍不射击。
- 一次 READY 只扣一发；重复 READY 不重复音效或震动。
- READY 超时不扣弹；RESULT 超时禁射；拔掉 AP 后不能继续射击。
- 屏幕刷新、音效期间接收不溢出；如环形缓冲溢出，禁射并恢复连接。
- 完成 STOP 后枪禁射；按换弹不绕过；新 RESET 后恢复。
- 用真实靶替代模拟器，实测最后一发、清靶、倒计时结束和接收窗口。

AT 命令参考：https://docs.espressif.com/projects/esp-at/en/release-v2.1.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html
