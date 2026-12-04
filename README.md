# LaserTag：枪靶 Wi-Fi 联调版

本分支 `changmuhan-work` 将枪端与靶端适配为一套双板游戏。枪端参考 `changmuhan-work`（截至 `cceed5a`），靶端导入 `dengyingying-work` 的 `d815f2c`，保留光敏检测、ST7735 屏幕、命中图案和 DFPlayer 音效。

**枪、靶工程已在 Windows CCS 完成 Debug 和 Release 编译、链接，尚未完成烧录与真实无线/光路验收。** 枪端原代码没有明确的激光 GPIO 驱动，接入位置见下文；不能把编译通过等同于实物已经能打靶。

## 当前功能

- 靶端三个按钮选择难度、确认开局；屏幕显示难度、倒计时、余弹、分数、命中率和结束原因。
- 枪端收到开局参数后装弹；按扳机先请求靶端准备，收到 READY 才执行一次射击反馈，再发送 SHOT。
- 靶端依据真实光敏事件判命中，不会把收到 SHOT 直接当作命中。按局号和射击编号去重，重传不会重复计分。
- 达到命中目标、子弹耗尽、倒计时结束或通信异常时停止本局；下一局重新确认开始。
- 保留枪端震动、枪声音效、弹量显示；靶端命中变红、PF2 LED、六段轮换音效和图案。原 200 ms 命中反馈改为计时关闭，期间继续处理通信。

| 难度 | 时长 | 子弹 | 命中目标 |
|---|---:|---:|---:|
| EASY | 60 秒 | 20 | 6 |
| NORMAL | 45 秒 | 12 | 6 |
| HARD | 30 秒 | 8 | 6 |

**靶端同学当前硬件代码只有一路光敏输入。** 此版实现单感应点累计命中 6 次通关，不是六块独立靶灯依次熄灭。若改成多靶灭灯，需要提供各路传感器、LED 接线再扩展。目标次数在 `target_B/target_net.h` 的 `TARGET_HIT_GOAL` 修改，难度参数在 `target_B/target_net.c` 修改。

## Wi-Fi：不用 iPhone 热点

```text
枪端 TM4C ─ UART1 ─ ESP-01S（STA / TCP Client）
                          │
                    LaserTag_AP
                          │
靶端 TM4C ─ UART3 ─ ESP-01S（SoftAP / TCP Server）
   ├─ ST7735 游戏显示
   ├─ 三个按钮
   └─ 光敏传感器 / LED / DFPlayer
```

配置在 `gun_A/wifi/wifi_config.h`，两端共同使用：

| 参数 | 默认值 |
|---|---|
| 热点名称 | `LaserTag_AP` |
| 演示密码 | `12345678` |
| 靶端 IP / TCP 端口 | `192.168.4.1:8080` |
| ESP AT 串口 | 115200，8N1 |

靶端自动创建热点并设定 AP IP，枪端自动连接，不依赖手机或互联网。这里没有保存你的 iPhone 名称或密码。若以后改用 iPhone，需要同时修改两端为 STA，并处理靶端在手机网络中的地址，不能只替换 SSID。

本次把 C 的游戏管理、通信和显示集成在靶板上，使用已有靶端屏幕；不是第三块独立控制板。支持一枪一靶。ESP 必须运行兼容本代码命令的 AT 固件；裸 ESP 应用固件不能直接使用。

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
| 光敏 AO | — | PB4 / AIN10 |
| 命中 LED | — | PF2 |
| 上一难度 / 下一难度 / 确认 | — | PC4 / PC5 / PE0 |
| 调试串口 | — | PA0 / PA1，UART0 |

三个靶端按钮各接对应 GPIO 和 GND，程序启用内部上拉与 25 ms 消抖。ESP 使用稳定 3.3 V 电源、3.3 V 串口和共地，EN/CH_PD、RST 保持高电平；正常启动 GPIO0、GPIO2 保持高电平，具体上拉以模块/转接板为准。不要把 ESP 电源或信号直接接 5 V。电机、扬声器不能直接由 GPIO 驱动。

靶端 Wi-Fi 特意使用 UART3：PB1 已被屏幕占用，PD6/PD7 已被 DFPlayer 占用。不要照旧版文档把靶端 ESP 接到 UART2。

## Windows CCS 开发与烧录

Mac 可以编辑、运行主机测试、提交和推送；Windows 拉取同一分支后用 CCS 编译/烧录，不需要重新复制代码。

```sh
git clone --branch changmuhan-work https://github.com/ChangMuhan/LaserTag.git
cd LaserTag
```

已有克隆先保存本机改动，再 `git switch changmuhan-work`、`git pull --ff-only`。

