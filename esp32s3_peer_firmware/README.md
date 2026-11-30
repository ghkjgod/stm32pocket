# STM32 Pocket ESP32-S3 peer

ESP-IDF 6.0.1 test peer for the STM32F103C8T6 pocket debug tool.

## Fixed pin map (3.3 V logic)

| ESP32-S3 | Direction | STM32 | Purpose |
|---|---|---|---|
| GPIO1 | output | PA3 input | UART1 TX to USART2 RX |
| GPIO2 | input | PA2 output | UART1 RX from USART2 TX |
| GPIO40 | output | PA6 input | frequency/duty stimulus |
| GPIO21 | output | PA0 ADC input | scope stimulus |
| GPIO42 | input | PB6 output | PWM/servo capture |

Confirm that all listed ESP pins are physically broken out on the actual board before
wiring. Power each board from its own USB supply, connect common ground, and never tie
the boards' 3V3 outputs together.

## Build and flash

Open an ESP-IDF 6.0.1 shell in this directory. Set the port to the port of your board.

```powershell
.\build.ps1 -Action check
.\build.ps1 -Action build
.\build.ps1 -Action reconfigure
.\build.ps1 -Action flash -Port COM14
.\build.ps1 -Action monitor -Port COM14
.\build.ps1 -Action clean
```

Flash refuses any port that is not the expected CH340 `VID_1A86&PID_7523`.

## COM14 commands

- `help`, `status`, `pins`
- `baud <1200..921600>`
- `send ascii <text>`, `send hex <bytes>`, `send binary`, `send count <n>`,
  `send burst <n>`, `send train`
- `stream off|ascii|hex|binary|count` with optional interval in milliseconds
- `stream burst <bytes> [interval_ms]`
- `train [interval_ms]` (periodic 32-byte `0x55` training frame followed by `AT\r\n`)
- `freq off` or `freq <hz> <duty>` for GPIO40
- `scope off` or `scope <hz> <duty>` for GPIO21
- `capture on|off|report` for GPIO42 automatic/report-on-demand measurements

UART1 implements deterministic responses for `AT`, `ATI`, `AT+INFO`, `AT+GMR`,
`AT+BAUD?`, and `AT+BAUD=<rate>`; unknown commands return `ERROR`.

