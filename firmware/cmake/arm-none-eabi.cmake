# Toolchain file for arm-none-eabi-gcc (Cortex-M4F, STM32F411).
# ARM_TOOLCHAIN_BIN may point at the directory holding arm-none-eabi-gcc;
# when it is empty the compiler is looked up on PATH.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ARM_TOOLCHAIN_BIN)

if(CMAKE_HOST_WIN32)
    set(_exe ".exe")
else()
    set(_exe "")
endif()

if(ARM_TOOLCHAIN_BIN)
    file(TO_CMAKE_PATH "${ARM_TOOLCHAIN_BIN}" _bin)
    set(_prefix "${_bin}/arm-none-eabi-")
else()
    set(_prefix "arm-none-eabi-")
endif()

set(CMAKE_C_COMPILER   "${_prefix}gcc${_exe}")
set(CMAKE_CXX_COMPILER "${_prefix}g++${_exe}")
set(CMAKE_ASM_COMPILER "${_prefix}gcc${_exe}")
set(CMAKE_OBJCOPY      "${_prefix}objcopy${_exe}" CACHE FILEPATH "objcopy")
set(CMAKE_SIZE         "${_prefix}size${_exe}" CACHE FILEPATH "size")
set(CMAKE_NM           "${_prefix}nm${_exe}" CACHE FILEPATH "nm")

set(_cpu "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
set(CMAKE_C_FLAGS_INIT   "${_cpu} -ffunction-sections -fdata-sections -fno-common")
# Embedded C++17 discipline: no exceptions, no RTTI, no static-init guards
# (the navigation layer has no global constructors), no double promotion.
set(CMAKE_CXX_FLAGS_INIT "${_cpu} -ffunction-sections -fdata-sections -fno-common "
    "-fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics -Wdouble-promotion")
set(CMAKE_ASM_FLAGS_INIT "${_cpu} -x assembler-with-cpp")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_cpu} --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections")

set(CMAKE_C_FLAGS_RELEASE "-O2 -g" CACHE STRING "")
set(CMAKE_C_FLAGS_DEBUG   "-Og -g3" CACHE STRING "")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g" CACHE STRING "")
set(CMAKE_CXX_FLAGS_DEBUG   "-Og -g3" CACHE STRING "")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
