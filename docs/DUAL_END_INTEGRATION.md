# 双端通信与游戏管理

适用于 panjiaying-work 的枪工程（仓库根目录）与靶工程（target_B）。硬件接线和 CCS 导入见 [README](../README.md)。靶端是游戏状态的权威来源，C 的显示和按钮逻辑也在靶板上运行。

## 帧格式

TCP 是字节流，不能假定一次串口接收就是一帧。AT 层按 `+IPD` 长度读取二进制载荷，应用层再按以下帧头分帧：

`AA | type:u8 | payload_length:u8 | checksum:u8 | payload`

所有多字节字段为小端；checksum 为除校验字段外所有字节累加后按位取反的低 8 位。总长不超过 64 字节。应用状态机仅接受匹配长度、校验和及当前局号/射击编号的消息。

| type | 名称 | 负载（按顺序） | 方向 |
|---:|---|---|---|
| 0 | ARM | session:u16, shot:u16 | 枪→靶，请求打开命中窗口 |
| 1 | READY | session:u16, shot:u16 | 靶→枪，允许执行一次射击 |
| 2 | RESULT | session:u16, shot:u16, hit:u8, score:u16 | 靶→枪，结算 |
| 3 | RESET | session:u16 | 靶→枪，应用新局参数并重置 |
| 4 | STATE | session:u16, score:u16, ammo:u8, conn_status:u8 | 历史保留，本版不依赖 |
| 5 | HEARTBEAT | timestamp:u32 | 双向，不要求两端时钟同步 |
| 6 | ACK | ack_type:u8, ack_id:u16 | 确认；RESULT 用 shot，其他用 session |
| 7 | STOP | session:u16, reason:u8 | 靶→枪，结束游戏 |
| 8 | CONFIG | session:u16, ammo:u8, seconds:u16 | 靶→枪，新局参数 |
| 9 | SHOT | session:u16, shot:u16 | 枪→靶，已执行射击分支 |

ACK 本身没有 session 字段，因此只用于一条有序 TCP 连接、单个在途射击；不要扩展为多枪并发或跨连接缓存 ACK。枪端保存子弹参数，倒计时由靶端执行。SHOT 代表程序执行射击分支，不是对真实激光输出的硬件测量。

## 开局与射击

1. 枪靶连接后自动开首局。按靶端 PD1 重置并开始新局，使用固定的 60 秒、10 发参数：CONFIG → ACK(CONFIG) → RESET → ACK(RESET)。完成后开始倒计时。
2. 扳机：ARM → 靶端准备光敏窗口 → READY → 枪执行扣弹/音效/震动/实际激光接口 → SHOT。
3. 靶端每个 SHOT 只增加一次射击次数、减少一次余弹。窗口内若有光敏事件则 RESULT(hit=1)，没有则 RESULT(hit=0)。光敏事件先于 SHOT 到达时暂存，收到 SHOT 后才计分。
4. 枪收到 RESULT 后 ACK，可接受下一发。若达到目标或弹尽，靶端先可靠交付最后一发 RESULT，再发送 STOP。
5. 枪收到 STOP 后停止接受扳机，ACK(STOP)。靶端显示最终分数；按重置键开始下一局并统一重置双方。

默认目标为 6 次命中。命中率 = 命中次数 / 已收到的有效 SHOT 数；尚未结算的一发会暂时进入分母。相同局号和 shot 的重复帧不重复扣弹、不重复计分。

## 超时与恢复

| 项目 | 当前处理 |
|---|---|
| CONFIG、RESET | 500 ms 重发，整个开局握手 10 s 超时 |
| ARM | 1 s 重发，最多发送 3 次；之后枪端停局 |
| 命中窗口 | READY 接受发送后 1500 ms；无 SHOT 视为通信异常，有 SHOT 无光敏视为未命中 |
| SHOT | 等待 RESULT 时每 300 ms 重发 |
| RESULT、STOP | 500 ms 重发直至 ACK；新局清除上一局待发状态 |
| 枪等待 RESULT | 3 s 超时停局 |
| 心跳 | 双向约 1 s；运行中 5 s 未收到有效对端消息停局 |
| AT 初始化失败 | 2 s 后重新尝试；加入 AP 命令最多等待 20 s，其余命令 5 s |

READY 重试不会延长命中窗口；窗口内未确认 SHOT 时宁可停局，也不生成虚假的射击次数。STOP 原因：1 达标、2 弹尽、3 时间到、4 通信异常。时间到时取消尚未结算的命中窗口，不再接受迟到的命中。

当前实现只支持一枪一靶和一次在途射击；强光误触发、实际脉冲时长、屏幕刷新造成的处理延迟必须实测调参。短暂断线也结束当前局，重连后不会自动续局。局号为 RAM 中 16 位递增值，靶板单独重启存在局号冲突，须两板一起重启；尚未实现持久化启动标识。

## 代码位置

- `gun_A/wifi/gun_net.c`：枪端握手、射击许可、SHOT 和 ACK。
- `target_B/target_net.c`：开局配置、计时、命中窗口、计分、结束条件。
- `gun_A/wifi/wifi_link.c`：双方共用 AT/TCP 字节流状态机。
- `gun_A/wifi/wifi_io_tm4c.c`：条件编译选择枪 UART1 或靶 UART3。
- `target_B/wifi_transport.c`、`wifi_io.c`、`protocol_shared.c`：靶工程复用公共实现的构建入口，不要再手动把同一 .c 加进靶工程重复编译。
- `target_B/main.c`、`controls.c`：靶屏幕、按钮、非阻塞反馈；光敏检测保留原同学实现。

电脑测试由 `tests/run_tests.py` 执行，不验证真实引脚、AT 固件版本、CCS 工程链接或物理光路。Windows 硬件验收请执行 README 清单。
