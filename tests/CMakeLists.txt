# Generate one dispatcher per group from the named C cases. No test framework.
foreach(group alu compact memory control image io host hal board events)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/unit/${group}.c")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
  set(target "unit_${group}")
  set(dispatcher "#include \"${group}.c\"\nint main(int argc, char **argv) {\n  if(argc != 2 && argc != 3) return 2;\n  stepping = argc == 3;\n  reset();\n")
  file(STRINGS "${source}" cases REGEX "^(CASE|ALU|ERROR_CASE)\\(")
  foreach(line IN LISTS cases)
    string(REGEX MATCH "^[A-Z_]+\\(([a-z0-9_]+)" matched "${line}")
    set(name "${CMAKE_MATCH_1}")
    string(APPEND dispatcher "  if(!strcmp(argv[1], \"${name}\")) return ${name}();\n")
    add_test(NAME step.${group}.${name} COMMAND ${target} ${name} step)
    set_tests_properties(step.${group}.${name} PROPERTIES LABELS "vm;debugger;step;${group}" TIMEOUT 5)
    add_test(NAME unit.${group}.${name} COMMAND ${target} ${name})
    set_tests_properties(unit.${group}.${name} PROPERTIES LABELS "vm;unit;${group}" TIMEOUT 5)
  endforeach()
  string(APPEND dispatcher "  return 2;\n}\n")
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${target}.c" CONTENT "${dispatcher}")
  add_executable(${target} "${CMAKE_CURRENT_BINARY_DIR}/${target}.c")
  target_include_directories(${target} PRIVATE unit)
  target_link_libraries(${target} PRIVATE cvm_core)
endforeach()

# Every driver invocation owns its image and files, even under ctest -j.
function(program name expected)
  cmake_parse_arguments(P "" "OUTPUT;INPUT;TRAP;REJECT" "SOURCES" ${ARGN})
  set(kind functional)
  set(files "${PROJECT_SOURCE_DIR}/examples/vm/${name}.c")
  if(P_TRAP)
    set(kind trap)
    set(files "${CMAKE_CURRENT_SOURCE_DIR}/traps/${name}.c")
  elseif(P_REJECT)
    set(kind diagnostic)
    set(files "${CMAKE_CURRENT_SOURCE_DIR}/invalid/${name}.c")
  elseif(P_SOURCES)
    set(files ${P_SOURCES})
  endif()
  set(levels O2)
  if(NOT P_REJECT)
    list(APPEND levels O0 O1)
  endif()
  foreach(level IN LISTS levels)
    set(test "${kind}.${name}")
    if(level STREQUAL O2)
      set(flag "")
    else()
      set(flag "-${level}")
      string(APPEND test ".${level}")
    endif()
    add_test(NAME "${test}" COMMAND "${CMAKE_COMMAND}"
      "-Dcompiler=${driver}" "-Dbin=$<TARGET_FILE_DIR:cvmpp>" "-Dflag=${flag}"
      "-Dvm=$<TARGET_FILE:cvm>" "-Dsources=${files}"
      "-Dwork=${CMAKE_CURRENT_BINARY_DIR}/runs/${test}"
      "-Dexpected=${expected}" "-Doutput=${P_OUTPUT}" "-Dinput=${P_INPUT}"
      "-Dtrap=${P_TRAP}" "-Dreject=${P_REJECT}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/program.cmake")
    set_tests_properties("${test}" PROPERTIES LABELS "vm;${kind};${level}" TIMEOUT 10)
  endforeach()
endfunction()

