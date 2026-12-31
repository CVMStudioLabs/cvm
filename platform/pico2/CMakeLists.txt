cmake_minimum_required(VERSION 3.16)
set(PICO_BOARD pico2 CACHE STRING "Non-wireless Raspberry Pi Pico 2")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Pico 2 processor (rp2350-arm-s or rp2350-riscv)")
if(NOT PICO_BOARD STREQUAL "pico2" OR NOT PICO_PLATFORM MATCHES "^rp2350-(arm-s|riscv)$")
  message(FATAL_ERROR "This monitor requires pico2 and rp2350-arm-s or rp2350-riscv")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/PicoDependencies.cmake")
cvm_pico_dependencies(TRUE)
# Keep the SDK's downloaded host utility with the user-local SDK.
if(cvm_pico_home AND PICO_SDK_PATH STREQUAL "${cvm_pico_home}/pico-sdk"
   AND NOT PICOTOOL_FETCH_FROM_GIT_PATH AND NOT DEFINED ENV{PICOTOOL_FETCH_FROM_GIT_PATH})
  set(PICOTOOL_FETCH_FROM_GIT_PATH "${cvm_pico_home}/picotool-cache")
endif()
if(PICO_PLATFORM STREQUAL "rp2350-riscv")
  set(PICO_GCC_TRIPLE riscv32-pico-elf CACHE STRING "Pico RISC-V compiler prefix")
endif()
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")
project(cvm_pico2 C CXX ASM)
pico_sdk_init()
set(root "${CMAKE_CURRENT_LIST_DIR}/../..")
set(src "${root}/src")
set(mon "${src}/monitor")
if(PICO_PLATFORM STREQUAL "rp2350-riscv")
  set(app cvmmon-pico2-riscv)
else()
  set(app cvmmon-pico2-arm)
endif()
add_executable(${app} main.c endpoint.c delay.c io.c scan.c board.c flash.c
  ${src}/debugger/agent.c ${src}/core.c ${mon}/monitor.c ${mon}/request.c ${mon}/directory.c
  ${mon}/loader.c ${mon}/session.c ${mon}/wire.c
  ${src}/hal/hal.c ${src}/hal/timer.c ${src}/hal/i2c.c
  ${src}/hal/fixed.c ${src}/hal/floating.c)
set_source_files_properties(${src}/core.c PROPERTIES COMPILE_OPTIONS "-std=c90;-pedantic-errors")
target_compile_options(${app} PRIVATE -g -fstack-usage)
target_include_directories(${app} PRIVATE ${src} ${mon} ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(${app} PRIVATE CVM_STEP CVM_PICO2 PICO_STACK_SIZE=4096
  PICO_STDIO_USB_DEFAULT_CRLF=0 PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0
  PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=0)
target_link_libraries(${app} PRIVATE pico_stdlib hardware_i2c hardware_flash)
if(PICO_PLATFORM STREQUAL "rp2350-riscv")
  target_link_libraries(${app} PRIVATE m)
  # Keep ENTER's small register clears as word stores. Calling newlib
  # memset here makes recursive workloads sensitive to flash layout.
  set_property(SOURCE ${src}/core.c APPEND PROPERTY COMPILE_OPTIONS
    -fno-tree-loop-distribute-patterns)
endif()
set_target_properties(${app} PROPERTIES LINKER_LANGUAGE C)
set(CMAKE_CXX_IMPLICIT_LINK_LIBRARIES "")
pico_enable_stdio_usb(${app} 1)
pico_enable_stdio_uart(${app} 0)
pico_add_extra_outputs(${app})
add_custom_target(copy_uf2 ALL DEPENDS ${app}
  COMMAND ${CMAKE_COMMAND} "-DIMAGE=${CMAKE_CURRENT_BINARY_DIR}/${app}.bin" -P "${CMAKE_CURRENT_LIST_DIR}/check.cmake"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${root}/bin"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/${app}.uf2" "${root}/bin/")
