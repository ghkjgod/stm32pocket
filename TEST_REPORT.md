# STM32 Pocket + ESP32-S3 实机验收报告

日期：2026-08-18

STM32：STM32F103C8T6，72 MHz，DAPLink。

ESP32-S3：COM14 CH340 `VID_1A86&PID_7523`，ESP-IDF 6.0.1

## 最终构建和镜像

| 目标 | 构建 | Flash | 静态 RAM / 镜像余量 | SHA-256 |
|---|---:|---:|---:|---|
| STM32 Debug | PASS | 38,392 B | 4,092 B | - |
| STM32 Release | PASS | 41,032 B | 4,100 B | `4FCB9A0A48374CEEFD348511B89261B804EDF394BEDEB1FDA8729E78F52C28BC` |
| ESP app 1.0.0 | PASS | 213,072 B | 80% app partition free | `793F242A131C4D0E9011F78140E232496A1CD6CACE4A434CDD6675565FD48DB6` |

STM32 使用显式 `stm32f103c8`、指定 UID 和 CMSIS pack 完成 chip erase、
Release 烧录；独立 commander 比较结果为：
最终 0.3.0 镜像的独立比较分为 32,768 B 和 8,264 B 两段，结果为
`All 41032 bytes match.`。
最终 COM6 启动日志确认 `Clock=72 MHz`、`USART1 115200 8N1`、U8g2 LCD
初始化和 APP 初始化。ESP 最终烧录的 bootloader、partition table、app 三段均由
esptool 输出 `Hash of data verified`，COM14 启动日志确认 16 MB Flash、8 MB
PSRAM、ESP-IDF 6.0.1 和 peer firmware 1.0.0。

## 接线和安全前置条件

测试接线为 GPIO1 TX→PA3 RX、GPIO2 RX←PA2 TX、GPIO40→PA6、
GPIO21→PA0、PB6→GPIO42，所有设备为 3.3 V 逻辑并共地；没有并联各板 3V3。
GPIO40/21 为 ESP 推挽输出，PA6/PA0 为 STM32 输入；GPIO42 为 ESP 输入，PB6
为 STM32 输出。没有连接实体舵机，只测 PB6 信号。舵机若后续接入，必须使用
独立 5 V 电源并与 STM32 共地。

## 基线功能实测

| 功能 | 配置/接线 | 期望 | 实测 | 误差/结果 | 状态 |
|---|---|---|---|---|---|
| COM6 Log/UI | PA9/PA10，115200 8N1；W/S/A/D/E/Q | 启动日志和全部页面进退正常 | 启动日志完整；全部页面可进入/退出 | 无乱码、无卡死 | PASS |
| UART ASCII/HEX | GPIO1→PA3，115200 | 文本及 12-byte 二进制帧一致 | ASCII、HEX、不可打印字符均一致 | 0 byte mismatch | PASS |
| UART 手工波特率 | 同上 | 原列表 1200～921600 可选 | 9600、115200、460800、921600 实测；最终 Release 57600↔115200 回归 | 均正常 | PASS |
| UART Pause/Clear | COM6 注入 | Pause 不刷新、Resume 恢复、Clear 清统计/显示 | 行为符合 | - | PASS |
| UART burst/drop/error | 921600，ESP 突发 20,000 bytes | RX 计数完整；饱和可观测且不死机 | RX=20,000，DROP=16,906，ERROR=0 | 发送量与 RX 计数一致 | PASS |
| Voltmeter | 仅页面进入/退出 | 本轮不做模拟直流/量程/精度 | 页面正常进入/退出 | 无模拟精度证据 | **DEFERRED** |
| Scope/ADC DMA | GPIO21→PA0，1 kHz/50%，0～3.3 V | DMA 波形到达上下电源轨并更新统计 | Min=0，Max=4095，Avg≈2406，波形持续刷新 | 覆盖 PA0/ADC/DMA/TIM2 数据路径；未当作校准电压精度 | PASS |
| System Info | 无外接引脚 | 72 MHz、UART/版本/uptime | Core/APB2/TIM=72 MHz，APB1=36 MHz；版本 0.3.0 | RCC/SWD 与 UI 一致 | PASS |
| PC13 LED | SWD 读取 ODR | active-low 心跳翻转 | ODR13 在 0/1 间翻转 | active-low 正常 | PASS |

