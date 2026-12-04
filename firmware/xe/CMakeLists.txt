cmake_minimum_required(VERSION 3.20)

# Build riêng cho bản tiếng Việt trong firmware/xe (16 file).
# Dùng chung thư viện ST (../vendor), file linker và toolchain của firmware/,
# nhưng không đụng tới code chính của Thế trong ../app, ../bsp, ...
#   cmake -S firmware/xe -B firmware/xe/build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build firmware/xe/build/Release
# Hoặc dùng luôn: .\firmware\xe\nap_xe.ps1
set(FW ${CMAKE_CURRENT_LIST_DIR}/..)
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${FW}/cmake/arm-none-eabi.cmake")
endif()

project(xe_micromouse LANGUAGES C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
# Viết bằng C11, riêng bộ tìm đường A* (tim_duong_astar.cpp) là C++17. Kỷ luật C++:
# không exception, không RTTI, không hàm ảo, không cấp phát động.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(VENDOR ${FW}/vendor)
set(MCU_DEFS STM32F411xE USE_HAL_DRIVER HSE_VALUE=25000000U)
set(MCU_INCLUDES
    ${CMAKE_CURRENT_LIST_DIR}
    ${VENDOR}/CMSIS/Include
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Include
    ${VENDOR}/STM32F4xx_HAL_Driver/Inc)

# --- Thư viện ST HAL + CMSIS (của hãng, build không cảnh báo) ---------------
file(GLOB HAL_SOURCES ${VENDOR}/STM32F4xx_HAL_Driver/Src/*.c)
add_library(vendor OBJECT
    ${HAL_SOURCES}
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Source/system_stm32f4xx.c
    ${VENDOR}/CMSIS/Device/ST/STM32F4xx/Source/startup_stm32f411xe.s)
target_compile_definitions(vendor PUBLIC ${MCU_DEFS})
target_include_directories(vendor PUBLIC ${MCU_INCLUDES})
target_compile_options(vendor PRIVATE -w)

# --- Code của xe: chỉ các file nằm ngay trong thư mục này -------------------
file(GLOB XE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/*.c ${CMAKE_CURRENT_LIST_DIR}/*.cpp)

add_executable(${PROJECT_NAME}.elf ${XE_SOURCES} $<TARGET_OBJECTS:vendor>)
target_compile_definitions(${PROJECT_NAME}.elf PRIVATE ${MCU_DEFS})
target_include_directories(${PROJECT_NAME}.elf PRIVATE ${MCU_INCLUDES})
target_compile_options(${PROJECT_NAME}.elf PRIVATE
    -Wall -Wextra -Wshadow -Wdouble-promotion -Wno-unused-parameter -Werror)
target_link_options(${PROJECT_NAME}.elf PRIVATE
    -T${FW}/STM32F411CEUx_FLASH.ld
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map,--cref
    -Wl,--print-memory-usage)
target_link_libraries(${PROJECT_NAME}.elf PRIVATE m)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${PROJECT_NAME}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}.elf>
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DELF=$<TARGET_FILE:${PROJECT_NAME}.elf>
            -P ${FW}/cmake/check_no_heap.cmake)
