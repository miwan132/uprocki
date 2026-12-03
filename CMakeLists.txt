cmake_minimum_required(VERSION 3.20)

project(kalkulator_kl05z LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LINKER_SCRIPT
    "${CMAKE_CURRENT_SOURCE_DIR}/linker/MKL05Z32xxx4_flash.ld"
)

find_program(ARM_OBJCOPY arm-none-eabi-objcopy REQUIRED)
find_program(ARM_SIZE arm-none-eabi-size REQUIRED)

add_executable(${PROJECT_NAME}
    startup/startup_MKL05Z4.S
    device/system_MKL05Z4.c
    src/startup_runtime.c
    src/main.c
    src/gpio.c
    src/uart.c
    src/spi.c
    src/ftoa.c
    src/klaw.c
)

# Startup ma przekazywać sterowanie do naszej funkcji,
# a nie do standardowego _start.
set_source_files_properties(
    startup/startup_MKL05Z4.S
    PROPERTIES COMPILE_DEFINITIONS "__START=Reset_C_Handler"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    include
    CMSIS
    device
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    CPU_MKL05Z32VFM4
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -ffunction-sections
    -fdata-sections
    -fno-common
    -Wall
    -Wextra
    -Og
    -g3
    $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
)

set(MAP_FILE "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map")

target_link_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -nostdlib
    "-T${LINKER_SCRIPT}"
    "-Wl,-Map=${MAP_FILE}"
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    "-Wl,--defsym=__heap_size__=0x0"
    "-Wl,--defsym=__stack_size__=0x400"
)

set_property(TARGET ${PROJECT_NAME}
    APPEND PROPERTY LINK_DEPENDS "${LINKER_SCRIPT}"
)

# Biblioteka pomocnicza kompilatora GCC, nie pełny framework.
target_link_libraries(${PROJECT_NAME} PRIVATE
    m
    c
    gcc
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    SUFFIX ".elf"
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND "${ARM_SIZE}" "$<TARGET_FILE:${PROJECT_NAME}>"
    COMMAND "${ARM_OBJCOPY}"
            -O ihex
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex"
    COMMAND "${ARM_OBJCOPY}"
            -O binary
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin"
    COMMENT "Creating firmware images"
    VERBATIM
)
