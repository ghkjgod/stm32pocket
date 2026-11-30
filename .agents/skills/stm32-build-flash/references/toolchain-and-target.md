# Toolchain and target reference

## Default Windows layout

The workflow first searches the selected tool root, then falls back to commands from `PATH`. The default root is `D:\DevTools\embedded-arm`.

Expected tools:

- `bin\arm-none-eabi-gcc.exe`
- `cmake-*\bin\cmake.exe`
- `ninja-*\ninja.exe`
- `pyocd-*\Scripts\pyocd.exe`
- `cmsis-packs\Keil.STM32F1xx_DFP.*.pack`

Override the root with `-ToolRoot`. Override the pack with `-Pack`. The script prepends resolved tool directories only for its own process; it does not mutate machine or user environment variables.

## STM32F103C8T6 defaults

- CPU: Cortex-M3, Thumb
- Flash: 64 KiB at `0x08000000`
- SRAM: 20 KiB at `0x20000000`
- pyOCD target: `stm32f103c8`
- Probe: DAPLink/CMSIS-DAP
- SWD connections: SWDIO, SWCLK, GND, VTref/3V3, and optionally NRST

Do not power the target from two sources unless the hardware is designed for it. Always share ground between the target, DAPLink, and USB-to-UART adapter.

## USART1 smoke-test wiring

The included template uses 3.3 V TTL levels:

| STM32F103C8T6 | USB-UART | Purpose |
| --- | --- | --- |
| PA9 / USART1_TX | RXD | MCU output |
| PA10 / USART1_RX | TXD | MCU input, initialized but unused |
| GND | GND | Common reference |

Use 115200 baud, 8 data bits, no parity, and 1 stop bit. Do not connect RS-232 voltage levels directly.
