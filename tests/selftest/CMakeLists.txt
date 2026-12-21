# proofrunkit_selftest (#23): the internal-only C/C++ unit tests (docs/self-hosting.md), run through the same
# registry, runner, and reporters that ProofRunKit uses for user tests. It has no CTest entry of its own (#96):
# `prk test` runs it once as the `cpp.selftest` entry of prk.tests.json (CTest prk_test_suite below).
add_executable(proofrunkit_selftest
    selftest_main.cpp
    test_cycle_counter.cpp
    test_js_engine.cpp
    test_lua_engine.cpp
    test_lua_test_api.cpp
    test_process_spawn.cpp
    test_script_process_api.cpp
    test_c_driver.cpp
    test_c_driver_toolchain.cpp
    test_msvc_discovery_text.cpp
    test_asm_driver.cpp
    test_release_info.cpp
    test_update_command.cpp
    test_registry.cpp
    test_reporting.cpp
    test_runner.cpp
    test_script_loading.cpp
    test_suite_config.cpp
    test_suite_runner.cpp
    test_junit_report.cpp)
target_link_libraries(proofrunkit_selftest PRIVATE prk_frontend)
prk_apply_project_warnings(proofrunkit_selftest)
prk_add_windows_resources(proofrunkit_selftest)
if(PRK_FORCE_C_FALLBACK)
    target_compile_definitions(proofrunkit_selftest PRIVATE PRK_EXPECT_C_FALLBACK)
endif()

# Child program for the process-spawn scripts (#13), run with cwd = its folder (selftest_dir in prk.tests.json).
# Same directory as the self-test, also per config with Visual Studio generators.
add_executable(prk_spawn_child prk_spawn_child.c)
target_link_libraries(prk_spawn_child PRIVATE prk_process)
prk_apply_project_warnings(prk_spawn_child)
add_dependencies(proofrunkit_selftest prk_spawn_child)
# Absolute path of the child program, so process.enforces_timeout_after_child_start (#134) can spawn it from
# the C++ self-test whatever the working directory is.
target_compile_definitions(proofrunkit_selftest PRIVATE "PRK_SELFTEST_SPAWN_CHILD=\"$<TARGET_FILE:prk_spawn_child>\"")

# A standalone C99 / C++ consumer of the single-header native protocol (#102).
add_executable(prk_native_sample ../native/sample.c)
target_include_directories(prk_native_sample PRIVATE "${PROJECT_SOURCE_DIR}/include")
set_target_properties(prk_native_sample PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
prk_apply_project_warnings(prk_native_sample)
add_executable(prk_native_sample_cpp ../native/sample_cpp.cpp)
target_include_directories(prk_native_sample_cpp PRIVATE "${PROJECT_SOURCE_DIR}/include")
prk_apply_project_warnings(prk_native_sample_cpp)
add_dependencies(proofrunkit_selftest prk_native_sample prk_native_sample_cpp)

# The `prk` command (#93): one executable, proofrunkit, which every entry below runs directly. On Windows,
# prk_cmd_shim runs the prk.cmd shim the build copies next to proofrunkit (arguments with spaces, exit codes,
# help naming `prk`, and PowerShell's $LASTEXITCODE).
set(_prk_exe "$<TARGET_FILE:proofrunkit>")
if(WIN32)
    find_program(PRK_POWERSHELL NAMES powershell pwsh)
    add_test(NAME prk_cmd_shim
        COMMAND ${CMAKE_COMMAND} "-DPRK_SHIM=$<TARGET_FILE_DIR:proofrunkit>/prk.cmd" "-DPRK_VERSION=${PROJECT_VERSION}"
                "-DPRK_SOURCE_DIR=${PROJECT_SOURCE_DIR}" "-DPRK_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cmd-shim"
                "-DPRK_POWERSHELL=${PRK_POWERSHELL}" -P "${PROJECT_SOURCE_DIR}/tests/cmake/CheckPrkCmdShim.cmake")
endif()

# The installer license dialog RTF is generated from the repo-root LICENSE (#58).
add_test(NAME proofrunkit_license_rtf_generation
    COMMAND ${CMAKE_COMMAND} "-DPRK_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DPRK_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/license-rtf" -P "${PROJECT_SOURCE_DIR}/tests/cmake/CheckLicenseRtf.cmake")

# Report files and the exit-code contract, end to end through prk (#21).
add_test(NAME prk_reports_and_exit_codes
    COMMAND ${CMAKE_COMMAND} "-DPRK_EXE=${_prk_exe}" "-DPRK_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DPRK_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/reports" -P "${PROJECT_SOURCE_DIR}/tests/cmake/CheckReportsAndExitCodes.cmake")

# Every script, smoke, and sample test lives in prk.tests.json at the repo root and runs through prk itself
# (#83): `prk test` from the repo root runs the same suite outside CTest, also with the installed prk. CTest only
# points it at this build; the folders are passed explicitly so any generator (Ninja, Visual Studio) works.
add_test(NAME prk_test_suite
    COMMAND "${_prk_exe}" test --config "${PROJECT_SOURCE_DIR}/prk.tests.json" --build-dir "${PROJECT_BINARY_DIR}"
            --var "bin_dir=$<TARGET_FILE_DIR:proofrunkit>" --var "selftest_dir=$<TARGET_FILE_DIR:prk_spawn_child>"
            --var "work_dir=${CMAKE_CURRENT_BINARY_DIR}/prk-test")
set_tests_properties(prk_test_suite PROPERTIES TIMEOUT 1800)
# A repository build must run the native fallback (#74). Keep it optional for installed prk,
# but reject a missing binary here, including if it disappears after CTest checks REQUIRED_FILES.
set_tests_properties(prk_test_suite PROPERTIES
    REQUIRED_FILES "$<TARGET_FILE:proofrunkit_selftest>"
    FAIL_REGULAR_EXPRESSION [=[cpp[.]selftest [.][.][.] \[ SKIP \]]=])

# No network in CTest (#75): `prk -version` would otherwise look up the latest GitHub release.
get_property(_prk_all_tests DIRECTORY PROPERTY TESTS)
set_property(TEST ${_prk_all_tests} APPEND PROPERTY ENVIRONMENT "PRK_OFFLINE=1")