program(shift_type 1)
program(pointer_sum 1)
program(unary_width 1)
program(unsigned_negate 1)
program(reverse_index 1)
program(direct_calls 25)
program(wide_operand 0)
program(integer_wrap 0)
program(high_bit 0)
program(signed_division 0)
program(unsigned_division 0)
program(bit_mask 4)
program(sign_extend 0)
program(zero_extend 0)
program(narrow_assignment 2)
program(pointer_stride 13)
program(pointer_write 73)
program(little_endian 0)
program(array_zero 15)
program(matrix 6)
program(static_local 42)
program(global_zero 0)
program(local_string 0 OUTPUT "bat\n")
program(escape_sequences 0 OUTPUT "A\tB\nCA\n")
program(echo 0 INPUT "hello!\n" OUTPUT "hello!\n")
program(eof 0)
program(string_pointer 0 OUTPUT "ready\n")
program(short_and 0)
program(short_or 0)
program(conditional 33)
program(sizeof_side_effect 11)
program(for_continue 6)
program(do_while 1)
program(switch_fallthrough 4)
program(jump_label 0)
program(nested_calls 22)
program(recursive_local 21)
program(shadow 7)
program(exit_byte 52)
program(exit_125 125)
program(negative_exit 255)
program(byte_return 0)
program(array_argument 14)
program(record_layout 0)
program(pointer_table 0 OUTPUT "green\n")
program(target_layout 13)
program(recursion 144)
program(globals 1 OUTPUT "anana\n")
program(short_circuit 18)
program(indirect 84)
program(signed 120)
program(struct_copy 32)
program(switch 0 INPUT "abcabz\n" OUTPUT "XcXz\n")
program(port 0)
program(primes 0 SOURCES "${PROJECT_SOURCE_DIR}/examples/primes.c"
        OUTPUT "Primes through 50\n2\n3\n5\n7\n11\n13\n17\n19\n23\n29\n31\n37\n41\n43\n47\n")
program(counter 0 SOURCES "${PROJECT_SOURCE_DIR}/examples/counter/main.c"
                          "${PROJECT_SOURCE_DIR}/examples/counter/counter.c"
        OUTPUT "counter ok\n")
program(divide_zero 125 TRAP "division by zero")
program(remainder_zero 125 TRAP "division by zero")
program(shift 125 TRAP "invalid shift")
program(null_load 125 TRAP "invalid memory access")
program(null_store 125 TRAP "invalid memory access")
program(recursion_limit 125 TRAP "call stack exhausted")
program(expression 1 REJECT "expected expression")
program(main_args 1 REJECT "expected int main(void)")
program(missing_return 1 REJECT "missing return value")
program(floating_point 1 REJECT "invalid floating type")
program(fp_operator 1 REJECT "invalid floating operator")
if(CVM_FLOAT)
  foreach(case binary32 binary64 comparison calls aggregate variadic casts limits rounding_steps)
    program(fp_${case} 0 SOURCES "${PROJECT_SOURCE_DIR}/examples/float/${case}.c")
  endforeach()
  foreach(case trig hyperbolic exponential parts rounding domain)
    program(math_${case} 0 SOURCES "${PROJECT_SOURCE_DIR}/examples/float/${case}.c" -lm)
  endforeach()
  foreach(case format scan decimal)
    program(fp_${case} 0 SOURCES "${PROJECT_SOURCE_DIR}/examples/float/${case}.c" -lguest -lm)
  endforeach()
  program(fp_hypotenuse 0 OUTPUT "Length = 5.00\n" SOURCES "${PROJECT_SOURCE_DIR}/examples/float/hypotenuse.c" -lm -lguest)
  program(decimal_format 125 TRAP "native call failed")
  program(math_bounds 125 TRAP "native call failed")
  program(fp_bounds 125 TRAP "native call failed")
  program(fp_overflow 125 TRAP "native call failed")
endif()