修复的基线问题：USART1 ORE 后控制台不恢复、ADC 外部触发使能顺序和
TIM2_CH2 触发未启用、Frequency 1 Hz 超时边界过短。

## Frequency 输入实测

接线：ESP GPIO40→STM32 PA6；STM32 输入，3.3 V 逻辑。

| ESP 配置 | 期望周期/高电平 | STM32 实测 | 频率/占空比误差 | 状态 |
|---|---|---|---|---|
| 1 Hz / 50% | 1,000,000 / 500,000 us | 1,000,013 / 500,006 us | -0.0013% / 约 0% | PASS |
| 10 Hz / 50% | 100,000 / 50,000 us | 100,001 / 50,001 us | -0.0010% / +0.0005%pt | PASS |
| 1 kHz / 50% | 1,000 / 500 us | 1,000 / 500 us | 0% | PASS |
| 10 kHz / 50% | 100 / 50 us | 100 / 50 us | 0% | PASS |
| 100 kHz / 50% | 10 / 5 us | 10 / 5 us | 0% | PASS |
| 10 kHz / 10% | 100 / 10 us | 100 / 10 us | 0% | PASS |
| 10 kHz / 90% | 100 / 90 us | 100 / 90 us | 0% | PASS |
| GPIO40 off | NO SIGNAL | NO SIGNAL | 符合 | PASS |

## PWM 输出实测

接线：STM32 PB6→ESP GPIO42；GPIO42 捕获输入，共地。

| STM32 配置 | 期望 | ESP 实测 | 误差 | 状态 |
|---|---|---|---|---|
| 1 Hz / 50% | 1,000,000 us / 500,000 us | 999,985.6 us / 499,992.8 us | +0.0014% | PASS |
| 1 kHz / 50% | 1,000 Hz / 500 us | 1,000.013 Hz / 499.988 us | +0.0013% / -0.012 us | PASS |
| 100 kHz / 50% | 10 / 5 us | 10 / 5 us | 0 | PASS |
| 100 kHz / 1% | 10 / 0.1 us | 10 / 0.1 us | 0 | PASS |
| 100 kHz / 99% | 10 / 9.9 us | 10 / 9.9 us | 0 | PASS |
| BACK | NO SIGNAL | NO SIGNAL | 符合 | PASS |

ESP GPIO42 使用独立上升/下降沿捕获通道并对回调乱序做时间戳配对，因此
100 kHz 的 1%/99% 代表点也可稳定测量。

## UART AUTO

AUTO 是原手工列表末尾的附加模式，未删除或替代任何手工波特率。候选列表为
1200、2400、4800、9600、19200、38400、57600、115200、230400、
460800、921600，之后才是 AUTO。

实现使用 PA3/TIM2_CH4 输入捕获、DMA1 Channel7、36 MHz timer；采集 49 个
时间戳/48 个间隔，对连续 `0x55` 上升沿的两个 bit 间隔求中位数，保留
±12.5% 内点并做稳健平均。候选最大允许误差 5%，检测超时 3 s；锁定后恢复
PA3 USART2_RX 和 BRR，并在 1 s 内验证后续 `AT\r\n`。全程非阻塞。

