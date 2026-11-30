cmake_minimum_required(VERSION 3.24)

project(stm32_hello LANGUAGES C ASM)

set(MCU_FLAGS -mcpu=cortex-m3 -mthumb)
set(LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32f103c8tx_flash.ld")

add_executable(${PROJECT_NAME}
    src/main.c
    src/startup_stm32f103xb.S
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

