cmake_minimum_required(VERSION 3.16)
project(cvm LANGUAGES C)
include(CTest)
include(cmake/Dependencies.cmake)
option(CVM_FLOAT "Enable native IEEE floating point in the HAL" ON)
if(NOT CVM_FLOAT)
  add_compile_definitions(CVM_NO_FLOAT)
endif()
set(CMAKE_C_STANDARD 90)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -pedantic-errors)
endif()

# Keep all configurations in the same project-level output directories.
set(bin_dir "${PROJECT_SOURCE_DIR}/bin")
set(lib_dir "${PROJECT_SOURCE_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "$<1:${bin_dir}>")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "$<1:${lib_dir}>")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "$<1:${lib_dir}>")
set_property(DIRECTORY APPEND PROPERTY ADDITIONAL_CLEAN_FILES "${bin_dir};${lib_dir}")

# A clean build can remove the output directories without reconfiguring.
add_custom_target(output_dirs ALL
  COMMAND "${CMAKE_COMMAND}" -E make_directory
          "${bin_dir}" "${lib_dir}" "${PROJECT_SOURCE_DIR}/build"
  VERBATIM)
if(WIN32)
  set(driver "${bin_dir}/studio_build.py")
  add_custom_command(OUTPUT "${driver}"
    COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/studio_build.py" "${driver}"
    DEPENDS src/studio_build.py output_dirs VERBATIM)
  add_custom_target(cvmcc ALL DEPENDS "${driver}")
else()
  set(driver "${bin_dir}/cvmcc")
  add_custom_command(OUTPUT "${driver}"
    COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmcc.sh" "${driver}"
    COMMAND chmod +x "${driver}"
    DEPENDS src/cvmcc.sh output_dirs
    VERBATIM)
  add_custom_target(cvmcc ALL DEPENDS "${driver}")
endif()

add_library(cvm_monitor STATIC src/monitor/monitor.c)
add_dependencies(cvm_monitor output_dirs)
target_include_directories(cvm_monitor PUBLIC src)
install(TARGETS cvm_monitor ARCHIVE DESTINATION lib)
install(FILES src/monitor/monitor.h DESTINATION include/cvm/monitor)
add_library(cvm_core STATIC src/core.c)
add_dependencies(cvm_core output_dirs)
target_include_directories(cvm_core PUBLIC src)
add_library(cvm_profile OBJECT src/core.c)
target_compile_definitions(cvm_profile PRIVATE CVM_PROFILE)
target_sources(cvm_core PRIVATE $<TARGET_OBJECTS:cvm_profile>)
add_library(cvm_step OBJECT src/core.c)
target_compile_definitions(cvm_step PRIVATE CVM_STEP)
target_sources(cvm_core PRIVATE $<TARGET_OBJECTS:cvm_step>)
add_library(cvm_hal STATIC src/hal/fixed.c src/hal/floating.c src/hal/hal.c src/hal/events.c src/hal/console.c src/hal/buffer.c
  src/hal/gpio.c src/hal/uart.c src/hal/timer.c src/hal/spi.c src/hal/i2c.c)
add_dependencies(cvm_hal output_dirs)
target_include_directories(cvm_hal PUBLIC src)
if(CVM_FLOAT AND NOT MSVC)
  target_link_libraries(cvm_hal PUBLIC m)
endif()

add_library(cvm_sim STATIC src/sim/i2c.c src/sim/tmp102.c src/sim/emc2101.c src/sim/ssd1306.c)
add_dependencies(cvm_sim output_dirs)
target_include_directories(cvm_sim PUBLIC src)

add_executable(cvmmon src/monitor/hosted.c src/monitor/request.c src/monitor/directory.c src/monitor/store.c src/monitor/loader.c src/monitor/session.c src/monitor/wire.c src/monitor/agent.c src/debugger/agent.c)
target_link_libraries(cvmmon PRIVATE cvm_monitor)
install(TARGETS cvmmon RUNTIME DESTINATION bin)
add_executable(cvmagent src/agent.c src/debugger/agent.c)
target_link_libraries(cvmagent PRIVATE cvm_core)
add_executable(cvmdbg src/dbg.c src/debugger/remote.c src/debugger/source.c src/debugger/values.c src/debugger/expr.c src/debugger/screen.c)
add_executable(cvm src/vm.c)
foreach(runner cvm cvmdbg cvmagent cvmmon)
  target_sources(${runner} PRIVATE platform/linux/sim/sim.c platform/linux/sim/replay.c)
  target_include_directories(${runner} PRIVATE platform/linux/sim)
  target_link_libraries(${runner} PRIVATE cvm_core cvm_hal cvm_sim)
endforeach()
foreach(stage pp scan parse gen)
  add_executable(cvm${stage} src/${stage}.c)
  add_dependencies(cvm${stage} output_dirs)
endforeach()
add_library(cvm_ir STATIC src/ir.c src/opt.c)
add_dependencies(cvm_ir output_dirs)
target_link_libraries(cvmgen PRIVATE cvm_ir)
add_executable(cvmbasic src/basic.c)
target_link_libraries(cvmbasic PRIVATE cvm_ir)
add_executable(cvmld src/link.c)
add_dependencies(cvmld output_dirs)
add_dependencies(cvmcc cvmpp cvmscan cvmparse cvmgen cvmbasic cvmld)

if(BUILD_TESTING)
  add_subdirectory(tests EXCLUDE_FROM_ALL)

  # Include new test helpers automatically. Scripted tests also launch the
  # compiler, runner, debugger and agent, even in a fresh build tree.
  get_property(test_targets DIRECTORY tests PROPERTY BUILDSYSTEM_TARGETS)
  add_custom_target(test-binaries)
  add_dependencies(test-binaries cvmcc cvm cvmdbg cvmagent cvmmon ${test_targets})
  add_custom_target(check
    COMMAND "${CMAKE_CTEST_COMMAND}" -C "$<CONFIG>" --output-on-failure
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    USES_TERMINAL
    VERBATIM)
  add_dependencies(check test-binaries)
endif()

add_executable(cvmbench EXCLUDE_FROM_ALL benchmarks/runner.c)
target_link_libraries(cvmbench PRIVATE cvm_core cvm_hal)
add_custom_target(benchmark
  COMMAND sh benchmarks/run.sh
  DEPENDS cvmcc cvm cvmbench
  WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
  VERBATIM)
if(Python3_Interpreter_FOUND)
  add_custom_target(benchmark-python
    COMMAND "${Python3_EXECUTABLE}" benchmarks/compare_python.py
    DEPENDS cvmcc cvmbench
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    VERBATIM)
endif()

# Keep target headers out of the native compiler's include search path.
install(TARGETS cvm cvmdbg cvmagent cvmpp cvmscan cvmparse cvmgen cvmbasic cvmld
        RUNTIME DESTINATION bin)
if(NOT WIN32)
  install(PROGRAMS src/cvmcc.sh DESTINATION bin RENAME cvmcc)
endif()
install(FILES src/sim/i2c.h src/sim/tmp102.h src/sim/emc2101.h src/sim/ssd1306.h DESTINATION include/cvm/sim)
install(TARGETS cvm_core cvm_hal cvm_sim cvm_ir ARCHIVE DESTINATION lib)
install(FILES sdk.json DESTINATION share/cvm)
install(DIRECTORY include/ DESTINATION share/cvm/include)
install(DIRECTORY examples/simulation/ DESTINATION share/cvm/examples/simulation)
install(FILES libraries/emc2101/device.json DESTINATION share/cvm/libraries/emc2101)
install(FILES libraries/tmp102/device.json DESTINATION share/cvm/libraries/tmp102)
install(FILES examples/peripherals/aht30.c examples/peripherals/temperature.c examples/peripherals/tmp102.c DESTINATION share/cvm/examples/peripherals)
install(FILES src/cvm_ir.h src/tool_version.h src/checksum.h src/cvm.h src/debug.h src/profile.h src/isa.h include/cvm_version.h include/cvm_stream.h include/cvm_devices.h
        DESTINATION include/cvm)
install(FILES src/hal/hal.h src/hal/events.h DESTINATION include/cvm/hal)
install(FILES LICENSE DESTINATION share/doc/cvm)
install(DIRECTORY docs/ DESTINATION share/doc/cvm FILES_MATCHING PATTERN "*.md" PATTERN "studio-*.png")

# Keep the optional site independent of the ordinary build and installation.
add_custom_target(docs
  COMMAND sh scripts/build-docs
  WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
  VERBATIM)

file(GLOB math_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/libraries/math/*.c")
list(APPEND math_sources "${PROJECT_SOURCE_DIR}/src/runtime/errno.c")
file(GLOB fixed_headers CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/libraries/fixed/*.h")
file(GLOB fixed_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/libraries/fixed/*.c")
file(GLOB guest_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/runtime/*.c")
file(GLOB guest_headers CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/*.h")
if(WIN32)
  # Studio builds from native stages and needs no POSIX command interpreter.
  foreach(name guest fixed fixed_hal m peripherals)
    if(name STREQUAL "guest")
      set(units ${guest_sources})
    elseif(name STREQUAL "m")
      set(units ${math_sources})
    elseif(name STREQUAL "fixed" OR name STREQUAL "fixed_hal")
      set(units ${fixed_sources})
    else()
      set(units libraries/aht30/aht30.c libraries/tmp102/tmp102.c libraries/emc2101/emc2101.c libraries/peripherals_version.c libraries/ssd1306/ssd1306.c libraries/ssd1306/graphics.c libraries/ssd1306/check_frame.c)
    endif()
    add_custom_target(${name}_library ALL
      COMMAND "${CMAKE_COMMAND}" -E env "CVM_FLOAT=$<IF:$<BOOL:${CVM_FLOAT}>,ON,OFF>"
              "${Python3_EXECUTABLE}" "${driver}" --archive "${lib_dir}/lib${name}.cva" ${units}
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" DEPENDS cvmcc VERBATIM)
    install(FILES "${lib_dir}/lib${name}.cva" DESTINATION lib)
  endforeach()
  install(FILES src/studio_build.py DESTINATION bin)
else()
  add_custom_target(cvmar ALL
    COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmar.sh" "${bin_dir}/cvmar"
    COMMAND chmod +x "${bin_dir}/cvmar"
    DEPENDS output_dirs
    VERBATIM)
  add_dependencies(cvmcc cvmar cvm)
  install(PROGRAMS src/cvmar.sh DESTINATION bin RENAME cvmar)

  # Execute the just-built compiler only on hosts that can run it.
  if(NOT CMAKE_CROSSCOMPILING)
    foreach(name fixed fixed_hal)
      add_custom_command(OUTPUT "${lib_dir}/lib${name}.cva"
        COMMAND sh scripts/fixed-library ${name}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        DEPENDS cvmcc "${driver}" cvmpp cvmscan cvmparse cvmgen cvmar
                scripts/fixed-library src/cvmar.sh ${fixed_sources} ${guest_headers}
                ${fixed_headers}
        VERBATIM)
      add_custom_target(${name}_library ALL DEPENDS "${lib_dir}/lib${name}.cva")
      if(BUILD_TESTING)
        add_dependencies(test-binaries ${name}_library)
      endif()
      install(FILES "${lib_dir}/lib${name}.cva" DESTINATION lib)
    endforeach()
    add_custom_command(OUTPUT "${lib_dir}/libm.cva"
      COMMAND sh scripts/math-library
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
      DEPENDS cvmcc "${driver}" cvmpp cvmscan cvmparse cvmgen cvmar
              scripts/math-library src/cvmar.sh ${math_sources} ${guest_headers}
              libraries/math/internal.h
      VERBATIM)
    add_custom_target(math_library ALL DEPENDS "${lib_dir}/libm.cva")
    if(BUILD_TESTING)
      add_dependencies(test-binaries math_library)
    endif()
    install(FILES "${lib_dir}/libm.cva" DESTINATION lib)
    add_custom_command(OUTPUT "${lib_dir}/libguest.cva"
      COMMAND "${CMAKE_COMMAND}" -E env "CVM_FLOAT=$<IF:$<BOOL:${CVM_FLOAT}>,ON,OFF>" sh scripts/guest-library
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
      DEPENDS cvmcc "${driver}" cvmpp cvmscan cvmparse cvmgen
              scripts/guest-library src/cvmar.sh ${guest_sources} ${guest_headers}
              include/ctype.h include/string.h include/stddef.h
      VERBATIM)
    add_custom_target(guest_library ALL DEPENDS "${lib_dir}/libguest.cva")
    if(TARGET benchmark-python)
      add_dependencies(benchmark-python guest_library)
    endif()
    if(BUILD_TESTING)
      add_dependencies(test-binaries guest_library)
    endif()
    add_custom_command(OUTPUT "${lib_dir}/libperipherals.cva"
      COMMAND sh scripts/peripheral-library
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
      DEPENDS cvmcc "${driver}" cvmpp cvmscan cvmparse cvmgen
              scripts/peripheral-library include/cvm_version.h include/cvm_libraries.h src/cvmar.sh libraries/emc2101/emc2101.c libraries/peripherals_version.c
              libraries/ssd1306/ssd1306.c include/displays/ssd1306.h
              libraries/ssd1306/graphics.c libraries/ssd1306/check_frame.c libraries/ssd1306/fonts.h include/displays/graphics.h
              libraries/aht30/aht30.c include/sensors/aht30.h include/hal/timer.h
              libraries/tmp102/tmp102.c include/sensors/tmp102.h
              include/sensors/emc2101.h include/hal/i2c.h include/cvm_devices.h
      VERBATIM)
    add_custom_target(peripheral_library ALL DEPENDS "${lib_dir}/libperipherals.cva")
    if(BUILD_TESTING)
      add_dependencies(test-binaries peripheral_library)
    endif()
    install(FILES "${lib_dir}/libguest.cva" "${lib_dir}/libperipherals.cva" DESTINATION lib)
  endif()
endif()

# Studio is optional at runtime. Building the native SDK does not import Tk.
file(GLOB studio_modules CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/studio_*.py")
list(REMOVE_ITEM studio_modules "${PROJECT_SOURCE_DIR}/src/studio_build.py")
list(APPEND studio_modules "${PROJECT_SOURCE_DIR}/src/cvmproject.py")
add_custom_target(cvmlab ALL
  COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmrepl.py" "${bin_dir}/cvmrepl"
  COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmctl.py" "${bin_dir}/cvmctl"
  COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmpack.py" "${bin_dir}/cvmpack"
  COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmlab.py" "${bin_dir}/cvmlab"
  COMMAND "${CMAKE_COMMAND}" -E copy "${PROJECT_SOURCE_DIR}/src/cvmstudio.py" "${bin_dir}/cvmstudio"
  COMMAND "${CMAKE_COMMAND}" -E copy ${studio_modules} "${bin_dir}"
  DEPENDS output_dirs src/cvmlab.py src/cvmstudio.py ${studio_modules} VERBATIM)
if(BUILD_TESTING)
  add_dependencies(test-binaries cvmlab)
endif()
install(PROGRAMS src/cvmpack.py DESTINATION bin RENAME cvmpack)
install(PROGRAMS src/cvmrepl.py DESTINATION bin RENAME cvmrepl)
install(PROGRAMS src/cvmctl.py DESTINATION bin RENAME cvmctl)
install(PROGRAMS src/cvmlab.py DESTINATION bin RENAME cvmlab)
install(FILES libraries/ssd1306/device.json DESTINATION share/cvm/libraries/ssd1306)
install(PROGRAMS src/cvmstudio.py DESTINATION bin RENAME cvmstudio)
install(FILES ${studio_modules} DESTINATION bin)
install(DIRECTORY examples/basic examples/counter examples/desktop examples/libc examples/fixed examples/float
        DESTINATION share/cvm/examples
        PATTERN ".cvmstudio" EXCLUDE PATTERN ".cvmbench" EXCLUDE PATTERN "build" EXCLUDE)
install(FILES examples/hal/events.c DESTINATION share/cvm/examples/hal)
install(DIRECTORY themes DESTINATION share/cvm)

if(UNIX AND TARGET fixed_library)
  if(Python3_Interpreter_FOUND)
    add_custom_target(benchmark-numeric
      COMMAND "${Python3_EXECUTABLE}" benchmarks/compare_numeric.py
      DEPENDS cvmcc cvm cvmbench fixed_library fixed_hal_library math_library
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
      VERBATIM)
  endif()
  if(BUILD_TESTING)
    add_dependencies(test-binaries cvmbench)
  endif()
  add_custom_target(benchmark-fixed
    COMMAND sh benchmarks/run-fixed.sh
    DEPENDS cvmcc cvm cvmbench fixed_library
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    VERBATIM)
endif()

# Opt in only. A desktop configuration never imports the SDK or downloads tools.
set(pico_options "")
foreach(path PICO_SDK_PATH PICO_TOOLCHAIN_PATH PICO_TINYUSB_PATH PICOTOOL_FETCH_FROM_GIT_PATH)
  if(${path})
    list(APPEND pico_options "-D${path}:PATH=${${path}}")
  endif()
endforeach()
add_custom_target(pico2
  COMMAND "${CMAKE_COMMAND}" -S "${PROJECT_SOURCE_DIR}/platform/pico2"
          -B "${PROJECT_BINARY_DIR}/pico2" -DCMAKE_BUILD_TYPE=Release ${pico_options}
  COMMAND "${CMAKE_COMMAND}" --build "${PROJECT_BINARY_DIR}/pico2" --config Release --parallel 4
  USES_TERMINAL VERBATIM)

set(PICO_RISCV_TOOLCHAIN_PATH "$ENV{PICO_RISCV_TOOLCHAIN_PATH}" CACHE PATH "Pico RISC-V GCC root")
list(FILTER pico_options EXCLUDE REGEX "^-DPICO_TOOLCHAIN_PATH:")
add_custom_target(pico2-riscv
  COMMAND "${CMAKE_COMMAND}" -S "${PROJECT_SOURCE_DIR}/platform/pico2"
          -B "${PROJECT_BINARY_DIR}/pico2-riscv" -DCMAKE_BUILD_TYPE=Release
          -DPICO_PLATFORM=rp2350-riscv "-DPICO_TOOLCHAIN_PATH:PATH=${PICO_RISCV_TOOLCHAIN_PATH}" ${pico_options}
  COMMAND "${CMAKE_COMMAND}" --build "${PROJECT_BINARY_DIR}/pico2-riscv" --config Release --parallel 4
  USES_TERMINAL VERBATIM)

cvm_summary()
