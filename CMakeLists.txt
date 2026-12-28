# ProofRunKit: a single, stable test executable with a C/C++ core and Assembly hot paths.
# Windows (MSVC) is the first supported host. Linux x86-64 Debug and Release have been tested (#34);
# the macOS presets remain unverified (#35).
cmake_minimum_required(VERSION 3.21)

project(ProofRunKit
    VERSION 0.1.3
    DESCRIPTION "Single high-performance test executable core in C/C++ with Assembly hot paths"
    LANGUAGES C CXX)

option(PRK_FORCE_C_FALLBACK "Use the portable C fallback instead of Assembly for every hot path" OFF)
option(PRK_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(PRK_REPRODUCIBLE_BUILD "Ask the toolchain for reproducible output (MSVC: /Brepro)" ON)
option(PRK_BUILD_SELFTEST "Build proofrunkit_selftest and register it with CTest" ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
find_package(Threads REQUIRED) # `prk test --jobs`
include(ProofRunKitWarnings)
include(ProofRunKitCycleCounter)

# --------------------------------------------------------------------------- core (C17 + Assembly)
add_library(prk_core STATIC
    src/core/prk_registry.c
    src/core/prk_runner.c
    src/core/prk_summary.c
    src/core/prk_version.c
    src/core/prk_sha256.c
    src/timing/prk_cycle_counter_fallback.c
    src/timing/prk_cycle_counter_info.c
    ${PRK_CYCLE_COUNTER_SOURCES})
target_include_directories(prk_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_definitions(prk_core PRIVATE
    PRK_VERSION_STRING="${PROJECT_VERSION}"
    PRK_CYCLE_COUNTER_IMPLEMENTATION="${PRK_CYCLE_COUNTER_IMPLEMENTATION}")
prk_apply_project_warnings(prk_core)

# ------------------------------------------------------------- process-spawn layer (#13)
# One operating-system adapter per build; the portable part is shared and unit-tested everywhere.
if(WIN32)
    set(_prk_process_adapter src/process/prk_process_windows.c)
else()
    set(_prk_process_adapter src/process/prk_process_posix.c)
endif()
add_library(prk_process STATIC src/process/prk_process.c src/process/prk_windows_shim.c src/process/prk_environment_variable.c
    ${_prk_process_adapter})
target_link_libraries(prk_process PUBLIC prk_core Threads::Threads)
prk_apply_project_warnings(prk_process)

# ------------------------------------------------------- native library fixtures (#136)
# Signature parsing, the runner protocol, the isolated runner, and the parent-side call. Lua/JS bindings live in
# prk_script. Links dl on platforms where dlopen is in libdl.
add_library(prk_native STATIC
    src/native/prk_native_signature.c
    src/native/prk_native_protocol.c
    src/native/prk_native_invoke.c
    src/native/prk_native_execute.c
    src/native/prk_native_client.c
    src/native/prk_native_group.c
    src/native/prk_native_runner.c)
target_include_directories(prk_native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/native")
target_link_libraries(prk_native PUBLIC prk_core prk_process PRIVATE ${CMAKE_DL_LIBS})
if(NOT WIN32) # The runner ends with its parent; on Windows a job object does that.
    target_sources(prk_native PRIVATE src/native/prk_native_parent_watch.c)
    target_link_libraries(prk_native PRIVATE Threads::Threads)
endif()
prk_apply_project_warnings(prk_native)

# ------------------------------------------------------------- language drivers (#14 ...)
add_library(prk_drivers STATIC src/drivers/prk_c_driver.c src/drivers/prk_c_arguments.c src/drivers/prk_c_diagnostics.c
    src/drivers/prk_msvc_toolchain.c
    src/drivers/prk_utf16_text.c
    src/drivers/prk_asm_driver.c)
target_include_directories(prk_drivers PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(prk_drivers PUBLIC prk_core prk_process)
prk_apply_project_warnings(prk_drivers)

# ------------------------------------------------------- embedded Lua 5.4 test-script engine (#9)
include(ProofRunKitLua)
include(ProofRunKitQuickJs)
add_library(prk_script STATIC
    src/script/prk_lua_api.c
    src/script/prk_lua_process.c
    src/script/prk_lua_compile.c
    src/script/prk_js_compile.c
    src/script/prk_js_options.c
    src/script/prk_js_assemble.c
    src/script/prk_js_process.c
    src/script/prk_script.c
    src/script/prk_test_plan.c
    src/script/prk_lua_sandbox.c
    src/script/prk_lua_script.c
    src/script/prk_js_api.c
    src/script/prk_js_script.c
    src/script/prk_lua_native.c
    src/script/prk_js_native.c
    src/script/prk_script_group.c
    src/script/prk_lua_group.c
    src/script/prk_js_group.c
    src/script/prk_glob.c
    src/script/prk_lua_files.c
    src/script/prk_js_files.c)
target_link_libraries(prk_script PUBLIC prk_core prk_process prk_drivers prk_native PRIVATE prk_lua prk_quickjs)
prk_apply_project_warnings(prk_script)

# ------------------------------------------------------------- front end (C++20 CLI + reporters)
add_library(prk_frontend STATIC
    src/cpp/builtin_checks.cpp
    src/cpp/command_line.cpp
    src/cpp/command_line_app.cpp
    src/cpp/junit_reporter.cpp
    src/cpp/reporters.cpp
    src/cpp/script_host.cpp
    src/cpp/script_loading.cpp
    src/cpp/update/json_reader.cpp
    src/cpp/update/release_info.cpp
    src/cpp/update/update_command.cpp
    src/cpp/suite/test_command.cpp
    src/cpp/suite/test_command_line.cpp
    src/cpp/suite/entry_claims.cpp
    src/cpp/suite/junit_report.cpp
    src/cpp/suite/parallel_schedule.cpp
    src/cpp/suite/test_config.cpp
    src/cpp/suite/test_entry_runner.cpp
    src/cpp/suite/test_suite.cpp
    src/cpp/suite/test_suite_system.cpp
    src/cpp/suite/test_variables.cpp)
target_include_directories(prk_frontend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(prk_frontend PUBLIC prk_core prk_script prk_process)
prk_apply_project_warnings(prk_frontend)

# The real update services (#75: WinHTTP, msiexec) are linked into the shipped executable only, so the
# self-test binary holds no network or installer code and can never reach the network.
set(_prk_update_system_sources src/cpp/update/system_update_services.cpp)
if(WIN32)
    list(APPEND _prk_update_system_sources src/cpp/update/system_update_windows.cpp)
endif()
add_library(prk_update_system STATIC ${_prk_update_system_sources})
target_link_libraries(prk_update_system PUBLIC prk_frontend)
if(WIN32)
    target_link_libraries(prk_update_system PRIVATE winhttp)
endif()
prk_apply_project_warnings(prk_update_system)

# ------------------------------------------------------------- the single proofrunkit executable
add_executable(proofrunkit src/main.cpp)
target_link_libraries(proofrunkit PRIVATE prk_frontend prk_update_system)
prk_apply_project_warnings(proofrunkit)
include(ProofRunKitWindowsResources)
prk_add_windows_resources(proofrunkit)

# The `prk` command (#93): ProofRunKit builds and ships one executable, proofrunkit. On Windows the
# text shim installer/windows/prk.cmd runs it with every argument and its exit code; it is copied next
# to the build output so `prk` works from the build folder too, and the MSIs install it beside the exe.
set(PRK_COMMAND_SHIM "${PROJECT_SOURCE_DIR}/installer/windows/prk.cmd")
if(WIN32)
    add_custom_command(TARGET proofrunkit POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PRK_COMMAND_SHIM}" "$<TARGET_FILE_DIR:proofrunkit>/prk.cmd"
        # A prk.exe left by builds before #93 would win over prk.cmd (PATHEXT lists .EXE first).
        COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_FILE_DIR:proofrunkit>/prk.exe"
        COMMENT "Copying the prk.cmd shim next to proofrunkit (#93)"
        VERBATIM)
endif()

# ------------------------------------------------------------------------------- self-test (#23)
if(PRK_BUILD_SELFTEST)
    enable_testing()
    add_subdirectory(tests/selftest)
endif()

# ---------------------------------------------------------- Windows MSI (#37, #38, #40)
# Windows only. The target is not part of ALL; build it with --target package-msi.
# An x64 tree packages ProofRunKit-<version>-win-x64.msi; a Win32 tree packages
# ProofRunKit-<version>-win-x86.msi.
if(WIN32)
    include(ProofRunKitMsi)
endif()

message(STATUS "ProofRunKit ${PROJECT_VERSION}: cycle counter = ${PRK_CYCLE_COUNTER_IMPLEMENTATION}")