1. 安装 CCS 的 TM4C 支持、TI ARM 编译器和 TivaWare。工程元数据为 CCS 12.8、TI ARM 20.2.7.LTS、TM4C123GH6PM；若使用其他版本，在本机确认工具链兼容性。
2. 在 CCS 中定义构建变量 `TIVAWARE_ROOT`，指向含 `inc/`、`driverlib/` 的 TivaWare 根目录。Debug、Release 都需要生效；库搜索路径使用 `${TIVAWARE_ROOT}/driverlib/ccs/Debug`，确认其中有 `driverlib.lib`。
3. 通过 **Project → Import CCS Projects** 分别导入仓库根目录的 `LaserTag`（枪）和 `target_B` 的 `LaserTag_Target`（靶）。如扫描未显示嵌套靶项目，单独选 `target_B` 导入。
4. **原地导入，勿勾选 Copy projects into workspace**。靶工程通过 `../gun_A/wifi/` 和 `../common/` 复用通信源码，不能只复制 `target_B` 文件夹。枪工程已排除靶目录及旧驱动，避免重复 main。
5. 分别 Clean / Build，检查两个工程的目标芯片、错误和链接内存占用。两工程使用 C99，栈配置与启动栈顶均为 2048 字节。
6. 先只接一块板烧录，明确区分枪和靶；然后按接线表连接模块，进行下节实机验收。

需要上传 GitHub：源码/头文件、`.project` / `.cproject` / `.ccsproject`、启动文件、链接脚本、测试和文档。不要上传 Debug/Release、`.out` / `.obj` / `.map`、CCS workspace 本机状态、个人热点密码。`.gitignore` 已覆盖这些构建和本机文件。

## 实机联调顺序

1. 确认两块 ESP 的 AT 固件、115200 波特率和供电。先给靶端上电，再给枪端上电，等待连接。枪端连接后显示 `WAIT NEW GAME`。
2. 光敏在正常环境光下启动校准；不要在校准时照着传感器。当前检测逻辑按强光时 ADC 下降处理，阈值默认 300，需要实物调试。
3. 靶端选择 EASY 并按确认，枪端应装 20 发、靶端开始 60 秒倒计时；未连通时确认不会开始。
4. 枪端真实激光输出必须放在 `gun_A/gun_app.c` 的 `GunNet_TakeFire() && Ammo_Fire()` 分支内，与扣弹和声音一同触发。现有分支只做震动、音效和显示；需枪端同学按实际驱动电路补上激光脉冲，禁止绕过 READY 直接发射。
5. 分别测试命中、未命中、长时间持续照射、快速按扳机。每发最多计一次；命中率按有效 SHOT 数计算，未射击显示 `--`。
6. 测试 6 次命中通关、最后一发命中、子弹耗尽、倒计时结束、断开 ESP，再确认新局。结束后枪端应拒绝继续射击，靶端不再接受命中。
7. 确认音效和图案显示期间 Wi-Fi 仍正常；实测光路延迟、串口缓冲、按钮接触及电源稳定性。

结束码：`END 1` 达标，`END 2` 弹尽，`END 3` 时间到，`END 4` 通信/握手异常。异常不自动继续原局，恢复连接后确认新局。局号目前在 RAM 中；单独重启靶板可能与枪端保留的局号冲突，联调时应同时重启两板。AT 发送状态异常后若自动重连仍失败，重启对应 ESP；此版未接硬件复位控制线。

## 电脑端测试与协议

```sh
python3 tests/run_tests.py
# macOS / Linux，可选内存和未定义行为检查：
SANITIZE=1 python3 tests/run_tests.py
```

需要 Python 3 和支持 C99 的 clang/gcc（`CC` 可指定编译器）；Windows 可使用 Python + clang，命令为 `python tests/run_tests.py`。这套测试不使用 CCS，也不产生可烧录固件。

已通过：枪靶成对状态机、三档参数、命中/未命中、最后一发命中、去重与 READY/RESULT 丢失重传、时间到、断线，以及两种 AT 角色的二进制 `+IPD` 分片和发送应答解析；同时通过 ASan/UBSan。真实 ESP 固件、CCS 编译和硬件效果仍待上述实机验证。

- [双端协议与时序](docs/DUAL_END_INTEGRATION.md)
- `tests/wifi_target_sim.py`：可选电脑假靶，收到 SHOT 后模拟命中，仅用于调试枪端；需要另行配置电脑所在网络及 IP，不代表真实光敏结果，也不是默认拓扑。
- `common/` 中部分旧驱动和其他历史文档保留供参考，实际构建入口与接线以本 README 和双端协议文档为准。
