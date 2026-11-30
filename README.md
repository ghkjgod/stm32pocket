# STM32 Pocket Debug Tool

STM32F103C8T6 + UC1701 128×64 的裸机多功能调试器。显示层使用官方
U8g2 `u8g2_Setup_uc1701_mini12864_f()` 全缓冲驱动和官方软件 SPI 回调；
旧 UC1701 底层文件保留，但应用层不会直接操作它或 SPI。

## 已实现功能

- 72 MHz HSE/PLL 系统时钟、1 ms SysTick、PC13 非阻塞状态灯
- U8g2 全帧缓冲 GUI、滚动 HOME 菜单和统一 Page 状态机
- USART1 115200 Debug Log 与非阻塞调试控制台
- USART2 手工动态波特率与 TIM2_CH4 `0x55` 自动识别、RX/TX RingBuffer、
  ASCII/HEX、暂停、统计和 AT Preset
- PA0 16 点平均电压表；TIM2 触发 ADC + DMA 的 256 点简易示波器
- PA6/TIM3 输入捕获频率、周期和占空比
- PB6/TIM4 1 Hz～100 kHz、1%～99% PWM，以及 50 Hz、1000～2000 us Servo
- 所有外部引脚页面的数据驱动接线确认弹窗，确认前不启用页面硬件
- 内置俄罗斯方块：E 旋转、S 快速落底、A/D 移动、Q 退出
- System Info 页面

## 快速构建

安装 CMake 3.24 或更新版本、Ninja 和 Arm GNU Toolchain，把工具加入 PATH。

```sh
git clone --recurse-submodules https://github.com/ghkjgod/stm32pocket.git
cd stm32pocket
cmake --preset release
cmake --build --preset release
```

固件位于 `build/release/stm32_hello.{elf,hex,bin}`。目标有 64 KiB Flash 和 20 KiB SRAM。显示库使用锁定版本的 U8g2。

## 接线速查

| 功能 | STM32 引脚 | 连接方式 |
| --- | --- | --- |
| UC1701 屏 | PA5 / PA7 / PB0 / PB1 / PB10 | SCK / MOSI / CS / DC / RESET |
| 六个按键 | PB12 / PB13 / PB8 / PB9 / PB14 / PB15 | 上 / 下 / 左 / 右 / 确认 / 返回，按下接地 |
| 调试控制台 | PA9 TX / PA10 RX | 115200 8N1，3.3 V TTL |
| 外设串口 | PA2 TX / PA3 RX | 收发交叉并共地 |
| 电压表 / 示波页 | PA0 | 0～3.3 V |
| 频率计 | PA6 | 3.3 V 逻辑输入 |
| PWM / 舵机信号 | PB6 | 舵机独立 5 V 供电，与板共地 |

可选的 [ESP32-S3 对端固件](esp32s3_peer_firmware/) 用于生成串口训练帧、输出测试方波和回测脉宽。[实机验收报告](TEST_REPORT.md) 含原始读数、测量条件及延期项。
## 无实体按键调试

USART1 固定 115200 8N1。串口发送 `W/S/A/D/E/Q` 可分别注入
UP/DOWN/LEFT/RIGHT/OK/BACK，数字键 `8/2/4/6/5/0` 等效；发送 `?`
可再次打印帮助。实体六按键仍统一由 `bsp_key` 扫描和 15 ms 消抖。

UART 页面确认接线后，在 `UART SETUP` 中向下选择 `AT COMMANDS >`，按 OK
即可进入内置 AT 指令列表；W/S 选择，E 发送，Q 返回。内置命令包括 `AT`、
`ATI`、`AT+GMR`、`AT+CSQ`、`AT+CREG?`、`AT+COPS?`、`AT+CPIN?`、
`AT+RST`、`AT+INFO` 和 `AT+BAUD?`。外接串口设备使用 3.3 V TTL、TX/RX
交叉连接并共地。

## 许可证

原创代码采用 [Apache License 2.0](LICENSE)。U8g2 按上游许可分发。
本仓库的 5×8 字体沿用源文件中标注的公有领域声明。