| 波特率 | 识别误差 | 置信度 | AT 校验 | 状态 |
|---:|---:|---:|---|---|
| 1200 | 0.0% | 100% | PASS | PASS |
| 2400 | 0.0% | 100% | PASS | PASS |
| 4800 | 0.0% | 100% | PASS | PASS |
| 9600 | 0.0% | 100% | PASS | PASS |
| 19200 | 0.0% | 100% | PASS | PASS |
| 38400 | 0.0% | 100% | PASS | PASS |
| 57600 | 0.0% | 100% | PASS | PASS |
| 115200 | 0.0% | 100% | PASS | PASS |
| 230400 | 0.0% | 100% | PASS | PASS |
| 460800 | 0.0% | 100% | PASS | PASS |
| 921600 | 0.1% | 99% | PASS | PASS |

有效尝试 11/11 成功（100%）；一次 COM14 配置命令受污染导致 ESP 实际仍为
230400，该次不计入识别成功率，确认状态后重发并在 460800 通过。另实测
TIMEOUT→OK 重试，以及检测中 BACK 取消后进入 Scope；DMA Channel7 已释放，
Scope 的 TIM2/DMA Channel1 正常重建。

## AT Preset / 非阻塞 TX

USART2 TX 使用固定 512-byte RingBuffer + TXE IRQ，无 malloc/free，ISR 不打印、
不刷新 LCD。预设自动追加 CRLF。

| 命令 | ESP 确定性响应 | STM32 UI 结果 | 状态 |
|---|---|---|---|
| `AT` | `OK` | OK | PASS |
| `ATI` | INFO/UPTIME + `OK` | OK + detail | PASS |
| `AT+INFO` | INFO/UPTIME + `OK` | OK + detail | PASS |
| `AT+GMR` | `VERSION=1.0.0` + `OK` | OK + detail | PASS |
| `AT+BAUD?` | `BAUD=115200` + `OK` | OK + detail | PASS |
| 未知命令 | `ERROR` | 非预设项（ESP 端实测） | PASS |

五个预设累计 TX=36 bytes（含 CRLF）、RX=196 bytes、TX pending=0、TX drop=0。
最终重刷 ESP 后再次由 COM6 发送 `AT`，COM14 记录
`UART1 RX command: AT`。

## 统一接线弹窗

弹窗由 Page Manager 的单一数据表和 `GUI_ModalRender` 共享绘制实现；各 APP
没有复制弹窗状态/绘制逻辑。

| 页面/模式 | 文案/行为 | 硬件时序 | 状态 |
|---|---|---|---|
| UART | PA3 RX←PEER TX；PA2 TX→PEER RX；3.3 V / COMMON GND | OK 后才初始化 USART2；BACK 留在 HOME | PASS |
| Voltmeter | PA0 ADC 0～3.3 V；ANALOG TEST DEFERRED | OK 后启动；BACK 取消 | PASS |
| Scope | PA0←SIGNAL OUT；0～3.3 V ONLY | OK 后启动 TIM2/ADC/DMA | PASS |
| Frequency | PA6←SIGNAL OUT；0～3.3 V ONLY | OK 后启动 TIM3 capture | PASS |
| PWM | PB6→METER INPUT；3.3 V / COMMON GND | 确认前 NO SIGNAL；确认后仍 STOPPED | PASS |
| Servo | PB6→SERVO SIGNAL；EXTERNAL 5V；COMMON GND | 确认前/切换中 NO SIGNAL；确认后等待 Start | PASS |
| System Info | 不显示弹窗 | 直接进入 | PASS |

所有弹窗均实测 OK/BACK。Servo 运行中切换模式会先停止 PB6，测量端报告
NO SIGNAL；取消模式弹窗会返回 HOME。0.3.0 产品文案已改为通用的 PEER、
SIGNAL OUT 和 METER INPUT，不依赖特定对端平台。最终 Release 的 U8g2
1024-byte 帧缓冲通过 SWD 回读并渲染，确认通用 UART 引脚、3.3 V、COMMON GND
和 OK/BACK footer 均实际进入显示缓冲。

## Servo 信号实测