# Exercise a real linked image stored in read-only memory with tiny VM buffers.
set(counter "${PROJECT_SOURCE_DIR}/examples/counter")
add_custom_command(OUTPUT counter.inc
  COMMAND "${CMAKE_COMMAND}" -E env "CVM_BINDIR=$<TARGET_FILE_DIR:cvmpp>"
    "${driver}" "${counter}/main.c" "${counter}/counter.c" -o embedded.cvm
  COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake"
  DEPENDS cvmcc cvmpp cvmscan cvmparse cvmgen cvmld "${driver}"
    "${counter}/main.c" "${counter}/counter.c" "${counter}/counter.h"
    "${PROJECT_SOURCE_DIR}/include/stdio.h" "${PROJECT_SOURCE_DIR}/include/stddef.h"
    embed.cmake
  VERBATIM)
add_executable(vm_embedded embedded.c counter.inc)
target_include_directories(vm_embedded PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(vm_embedded PRIVATE cvm_core)
add_test(NAME functional.embedded COMMAND vm_embedded)
set_tests_properties(functional.embedded PROPERTIES LABELS "vm;functional;embedded" TIMEOUT 5)

foreach(case declarations semicolon statements arguments parameters array
             switching closing_paren fields cascade eof limit origins
             typedef_scope stray comma partial standalone bad_limit)
  add_test(NAME recovery.${case}
    COMMAND sh check.sh "${case}" "${driver}"
            "$<TARGET_FILE_DIR:cvmparse>"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/recovery")
  set_tests_properties(recovery.${case} PROPERTIES LABELS "frontend;recovery" TIMEOUT 5)
endforeach()

program(fold 42)
program(alias 62)
program(back_edge 21)
program(volatile_word 3)
program(mutable_copy 81)
program(dead_division 125 TRAP "division by zero")

foreach(case call_O0 call_O1 call_O2 call_legacy functions globals initializer data macro jump
             archive legacy_object no_entry image bad_record)
  add_test(NAME linker.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/link/check.sh" "${case}")
  set_tests_properties(linker.${case} PROPERTIES LABELS "linker" TIMEOUT 10)
endforeach()

foreach(case deps shadow include_order include_spaces quoted nostdinc macros syntax_only
             library_path library bad_opt fold reuse volatile profile_io
             resources limits budget verify profile_trap profile_totals legacy mixed_objects compact_calls wide_target)
  add_test(NAME options.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/options/check.sh" "${case}")
  set_tests_properties(options.${case} PROPERTIES LABELS "options" TIMEOUT 10)
endforeach()

foreach(case trap legacy breakpoint next nested pending watch copy fill failed_store
             limit io input_file bounds restart malformed)
  add_test(NAME debugger.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/debug/check.sh" "${case}")
  set_tests_properties(debugger.${case} PROPERTIES LABELS "vm;debugger" TIMEOUT 10)
endforeach()

add_executable(debug_compare debug/compare.c)
add_dependencies(debug_compare vm_embedded)
target_include_directories(debug_compare PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(debug_compare PRIVATE cvm_core)
add_test(NAME debugger.compare COMMAND debug_compare)
set_tests_properties(debugger.compare PROPERTIES LABELS "vm;debugger" TIMEOUT 5)

foreach(case gpio mmio spi_uart virtual_time i2c nested profile debugger disabled
             unknown_target legacy dynamic_id aggregate wrong_arity readonly)
  add_test(NAME host.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/host/check.sh" "${case}")
  set_tests_properties(host.${case} PROPERTIES LABELS "vm;host" TIMEOUT 10)
endforeach()

target_link_libraries(unit_hal PRIVATE cvm_hal)
foreach(case stdio uart terminal raw debug commands invalid)
  add_test(NAME hal.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/hal/check.sh" "${case}")
  set_tests_properties(hal.${case} PROPERTIES LABELS "vm;hal" TIMEOUT 10)
endforeach()

target_link_libraries(unit_board PRIVATE cvm_hal)
add_executable(board_isolation hal/isolation.c ../platform/linux/sim/sim.c ../platform/linux/sim/replay.c)
target_include_directories(board_isolation PRIVATE ../platform/linux/sim)
target_link_libraries(board_isolation PRIVATE cvm_hal cvm_core cvm_sim)
foreach(case portable isolation profile debug watch legacy_mask plain)
  add_test(NAME board.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/hal/boards.sh" "${case}")
  set_tests_properties(board.${case} PROPERTIES LABELS "vm;hal;board" TIMEOUT 10)
endforeach()

target_link_libraries(unit_events PRIVATE cvm_hal)
foreach(case empty pause overflow restart clock watch invalid isolation)
  add_test(NAME events.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/hal/events.sh" "${case}")
  set_tests_properties(events.${case} PROPERTIES LABELS "vm;hal;events" TIMEOUT 10)
endforeach()

foreach(case queue filter zero restart replace pins i2c stdio uart invalid)
  add_test(NAME hal_debugger.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/hal/debugger.sh" "${case}")
  set_tests_properties(hal_debugger.${case} PROPERTIES LABELS "vm;hal;debugger" TIMEOUT 10)
endforeach()

foreach(case map optimized sidebar recall expires relink coincident promotions screen tui run conditional temporary watches expr assign invalid_expr scope frames variables step over finish symbols mismatch object)
  add_test(NAME source.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/debug/source.sh" "${case}")
  set_tests_properties(source.${case} PROPERTIES LABELS "vm;debugger;source" TIMEOUT 15)
endforeach()

foreach(case frames write echo aggregate trap mismatch units legacy truncated stall absent disconnect)
  add_test(NAME remote.${case}
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/debug/remote.sh" "${case}")
  set_tests_properties(remote.${case} PROPERTIES LABELS "vm;debugger;remote" TIMEOUT 15)
endforeach()

# Only compare programs independent of host pointer width and signed overflow.
foreach(reference gcc clang)
  foreach(case shift_type pointer_sum unary_width unsigned_negate reverse_index
               recursion indirect globals struct_copy switch short_circuit
               narrow_assignment sign_extend direct_calls local_string)
    cvm_optional_test(${reference} differential.${reference}.${case} 30 "vm;differential;${reference}"
      sh "${CMAKE_CURRENT_SOURCE_DIR}/differential.sh"
      "${CVM_REFERENCE_${reference}}" "${case}")
  endforeach()
endforeach()

foreach(case archive collect bundle)
  add_test(NAME library.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/library/check.sh" "${case}")
  set_tests_properties(library.${case} PROPERTIES LABELS "linker" TIMEOUT 20)
endforeach()

program(static_null 1)
if(NOT CMAKE_CROSSCOMPILING)
  foreach(case self tokens invalid)
    add_test(NAME bootstrap.${case}
      COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/library/bootstrap.sh" "${case}")
    set_tests_properties(bootstrap.${case} PROPERTIES LABELS "vm;bootstrap" TIMEOUT 30)
  endforeach()
endif()

add_executable(sim_bus peripherals/bus.c)
target_link_libraries(sim_bus PRIVATE cvm_sim)
foreach(case collision invalid direction detach isolation)
  add_test(NAME sim_bus.${case} COMMAND sim_bus ${case})
  set_tests_properties(sim_bus.${case} PROPERTIES LABELS "vm;peripheral;simulation" TIMEOUT 5)
endforeach()
if(NOT CMAKE_CROSSCOMPILING)
  foreach(case sensor limits invalid missing debug feather)
    add_test(NAME peripheral.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/peripherals/check.sh" "${case}")
    set_tests_properties(peripheral.${case} PROPERTIES LABELS "vm;peripheral;simulation" TIMEOUT 10)
  endforeach()
endif()

add_executable(sim_session simulation/session.c)
target_link_libraries(sim_session PRIVATE cvm_sim cvm_hal)
foreach(case isolation reset bounds unavailable contrast)
  add_test(NAME oled.${case} COMMAND sim_session ${case})
  set_tests_properties(oled.${case} PROPERTIES LABELS "simulation;peripheral;vm" TIMEOUT 5)
endforeach()
if(NOT CMAKE_CROSSCOMPILING)
  foreach(case esp32p4-c esp32p4-basic esp32p4-debug realtime-options tmp102-samples tmp102-faults tmp102-options thermometer transfer range partial errors local remote replay controls invalid gpio events)
    add_test(NAME simulation.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/simulation/check.sh" "${case}")
    set_tests_properties(simulation.${case} PROPERTIES LABELS "simulation;peripheral;vm" TIMEOUT 15)
  endforeach()
endif()

if(NOT CMAKE_CROSSCOMPILING)
  foreach(case pages invalid pixel line rect fill circle disk bitmap text small clear defer alternate
               address_graphics address_basic-graphics address_readout address_basic-readout
               failure_graphics_scale failure_basic-graphics_scale
               failure_readout_scale failure_basic-readout_scale
               failure_graphics_address failure_basic-graphics_address
               failure_readout_address failure_basic-readout_address
               motion_bars motion_gauge motion_dashboard pending_c pending_bas errors_c errors_bas bad_integer bad_argument bad_string graphics readout editor repl_c repl_basic)
    cvm_optional_test(python graphics.${case} 30 "graphics;vm;simulation"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/graphics/check.py" "${case}")
  endforeach()
  foreach(case examples address model schema catalog_path paths version service pin escape duplicate)
    cvm_optional_test(python catalog.${case} 30 "simulation;catalog"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/simulation/catalog.py" "${case}")
  endforeach()

  foreach(case c basic multi board protect compile_error pack_error changed)
    cvm_optional_test(python studio.export.${case} 30 "studio;vm"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/export.py" "${bin_dir}" ${case})
  endforeach()

  function(studio_project name scenario)
    cvm_optional_test(python studio.${name}.${scenario} 30 "studio;vm"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/projects.py" "${name}" "${scenario}")
  endfunction()
  foreach(name resistor parts maze)
    studio_project(${name} Debug)
    studio_project(${name} Release)
  endforeach()
  studio_project(resistor input)
  studio_project(parts stock)
  studio_project(maze blocked)
  studio_project(maze invalid)

  cvm_optional_test(python studio.settings_paths 30 "studio;vm"
    "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/settings_paths.py" "${PROJECT_SOURCE_DIR}")

  set(usb_errors stale missing_group active busy absent windows_access timeout
                 disconnect wrong_monitor wrong_board invalid)
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND usb_errors lock)
  endif()
  foreach(case IN LISTS usb_errors)
    cvm_optional_test(python studio.usb.error.${case} 15 "studio;monitor"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/usb_errors.py" "${bin_dir}" ${case})
  endforeach()

  foreach(case linux mac windows cancel trap stream)
    cvm_optional_test(python studio.usb.${case} 15 "studio;monitor"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/ports.py" "${bin_dir}" ${case})
  endforeach()

  foreach(case esp32p4 linux_install installation pico_share pico_led examples recovery external budget paths invalid create targets modes membership import_sources
               duplicate_main missing_module converter_module standalone_cycle standalone_scope standalone_outputs standalone_errors standalone_disk manifest layers cleanup publication denied_save unicode_io limits macros arguments manuals tutorial)
    cvm_optional_test(python studio.${case} 30 "simulation;studio"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/check.py" "${case}")
  endforeach()

endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
  cvm_optional_test(gui repl.gui 60 "repl;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/repl/gui.py" "${bin_dir}")
  cvm_optional_test(gui studio.pico_walkthrough 60 "simulation;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/pico.py" "${bin_dir}")
  cvm_optional_test(gui studio.basic_polish 60 "basic;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/basic_polish.py" "${bin_dir}")
  cvm_optional_test(gui studio.graphics 90 "graphics;simulation;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/graphics.py" "${bin_dir}")
  cvm_optional_test(gui studio.desktop 90 "simulation;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/desktop.py" "${bin_dir}")
  cvm_optional_test(gui studio.stress 90 "studio;qualification"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/stress.py" "${bin_dir}")
  foreach(case file project)
    cvm_optional_test(gui monitor.source.${case} 60 "monitor;studio;debugger"
      "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/usb_debug.py"
      "${bin_dir}" $<TARGET_FILE:pico_peer> ${case})
  endforeach()
  cvm_optional_test(gui monitor.studio.install 60 "monitor;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/pico_install.py"
    "${bin_dir}" $<TARGET_FILE:pico_peer>)
  cvm_optional_test(gui monitor.studio 60 "monitor;studio"
    "${XVFB_RUN}" -a "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/monitor.py"
    "${bin_dir}" $<TARGET_FILE:pico_peer>)
endif()

add_executable(sim_tmp102 simulation/tmp102_model.c)
target_link_libraries(sim_tmp102 PRIVATE cvm_sim)
foreach(case encoding invalid reset)
  add_test(NAME tmp102.${case} COMMAND sim_tmp102 ${case})
  set_tests_properties(tmp102.${case} PROPERTIES LABELS "simulation;peripheral;vm" TIMEOUT 5)
endforeach()

add_executable(native_versions version.c)
target_link_libraries(native_versions PRIVATE cvm_core cvm_sim cvm_hal)
add_test(NAME sdk.native_versions COMMAND native_versions)
if(TARGET cvmcc AND NOT WIN32 AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME sdk.guest_versions COMMAND sh -ec
    "bin/cvmcc examples/vm/library_versions.c -lguest -lperipherals -o build/versions.cvm && bin/cvm build/versions.cvm")
  set_tests_properties(sdk.guest_versions PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()
if(NOT CMAKE_CROSSCOMPILING)
  foreach(case paths events gate workflow)
    cvm_optional_test(python ci.${case} 15 "ci"
      "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/ci_policy.py" ${case})
  endforeach()
  foreach(case updates firmware processor metadata dmg icons baseline header tag packages stable prerelease)
    cvm_optional_test(python release.${case} 0 ""
      "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/release_checks.py" Release.test_${case})
  endforeach()
endif()

if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  foreach(case varargs format precision truncate streams files positions file_bounds denied scan_file scan_console scan_text scan_numbers heap exhaust sort convert utility memory tokens characters locale terminate exit assertion calendar signals errors words)
    add_test(NAME libc.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/library/libc.sh" ${case})
    set_tests_properties(libc.${case} PROPERTIES LABELS "vm;libc" TIMEOUT 30)
  endforeach()
endif()

if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  if(CVM_FLOAT)
    add_test(NAME float.debug COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/float/debug.sh")
    set_tests_properties(float.debug PROPERTIES LABELS "vm;float;debugger" TIMEOUT 30)
  endif()
  add_test(NAME fixed.debug COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/fixed/debug.sh")
  set_tests_properties(fixed.debug PROPERTIES LABELS "vm;fixed;debugger" TIMEOUT 30)
  foreach(case math_scale math_errors vector_edges boundaries policy product quotient shift arithmetic overflow scale decimal buffer roundtrip root logarithm power rotation direction ranges temperature)
    add_test(NAME fixed.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/fixed/run.sh" ${case})
    add_test(NAME fixed.hal.${case} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/fixed/run.sh" ${case} fixed_hal)
    set_tests_properties(fixed.${case} fixed.hal.${case} PROPERTIES LABELS "vm;fixed" TIMEOUT 30)
  endforeach()
endif()

if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  foreach(group arithmetic scaling geometry integer_powers functions angles parity)
    cvm_optional_test(python fixed.reference.${group} 60 "vm;fixed;reference"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/fixed/reference.py" ${group})
  endforeach()

  foreach(case protocol errors wrappers comparison)
    cvm_optional_test(python benchmark.pico2.${case} 60 "vm;benchmark"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/pico_benchmark.py" BoardBenchmark.test_${case})
  endforeach()

  foreach(work arithmetic registers array matrix widths branches gcd calls nested recursion)
    cvm_optional_test(python benchmark.languages.${work} 120 "vm;benchmark"
      "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/benchmarks/compare_python.py"
      --workload ${work} --trials 1)
  endforeach()

  foreach(work recursion calls registers blockcopy blockfill)
    cvm_optional_test(python benchmark.vm.${work} 120 "vm;benchmark"
      "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/benchmarks/compare_vm.py"
      --workload ${work} --trials 1)
  endforeach()

  foreach(work addition multiply divide lerp sensor math circular growth vector)
    cvm_optional_test(python numeric.${work} 120 "vm;benchmark"
      "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/benchmarks/compare_numeric.py" --workload ${work} --trials 1)
  endforeach()

  foreach(op add sub mul div mod lt le gt ge eq ne and or xor)
    foreach(pair RANGE 0 17)
      cvm_optional_test(python basic.word.${op}.${pair} 40 "vm;basic"
        "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/basic/operators.py" ${op} ${pair})
    endforeach()
  endforeach()
  file(GLOB basic_cases CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/basic/*.bas")
  foreach(source IN LISTS basic_cases)
    get_filename_component(case "${source}" NAME_WE)
    if(NOT CVM_FLOAT AND case MATCHES "^real_")
      continue()
    endif()
    cvm_optional_test(python basic.program.${case} 40 "vm;basic"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/basic/check.py" "${source}")
  endforeach()
  foreach(case debug release optimized promotion indexing direct_calls step legacy compact location name overflow nesting trailing missing)
    cvm_optional_test(python basic.${case} 30 "vm;basic"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/basic.py" ${case})
  endforeach()
endif()

if(NOT CMAKE_CROSSCOMPILING)
  cvm_optional_test(python studio.external_sdk 45 "studio;vm"
    "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/studio/sdk.py" "${PROJECT_SOURCE_DIR}")
endif()

if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  foreach(case install traversal hook extra symlink unknown paths)
    cvm_optional_test(python package.${case} 30 "simulation;package"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/packages.py" ${case})
  endforeach()
endif()

add_executable(monitor_parser monitor/parser.c)
target_link_libraries(monitor_parser PRIVATE cvm_monitor)
add_test(NAME monitor.parser COMMAND monitor_parser)
if(NOT CMAKE_CROSSCOMPILING)
  foreach(scenario shell bad_line backpressure exclusive debug agent wire disconnect cli run trap loop console boot xmodem load upload partial flash)
    cvm_optional_test(python monitor.${scenario} 15 monitor
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/monitor/host.py" $<TARGET_FILE:cvmmon> ${scenario})
  endforeach()
endif()
add_executable(monitor_store monitor/store.c ../src/monitor/store.c ../src/monitor/directory.c)
target_link_libraries(monitor_store PRIVATE cvm_monitor)
add_test(NAME monitor.slots COMMAND monitor_store)
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  foreach(mode source mismatch)
    cvm_optional_test(python monitor.remote.${mode} 15 "debugger;monitor"
      sh "${CMAKE_CURRENT_SOURCE_DIR}/monitor/remote.sh" ${mode})
  endforeach()
endif()
# Compile the device storage and endpoint on the host without the Pico SDK.
set(pico_dir "${PROJECT_SOURCE_DIR}/platform/pico2")
set(mon_dir "${PROJECT_SOURCE_DIR}/src/monitor")
add_executable(pico_delay monitor/pico_delay.c ${pico_dir}/delay.c)
target_include_directories(pico_delay PRIVATE ${pico_dir} ../src)
foreach(scenario zero eco attach cancel late rollover)
  add_test(NAME monitor.pico2.sleep.${scenario} COMMAND pico_delay ${scenario})
  set_tests_properties(monitor.pico2.sleep.${scenario} PROPERTIES LABELS "monitor;pico2" TIMEOUT 5)
endforeach()
add_executable(pico_flash monitor/pico_flash.c ${pico_dir}/flash.c ${mon_dir}/directory.c)
target_compile_definitions(pico_flash PRIVATE CVM_PICO2)
target_include_directories(pico_flash PRIVATE ${pico_dir} ${mon_dir} ../src)
foreach(scenario interrupt corruption capacity)
  add_test(NAME monitor.pico2.${scenario} COMMAND pico_flash ${scenario})
endforeach()
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  if(Python3_Interpreter_FOUND)
    add_executable(pico_peer monitor/pico_peer.c ${pico_dir}/delay.c ${pico_dir}/scan.c ${PROJECT_SOURCE_DIR}/src/debugger/agent.c ${pico_dir}/board.c ${pico_dir}/endpoint.c
      ${pico_dir}/flash.c ${mon_dir}/directory.c ${mon_dir}/request.c ${mon_dir}/loader.c
      ${mon_dir}/session.c ${mon_dir}/wire.c)
    target_include_directories(pico_peer PRIVATE ${pico_dir} ${mon_dir})
    target_compile_definitions(pico_peer PRIVATE CVM_PICO2)
    target_link_libraries(pico_peer PRIVATE cvm_monitor cvm_core cvm_hal)
  endif()
  foreach(scenario aht30 aht_live aht_eco aht_f aht_busy aht_bad aht_absent scan scan_busy scan_empty blink thermometer oled_check missing debug reconnect reject source old cells checked bounds)
    cvm_optional_test(python monitor.usb.${scenario} 20 monitor
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/monitor/usb.py" $<TARGET_FILE:pico_peer> "${bin_dir}" ${scenario})
  endforeach()
endif()

# Exercise configure-time diagnostics without building in the nested trees.
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
  set(dependency_cases python compiler strict disabled shell pico arm_runtime
                       pico_home pico_env pico_warning)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND dependency_cases xvfb)
  endif()
  foreach(case IN LISTS dependency_cases)
    add_test(NAME cmake.dependencies.${case}
      COMMAND "${CMAKE_COMMAND}" "-Dcase=${case}" "-Dsource=${PROJECT_SOURCE_DIR}"
        "-Dgenerator=${CMAKE_GENERATOR}" "-Dcompiler=${CMAKE_C_COMPILER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/dependencies.cmake")
    set_tests_properties(cmake.dependencies.${case} PROPERTIES LABELS cmake TIMEOUT 60)
  endforeach()
endif()

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
  find_program(CVM_BASH bash)
  find_program(CVM_XZ xz)
  if(CVM_BASH AND CVM_XZ)
    foreach(case ordinary cancel host custom conflict revision checksum install)
      add_test(NAME setup.pico2.${case} COMMAND "${CVM_BASH}"
        "${CMAKE_CURRENT_SOURCE_DIR}/setup-pico2.sh" "${case}" "${PROJECT_SOURCE_DIR}")
      set_tests_properties(setup.pico2.${case} PROPERTIES LABELS "setup;pico2" TIMEOUT 15)
    endforeach()
  endif()
endif()

if(NOT CMAKE_CROSSCOMPILING)
  foreach(case globals-c globals-basic integer-c integer-basic values faults definition draft readback-c readback-basic journal span tokens link basic recovery c duplicate export-basic export-c history sim-c sim-basic debug-basic debug-c
               diagnostic-c-single diagnostic-c-multi diagnostic-c-load diagnostic-c-syntax
               diagnostic-basic-single diagnostic-basic-multi diagnostic-basic-load diagnostic-basic-syntax)
    cvm_optional_test(python repl.${case} 45 "vm;repl"
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/repl/check.py" "${bin_dir}" ${case})
  endforeach()
endif()
