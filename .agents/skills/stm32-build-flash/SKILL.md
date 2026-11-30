---
name: stm32-build-flash
description: Configure, build, flash, and verify bare-metal STM32 CMake projects with Arm GNU Toolchain, Ninja, pyOCD, and a connected DAPLink/CMSIS-DAP probe on Windows. Use for STM32 firmware setup, STM32F103C8T6 project scaffolding, cross-compilation, DAPLink programming, flash read-back comparison, or USART smoke tests. Do not use for vendor IDE-only projects unless a CMake build is being added.
---

# STM32 Build and Flash

Use the bundled PowerShell workflow for deterministic tool discovery and repeatable hardware checks. Default to STM32F103C8T6, `D:\DevTools\embedded-arm`, and CMake preset `debug`; require an explicit serial port and override every hardware-specific value when the project differs.

## Workflow

1. Inspect the project first. Read `CMakeLists.txt`, `CMakePresets.json`, the linker script, startup file, `pyocd.yaml`, and repository instructions. Preserve unrelated changes.
2. Confirm the MCU, flash/RAM sizes, pyOCD target, pack, probe, and serial port. Never infer a different connected target from a project name alone.
3. Run `scripts/stm32.ps1 -Action check -ProjectRoot <root>` to resolve tools and enumerate probes before modifying or flashing anything.
4. If the destination has no buildable firmware, run `-Action scaffold`. This copies the STM32F103C8T6 USART1 Hello World template without overwriting files. Use `-Force` only after explicitly establishing that replacement is intended.
5. Run `-Action build`, fix all configure/compiler/linker errors, and inspect reported FLASH/RAM usage.
6. Run `-Action flash` only when the connected target and requested project match. Flashing replaces the target's current firmware.
7. Run `-Action verify` to compare the generated `.bin` with target flash.
8. When USART validation is requested, release any process holding the port and run `-Action serial-test -Port <port> -ExpectedText "Hello, world!"`. The script opens the port before resetting the MCU so boot output is not lost.
9. If no USB-to-UART adapter is present, use `-Action hello-swd-test` for the included template. It proves the SysTick counter advances and verifies the live USART1 BRR/CR1 registers without claiming that serial text was captured.

## Commands

Invoke the script with Windows PowerShell when local policy blocks direct scripts:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\.agents\skills\stm32-build-flash\scripts\stm32.ps1 -Action check -ProjectRoot .
powershell -NoProfile -ExecutionPolicy Bypass -File .\.agents\skills\stm32-build-flash\scripts\stm32.ps1 -Action build -ProjectRoot . -Preset debug
powershell -NoProfile -ExecutionPolicy Bypass -File .\.agents\skills\stm32-build-flash\scripts\stm32.ps1 -Action flash -ProjectRoot . -Preset debug
powershell -NoProfile -ExecutionPolicy Bypass -File .\.agents\skills\stm32-build-flash\scripts\stm32.ps1 -Action verify -ProjectRoot . -Preset debug
```

For another installation or MCU, pass `-ToolRoot`, `-Target`, and `-Pack`. Pass `-ProbeUid` when more than one probe is connected.

## Project Scaffolding

The asset `assets/stm32f103c8-hello` is a freestanding STM32F103C8T6 CMake/Ninja project. It configures USART1 on PA9/PA10 at 115200 baud using the 8 MHz HSI clock and prints `Hello, world!` at boot and once per second.

Copy it through the script:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File <skill>\scripts\stm32.ps1 -Action scaffold -ProjectRoot D:\path\to\project
```

Then run `-Action all -Port <port> -ExpectedText "Hello, world!"` to build, flash, compare flash, reset, and validate serial output. Without `-Port`, `all` stops after flash comparison; run `hello-swd-test` for a no-UART runtime check.

## Safety and Troubleshooting

- Treat `flash` and `all` as destructive to the firmware already on the MCU.
- Stop motors or other actuators before replacing motor-control firmware; the Hello World template leaves motor GPIO unconfigured.
- If pyOCD reports no probe, check USB enumeration and DAPLink firmware before changing project code.
- If COM access is denied, identify and stop only the process that owns the requested port.
- If target detection or flash size disagrees with the project, stop and report the mismatch.
- Read `references/toolchain-and-target.md` for expected local layout, overrides, and wiring used by the smoke test.
