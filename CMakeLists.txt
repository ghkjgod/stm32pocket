cmake_minimum_required(VERSION 3.24)

project(stm32_hello LANGUAGES C ASM)

# Keep the official U8g2 core and the UC1701 target driver, but deliberately do
# not compile the hundreds of unrelated display drivers or the full font pack.
add_library(u8g2 STATIC
    third_party/u8g2/csrc/u8g2_bitmap.c
    third_party/u8g2/csrc/u8g2_box.c
    third_party/u8g2/csrc/u8g2_buffer.c
    third_party/u8g2/csrc/u8g2_cleardisplay.c
    third_party/u8g2/csrc/u8g2_d_memory.c
    third_party/u8g2/csrc/u8g2_d_setup.c
    third_party/u8g2/csrc/u8g2_font.c
    third_party/u8g2/csrc/u8g2_hvline.c
    third_party/u8g2/csrc/u8g2_intersection.c
    third_party/u8g2/csrc/u8g2_kerning.c
    third_party/u8g2/csrc/u8g2_line.c
    third_party/u8g2/csrc/u8g2_ll_hvline.c
    third_party/u8g2/csrc/u8g2_setup.c
    third_party/u8g2/csrc/u8x8_8x8.c
    third_party/u8g2/csrc/u8x8_byte.c
    third_party/u8g2/csrc/u8x8_cad.c
    third_party/u8g2/csrc/u8x8_display.c
    third_party/u8g2/csrc/u8x8_d_uc1701_mini12864.c
    third_party/u8g2/csrc/u8x8_gpio.c
    third_party/u8g2/csrc/u8x8_message.c
    third_party/u8g2/csrc/u8x8_setup.c
    third_party/u8g2/csrc/u8x8_string.c
)
target_include_directories(u8g2 PUBLIC third_party/u8g2/csrc)

set(MCU_FLAGS -mcpu=cortex-m3 -mthumb)
set(LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32f103c8tx_flash.ld")

target_compile_definitions(u8g2 PRIVATE
    U8G2_WITHOUT_UNICODE
    U8G2_WITHOUT_FONT_ROTATION
)
target_compile_options(u8g2 PRIVATE
    ${MCU_FLAGS}
    -ffunction-sections
    -fdata-sections
    -std=c11
    -ffreestanding
)
target_sources(u8g2 PRIVATE src/u8g2_font_5x8_tf.c)

add_executable(${PROJECT_NAME}
    src/app.c
    src/app_freq.c
    src/app_pwm.c
    src/app_scope.c
    src/app_system.c
    src/app_tetris.c
    src/app_uart.c
    src/app_voltmeter.c
    src/bsp_adc.c
    src/bsp_freq.c
    src/bsp_key.c
    src/bsp_led.c
    src/bsp_pwm.c
    src/bsp_uart.c
    src/debug_uart.c
    src/debug_console.c
    src/font5x7.c
    src/gui.c
    src/gui_modal.c
    src/lcd_spi.c
    src/log.c
    src/main.c
    src/mini_libc.c
    src/ringbuffer.c
    src/startup_stm32f103xb.S
    src/system_clock.c
    src/system_time.c
    src/uc1701.c
    src/u8g2_port.c
)

target_link_libraries(${PROJECT_NAME} PRIVATE u8g2 gcc)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS "${LINKER_SCRIPT}"
)

target_compile_options(${PROJECT_NAME} PRIVATE
    ${MCU_FLAGS}
    -ffunction-sections
    -fdata-sections
    $<$<COMPILE_LANGUAGE:C>:-std=c11>
    $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:C>:-fno-builtin>
    $<$<COMPILE_LANGUAGE:C>:-Wall>
    $<$<COMPILE_LANGUAGE:C>:-Wextra>
    $<$<COMPILE_LANGUAGE:C>:-Wpedantic>
    $<$<COMPILE_LANGUAGE:C>:-Werror>
)

target_link_options(${PROJECT_NAME} PRIVATE
    ${MCU_FLAGS}
    -nostdlib
    "-T${LINKER_SCRIPT}"
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map"
    -Wl,--gc-sections
    -Wl,--print-memory-usage
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND "${CMAKE_OBJCOPY}" -O ihex
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex"
    COMMAND "${CMAKE_OBJCOPY}" -O binary
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin"
    COMMAND "${CMAKE_SIZE}" --format=berkeley "$<TARGET_FILE:${PROJECT_NAME}>"
    COMMENT "Generating HEX/BIN images and printing image size"
)

set(PYOCD_TARGET "stm32f103c8" CACHE STRING "pyOCD target name")
set(PYOCD_PACK "" CACHE FILEPATH "CMSIS device family pack")
set(PYOCD_EXECUTABLE "pyocd" CACHE FILEPATH "pyOCD executable")

set(PYOCD_ARGUMENTS --target "${PYOCD_TARGET}")
if(PYOCD_PACK)
    list(APPEND PYOCD_ARGUMENTS --pack "${PYOCD_PACK}")
endif()

add_custom_target(flash
    COMMAND "${PYOCD_EXECUTABLE}" flash
            ${PYOCD_ARGUMENTS}
            "$<TARGET_FILE:${PROJECT_NAME}>"
    DEPENDS ${PROJECT_NAME}
    USES_TERMINAL
    COMMENT "Flashing with pyOCD through DAPLink/CMSIS-DAP"
)
