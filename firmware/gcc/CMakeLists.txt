# SPDX-License-Identifier: 0BSD
# Free-toolchain build of the ME3000SP application image (see README.md in this directory).
#
#   cmake -S gcc -B gcc/build/cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=<full path>/gcc/arm-none-eabi.cmake
#   cmake --build gcc/build/cmake          -> me3k.elf, ARM.bin (load at 0x18000), me3k.map
#
# The same image as tools\gccbuild.py --opt Og --link (the build the releases use): same sources in
# the same link order, the code-generating flags, the linker script; the Community Edition's files
# with -fmerge-constants and their text sections unmerged (tools/gcc_launch.py). Not here: the
# warning options of gccbuild.py. Build options: -DME3K_DEFINES="CE_SOFT_LOG;CE_CAN_MONITOR".
cmake_minimum_required(VERSION 3.20)
project(me3k C ASM)

set(RE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(ME3K_OPT "-Og" CACHE STRING "optimisation level (-O0 does not fit the flash)")
set(ME3K_LAYOUT "islands" CACHE STRING "islands: keep the busy delays and the LCD bus cycle as Sofar's code; plain: GCC code only")
set(ME3K_DEFINES "" CACHE STRING "build options, as gccbuild.py --define (a list: A;B)")
find_package(Python3 REQUIRED COMPONENTS Interpreter)     # or -DPython3_EXECUTABLE=...
set(PYTHON ${Python3_EXECUTABLE})
# unmerge after -fmerge-constants; a launcher given with -DCMAKE_C_COMPILER_LAUNCHER runs inside it
set(CMAKE_C_COMPILER_LAUNCHER ${PYTHON} ${RE}/tools/gcc_launch.py ${CMAKE_C_COMPILER_LAUNCHER})

# generated data side (from the original ARM.bin + config/symbols.txt)
set(GEN ${CMAKE_CURRENT_SOURCE_DIR}/gen)
set(GEN_FILES ${GEN}/vectors.S ${GEN}/const.S ${GEN}/ramdata.S ${GEN}/islands.S ${GEN}/symbols.ld
              ${GEN}/init_sections.ld ${GEN}/${ME3K_LAYOUT}/layout_memory.ld ${GEN}/${ME3K_LAYOUT}/layout_text.ld ${GEN}/${ME3K_LAYOUT}/layout_alias.ld)
add_custom_command(OUTPUT ${GEN_FILES}
                   COMMAND ${PYTHON} ${RE}/tools/gcc_gen.py
                   DEPENDS ${RE}/tools/gcc_gen.py ${RE}/config/symbols.txt
                   WORKING_DIRECTORY ${RE}
                   COMMENT "gcc_gen.py: vectors, constant data, RAM init, pinned symbols")

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS ${RE}/src/*.c)
# link order: alphabetical, a renamed file sorted by its former name (link_order.txt, same rule as
# tools/gccbuild.py), so that its code keeps its place in the image
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/link_order.txt LINK_ORDER REGEX "^[^# ]")
set(APP_KEYED)
foreach(src ${APP_SOURCES})
  file(RELATIVE_PATH rel ${RE} ${src})
  set(key ${rel})
  foreach(line ${LINK_ORDER})
    if(line MATCHES "^([^ \t]+)[ \t]+([^ \t]+)")
      if(CMAKE_MATCH_1 STREQUAL rel)
        set(key ${CMAKE_MATCH_2})
      endif()
    endif()
  endforeach()
  list(APPEND APP_KEYED "${key}|${src}")
endforeach()
list(SORT APP_KEYED CASE INSENSITIVE)                     # as Python sorts Windows paths
set(APP_SOURCES)
foreach(k ${APP_KEYED})
  string(REGEX REPLACE "^[^|]*\\|" "" src ${k})
  list(APPEND APP_SOURCES ${src})
endforeach()
# then gcc/port: the C files, then the assembly; then gcc/gen sorted (gccbuild.sources)
file(GLOB PORT_C CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/port/*.c)
file(GLOB PORT_S CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/port/*.S)
list(SORT PORT_C CASE INSENSITIVE)
list(SORT PORT_S CASE INSENSITIVE)
set(PORT_SOURCES ${PORT_C} ${PORT_S})
set(GEN_SOURCES ${GEN}/const.S ${GEN}/ramdata.S ${GEN}/vectors.S)
set(LAYOUT_LINK -Wl,--enable-non-contiguous-regions)
set(ISLAND_SOURCES)
if(ME3K_LAYOUT STREQUAL "islands")
  # the island copies are linked first and win over the GCC definitions of the same functions
  set(ISLAND_SOURCES ${GEN}/islands.S)
  list(APPEND LAYOUT_LINK -Wl,--allow-multiple-definition)
endif()

add_executable(me3k.elf ${ISLAND_SOURCES} ${APP_SOURCES} ${PORT_SOURCES} ${GEN_SOURCES})
# The Community Edition's own files are new code, not decompiled: build them for size
# (a source option comes after the target options, so it wins). Same rule as tools/gccbuild.py.
file(GLOB CE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/port/ce_*.c)
if(ME3K_OPT STREQUAL "-O0")
  set_source_files_properties(${CE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fmerge-constants")
else()
  set_source_files_properties(${CE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fmerge-constants;-Os")
  # selected non-critical files of the recovered source, see size_opt.txt (same list as gccbuild.py)
  file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/size_opt.txt SIZE_OPT_NAMES REGEX "^[^# ]")
  foreach(n ${SIZE_OPT_NAMES})
    set_source_files_properties(${RE}/src/app/${n} PROPERTIES COMPILE_OPTIONS "-Os")
  endforeach()
endif()
target_include_directories(me3k.elf PRIVATE ${RE}/include ${RE}/include/nxp)
target_compile_definitions(me3k.elf PRIVATE __MICROLIB ${ME3K_DEFINES})
target_compile_options(me3k.elf PRIVATE
    -mcpu=cortex-m3 -mthumb ${ME3K_OPT} -g
    $<$<COMPILE_LANGUAGE:C>:-std=gnu99 -fpermissive -include ${CMAKE_CURRENT_SOURCE_DIR}/compat.h>
    -ffunction-sections -fdata-sections -fno-common -fno-strict-aliasing
    -fno-delete-null-pointer-checks -fwrapv -fno-merge-constants -fno-aggressive-loop-optimizations
    -ftrivial-auto-var-init=zero
    -Wno-unknown-pragmas -Wno-builtin-declaration-mismatch)
target_link_options(me3k.elf PRIVATE
    -mcpu=cortex-m3 -mthumb -nostartfiles -specs=nano.specs -specs=nosys.specs
    -L${GEN}/${ME3K_LAYOUT} -L${CMAKE_CURRENT_SOURCE_DIR} -T${CMAKE_CURRENT_SOURCE_DIR}/me3k.ld ${LAYOUT_LINK}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/me3k.map -Wl,--no-warn-rwx-segments -Wl,--gc-sections)
target_link_libraries(me3k.elf PRIVATE -Wl,--start-group c m gcc nosys -Wl,--end-group)
set_target_properties(me3k.elf PROPERTIES LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/me3k.ld;${GEN}/symbols.ld;${GEN}/init_sections.ld;${GEN}/${ME3K_LAYOUT}/layout_memory.ld;${GEN}/${ME3K_LAYOUT}/layout_text.ld;${GEN}/${ME3K_LAYOUT}/layout_alias.ld")

add_custom_command(TARGET me3k.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary --gap-fill 0xFF me3k.elf ARM.bin
    COMMAND ${PYTHON} ${RE}/tools/elfsym.py me3k.elf ARM.sym ${CMAKE_NM}
    COMMAND ${PYTHON} ${RE}/tools/bin2hex.py ARM.bin ARM.hex
    COMMAND ${CMAKE_SIZE} me3k.elf
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "ARM.bin")
