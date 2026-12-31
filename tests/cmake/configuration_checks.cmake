# Проверяет presets, ранний отказ при неполных аргументах и согласованность этапов сборки.
cmake_minimum_required(VERSION 3.25)
foreach(required IN ITEMS NOTEX_SOURCE_DIR NOTEX_CTEST_COMMAND NOTEX_TEST_ROOT)
    if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "Missing test argument: ${required}")
    endif()
endforeach()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef run_id)
cmake_path(ABSOLUTE_PATH NOTEX_TEST_ROOT NORMALIZE)
set(test_root "${NOTEX_TEST_ROOT}/configuration-checks-${run_id}")
file(MAKE_DIRECTORY "${test_root}/empty")
message(STATUS "Configuration failure fixtures: ${test_root}")
file(WRITE "${test_root}/empty/CTestTestfile.cmake" "# Intentionally empty.\n")
# Наследуем реальный preset проекта; fixture не повторяет noTestsAction.
file(WRITE "${test_root}/CMakePresets.json" "{
  \"version\": 6,
  \"include\": [\"${NOTEX_SOURCE_DIR}/CMakePresets.json\"],
  \"configurePresets\": [{
    \"name\": \"empty-check\", \"inherits\": \"windows-msvc\", \"condition\": true,
    \"binaryDir\": \"${test_root}/empty\"
  }],
  \"testPresets\": [{
    \"name\": \"empty-check\", \"inherits\": \"windows-test-base\", \"condition\": true,
    \"configurePreset\": \"empty-check\"
  }]
}\n")
execute_process(COMMAND "${NOTEX_CTEST_COMMAND}" --preset empty-check
    WORKING_DIRECTORY "${test_root}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
file(WRITE "${test_root}/empty-tests.txt" "${output}${error}")
if(result STREQUAL "0" OR NOT "${output}${error}" MATCHES "No tests were found")
    message(FATAL_ERROR "Empty shared test preset must fail: ${output}${error}")
endif()

foreach(missing_argument IN ITEMS NOTEX_SETTINGS_TEST NOTEX_MESSAGE_TEST)
    set(arguments -DNOTEX_COMMAND_TEST=unused -DNOTEX_TAB_TEST=unused -DNOTEX_EDITOR_TEST=unused)
    foreach(argument IN ITEMS NOTEX_SETTINGS_TEST NOTEX_MESSAGE_TEST)
        if(NOT argument STREQUAL missing_argument)
            list(APPEND arguments "-D${argument}=unused")
        endif()
    endforeach()
    set(report_dir "${test_root}/missing-${missing_argument}")
    execute_process(COMMAND "${CMAKE_COMMAND}" ${arguments}
        "-DNOTEX_CTEST_COMMAND=${NOTEX_CTEST_COMMAND}"
        "-DNOTEX_REPORT_DIR=${report_dir}"
        -P "${NOTEX_SOURCE_DIR}/cmake/run_text_geometry.cmake"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
    file(WRITE "${report_dir}.txt" "${output}${error}")
    if(result STREQUAL "0" OR NOT "${output}${error}" MATCHES "Missing argument: ${missing_argument}")
        message(FATAL_ERROR "Missing executable must fail early: ${output}${error}")
    endif()
    if(EXISTS "${report_dir}")
        message(FATAL_ERROR "Argument validation must precede report creation")
    endif()
endforeach()

if(WIN32)
    find_program(pwsh_command NAMES pwsh REQUIRED)
    execute_process(COMMAND "${pwsh_command}" -NoProfile -File
        "${NOTEX_SOURCE_DIR}/tests/windows/capture_notex_window_tests.ps1"
        RESULT_VARIABLE capture_result OUTPUT_VARIABLE capture_output ERROR_VARIABLE capture_error)
    if(NOT capture_result STREQUAL "0")
        message(FATAL_ERROR "Capture cleanup regression failed: ${capture_output}${capture_error}")
    endif()
    # Реальный build.ps1 должен собрать и проверить один каталог, даже если локальный preset задаёт другой.
    set(routing_root "${test_root}/build-routing")
    file(MAKE_DIRECTORY "${routing_root}/tools/windows")
    file(COPY "${NOTEX_SOURCE_DIR}/tools/windows/build.ps1" DESTINATION "${routing_root}/tools/windows")
    file(WRITE "${routing_root}/CMakePresets.json" "{
  \"version\": 6,
  \"include\": [\"${NOTEX_SOURCE_DIR}/CMakePresets.json\"],
  \"configurePresets\": [{
    \"name\": \"windows-msvc-local\", \"inherits\": \"windows-msvc\",
    \"binaryDir\": \"\${sourceDir}/unused-local-build\"
  }]
}\n")
    file(WRITE "${routing_root}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.25)
project(NoteXBuildRoutingFixture LANGUAGES NONE)
if(NOT NOTEX_REQUIRE_MSVC_X64)
    message(FATAL_ERROR "The fixture must inherit the shared Windows MSVC preset")
endif()
include(CTest)
add_custom_target(build_marker ALL
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/built-$<CONFIG>.txt")
add_test(NAME built_in_configured_directory COMMAND "${CMAKE_COMMAND}"
    "-DEXPECTED_FILE=${CMAKE_CURRENT_BINARY_DIR}/built-$<CONFIG>.txt"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check-built.cmake")
]=])
    file(WRITE "${routing_root}/check-built.cmake" [=[
if(NOT EXISTS "${EXPECTED_FILE}")
    message(FATAL_ERROR "The configured directory was not built: ${EXPECTED_FILE}")
endif()
]=])
    execute_process(COMMAND "${pwsh_command}" -NoProfile -File
        "${routing_root}/tools/windows/build.ps1" -Configuration Debug -Test -CleanFirst
        WORKING_DIRECTORY "${routing_root}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
    file(WRITE "${routing_root}/build-routing.txt" "${output}${error}")
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "Local binaryDir must not split configure/build/test: ${output}${error}")
    endif()
    if(NOT EXISTS "${routing_root}/build/windows-msvc/built-Debug.txt"
            OR EXISTS "${routing_root}/unused-local-build")
        message(FATAL_ERROR "build.ps1 must use the shared preset directory")
    endif()
endif()
cmake_path(IS_PREFIX NOTEX_TEST_ROOT "${test_root}" NORMALIZE inside_test_root)
if(NOT inside_test_root OR test_root STREQUAL NOTEX_TEST_ROOT)
    message(FATAL_ERROR "Refusing to remove fixtures outside the test root: ${test_root}")
endif()
file(REMOVE_RECURSE "${test_root}")
message(STATUS "Configuration regression checks passed")