配置：PB6→ESP GPIO42，仅测信号；50 Hz；公式
`pulse_us = 1000 + angle * 1000 / 180`，TIM4 以实际 72 MHz timer clock 直接
建立 1 MHz 计数和微秒 CCR。没有连接实体舵机。

| 角度 | 程序脉宽 | ESP 实测频率 | ESP 实测高脉宽 | 脉宽误差 | 状态 |
|---:|---:|---:|---:|---:|---|
| 0° | 1000 us | 50.001 Hz | 999.987 us | -0.013 us | PASS |
| 30° | 1166 us | 50.001 Hz | 1165.975 us | -0.025 us | PASS |
| 60° | 1333 us | 50.001 Hz | 1332.987 us | -0.013 us | PASS |
| 90° | 1500 us | 50.001 Hz | 1499.987 us | -0.013 us | PASS |
| 120° | 1666 us | 50.001 Hz | 1665.975 us | -0.025 us | PASS |
| 150° | 1833 us | 50.001 Hz | 1832.975 us | -0.025 us | PASS |
| 180° | 2000 us | 50.001 Hz | 1999.975 us | -0.025 us | PASS |

频率误差约 +0.002%，所有脉宽误差小于 0.03 us，满足频率 ±1%、脉宽
±20 us。BACK 后 GPIO42 实测 NO SIGNAL。

## 0.3.0：可见 AT 入口和俄罗斯方块

UART 设置页精简为 `BAUD`、`DISPLAY`、`AT COMMANDS >` 三个可选项。实机路径
为 HOME→UART MONITOR→确认接线→S→S→OK；AT 页面明确显示
`W/S:SEL E:SEND Q:BACK`。内置 10 条通用/常见命令：`AT`、`ATI`、`AT+GMR`、
`AT+CSQ`、`AT+CREG?`、`AT+COPS?`、`AT+CPIN?`、`AT+RST`、`AT+INFO`、
`AT+BAUD?`。实测选择并发送 `AT` 后显示 `RESP:OK`、TX=4、RX=4；选择
`AT+GMR` 后状态枚举为 OK。

俄罗斯方块作为 HOME 独立菜单项，不显示接线弹窗。实现 10×20 棋盘、七种方块
及四方向旋转、next preview、自动下落、随消行加速、计分/消行、GAME OVER 和
重新开始；使用固定数组和 xorshift 状态，不使用动态内存。控制为 E 旋转、S
快速落底并锁定、A/D 左右移动、Q 退出。实机验证结果：

- A/D/E/S 均被页面接收；新局按 E 后 rotation 从 0 变为 1，Score=0 且棋盘
  仍为空；随后按 S 一次即快速落底锁定，Score=32、棋盘非空并生成下一块。
- 向底行注入完整测试行后按 S 快降，Lines 从 0 变为 1，底行完成移除。
- 构造顶部碰撞后进入 GAME OVER；按 E 后 game_over=0、Score=0、20 行棋盘清空。
- Q 返回 HOME；游戏画面、控制提示和 GAME OVER 均已从 U8g2 帧缓冲回读确认。

## 未验证/延期项

- **DEFERRED**：PA0 Voltmeter 的模拟直流、量程和精度测试；本轮无电阻、电容和
  校准模拟电压源，不能判为 PASS。
- 未连接实体舵机和机械负载；Servo 只完成 3.3 V 信号周期/脉宽验收。若连接
  实体舵机，必须使用独立 5 V 电源并共地。
- 实体六按键未作为独立机械件逐个验收；页面测试使用 COM6 的 W/S/A/D/E/Q
  注入。PC13 LED 已通过 SWD 电平翻转验证。

最终交接状态：STM32 运行通用 Release 0.3.0，UART 手工/AUTO、可见 AT 指令
入口、俄罗斯方块及原有测量功能均可用。外部测试对端仅用于验收，不是产品功能
或界面文案依赖。

