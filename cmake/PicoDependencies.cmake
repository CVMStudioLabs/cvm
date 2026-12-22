# Shared by the desktop inventory and the standalone firmware preflight.
# No SDK imports or cross-compiler selection in the desktop project.
# scripts/setup --clean discards every CMake cache. Resolve paths again
# from explicit settings, the environment or the documented user install.
foreach(path PICO_SDK_PATH PICO_TOOLCHAIN_PATH PICO_TINYUSB_PATH)
  if(NOT ${path} AND DEFINED ENV{${path}})
    set(${path} "$ENV{${path}}")
  endif()
endforeach()
if(NOT "$ENV{HOME}" STREQUAL "")
  set(cvm_pico_home "$ENV{HOME}/.local/opt/cvm-pico2")
  if(NOT PICO_SDK_PATH AND IS_DIRECTORY "${cvm_pico_home}/pico-sdk")
    set(PICO_SDK_PATH "${cvm_pico_home}/pico-sdk")
  endif()
  set(cvm_arm_root "${cvm_pico_home}/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi")
  if(NOT PICO_TOOLCHAIN_PATH AND IS_DIRECTORY "${cvm_arm_root}/bin")
    set(PICO_TOOLCHAIN_PATH "${cvm_arm_root}")
  endif()
endif()

function(cvm_pico_dependencies required)
  set(missing "")
  set(sdk "${PICO_SDK_PATH}")
  set(usb "${PICO_TINYUSB_PATH}")
  if(NOT usb)
    set(usb "${sdk}/lib/tinyusb")
  endif()
  if(NOT EXISTS "${sdk}/external/pico_sdk_import.cmake" OR
     NOT EXISTS "${sdk}/pico_sdk_init.cmake")
    list(APPEND missing "Set PICO_SDK_PATH to a Pico SDK checkout (tested with 2.2.0).")
    set(sdk "Missing")
  endif()
  if(NOT IS_DIRECTORY "${usb}/hw/bsp/rp2040" OR
     NOT EXISTS "${usb}/src/tusb.h" OR NOT EXISTS "${usb}/src/device/usbd.c")
    list(APPEND missing "Initialize TinyUSB with git -C <sdk> submodule update --init lib/tinyusb.")
    set(usb "Missing")
  endif()

  set(tools "")
  foreach(tool gcc g++ objcopy objdump)
    # Avoid keeping an obsolete result after a toolchain or PATH change.
    unset(cvm_arm_tool CACHE)
    find_program(cvm_arm_tool NAMES arm-none-eabi-${tool}
      HINTS "${PICO_TOOLCHAIN_PATH}"
      PATH_SUFFIXES bin NO_CMAKE_FIND_ROOT_PATH)
    if(NOT cvm_arm_tool)
      list(APPEND tools "arm-none-eabi-${tool}")
    elseif(tool STREQUAL "gcc")
      set(compiler "${cvm_arm_tool}")
    endif()
  endforeach()
  unset(cvm_arm_tool CACHE)
  if(tools)
    list(JOIN tools ", " names)
    list(APPEND missing "Install Arm GNU bare-metal tools (${names}) on PATH or set PICO_TOOLCHAIN_PATH.")
    set(compiler "Missing ${names}")
  endif()
  if(compiler AND NOT tools)
    # A GCC package built for picolibc may have the right executable names
    # but lack the specs used by pico_runtime at link time.
    execute_process(COMMAND "${compiler}" -mcpu=cortex-m33 -mthumb
      -mfloat-abi=softfp -print-file-name=nosys.specs
      RESULT_VARIABLE status OUTPUT_VARIABLE specs
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
    if(NOT status STREQUAL "0" OR NOT EXISTS "${specs}")
      list(APPEND missing "Install Arm GNU with newlib (nosys.specs missing).")
      string(APPEND compiler " (missing nosys.specs)")
    endif()
  endif()
  message(STATUS "  ARM toolchain      ${compiler}")
  message(STATUS "  Pico SDK           ${sdk}")
  message(STATUS "  TinyUSB            ${usb}")
  if(missing)
    list(JOIN missing "\n  " fixes)
    if(required)
      message(FATAL_ERROR "Pico 2 firmware dependencies missing.\n  ${fixes}\nSee docs/pico2.md under Cross-build.")
    endif()
    message(STATUS "  Pico 2 firmware    Unavailable")
    set(cvm_pico_warning "Optional Pico 2 firmware build unavailable. Desktop builds, simulation and prebuilt firmware still work.\nFor a custom monitor see docs/pico2.md under Clean setup. On x86-64 Linux, exit the project shell and run ./scripts/setup --install-pico2 release from the repository root.\n  ${fixes}" PARENT_SCOPE)
  else()
    message(STATUS "  Pico 2 firmware    Prerequisites found")
  endif()
endfunction()
