cmake_minimum_required(VERSION 3.20)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/arm-none-eabi.cmake")
endif()

project(mircomouse C ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

set(VENDOR ${CMAKE_CURRENT_LIST_DIR}/vendor)
set(MCU_DEFS STM32F401xC USE_HAL_DRIVER HSE_VALUE=25000000U)
set(MCU_INCLUDES
    ${CMAKE_CURRENT_LIST_DIR}/bsp
    ${VENDOR}/CMSIS/Include
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Include
    ${VENDOR}/STM32F4xx_HAL_Driver/Inc)

# --- ST HAL + CMSIS device (third-party: built without warnings) -----------
file(GLOB HAL_SOURCES ${VENDOR}/STM32F4xx_HAL_Driver/Src/*.c)
add_library(vendor OBJECT
    ${HAL_SOURCES}
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Source/system_stm32f4xx.c
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Source/startup_stm32f401xc.s)
target_compile_definitions(vendor PUBLIC ${MCU_DEFS})
target_include_directories(vendor PUBLIC ${MCU_INCLUDES})
target_compile_options(vendor PRIVATE -w)

# --- Application -----------------------------------------------------------
file(GLOB APP_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/bsp/*.c
    ${CMAKE_CURRENT_LIST_DIR}/drivers/*.c
    ${CMAKE_CURRENT_LIST_DIR}/control/*.c
    ${CMAKE_CURRENT_LIST_DIR}/navigation/*.c
    ${CMAKE_CURRENT_LIST_DIR}/app/*.c)

add_executable(${PROJECT_NAME}.elf ${APP_SOURCES} $<TARGET_OBJECTS:vendor>)
target_compile_definitions(${PROJECT_NAME}.elf PRIVATE ${MCU_DEFS})
target_include_directories(${PROJECT_NAME}.elf PRIVATE
    ${MCU_INCLUDES}
    ${CMAKE_CURRENT_LIST_DIR}/drivers
    ${CMAKE_CURRENT_LIST_DIR}/control
    ${CMAKE_CURRENT_LIST_DIR}/navigation
    ${CMAKE_CURRENT_LIST_DIR}/app)
target_compile_options(${PROJECT_NAME}.elf PRIVATE
    -Wall -Wextra -Wshadow -Wdouble-promotion -Wno-unused-parameter -Werror)
target_link_options(${PROJECT_NAME}.elf PRIVATE
    -T${CMAKE_CURRENT_LIST_DIR}/STM32F401RCTx_FLASH.ld
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map,--cref
    -Wl,--print-memory-usage)
target_link_libraries(${PROJECT_NAME}.elf PRIVATE m)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${PROJECT_NAME}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}.elf>
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DELF=$<TARGET_FILE:${PROJECT_NAME}.elf>
            -P ${CMAKE_CURRENT_LIST_DIR}/cmake/check_no_heap.cmake)
