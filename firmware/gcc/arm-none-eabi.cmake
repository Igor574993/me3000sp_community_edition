# SPDX-License-Identifier: 0BSD
# CMake toolchain file: Arm GNU Toolchain (arm-none-eabi-gcc) for the LPC1768 (Cortex-M3).
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR cortex-m3)

find_program(ARM_GCC_EXE arm-none-eabi-gcc HINTS ENV ARM_GCC_BIN
             "C:/Program Files (x86)/Arm GNU Toolchain arm-none-eabi/14.2 rel1/bin")
get_filename_component(ARM_GCC_DEFAULT_BIN "${ARM_GCC_EXE}" DIRECTORY)
set(ARM_GCC_BIN "${ARM_GCC_DEFAULT_BIN}" CACHE PATH "bin directory of the Arm GNU Toolchain")
set(_exe "")
if(CMAKE_HOST_WIN32)
  set(_exe ".exe")
endif()
set(CMAKE_C_COMPILER   "${ARM_GCC_BIN}/arm-none-eabi-gcc${_exe}")
set(CMAKE_ASM_COMPILER "${ARM_GCC_BIN}/arm-none-eabi-gcc${_exe}")
set(CMAKE_OBJCOPY      "${ARM_GCC_BIN}/arm-none-eabi-objcopy${_exe}")
set(CMAKE_SIZE         "${ARM_GCC_BIN}/arm-none-eabi-size${_exe}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
