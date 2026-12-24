# hosts-common: files (host_fs), logging (host_log), the settings file format
# (settings_file), the machine's name (host_name), UTF-8 (host_utf8), hex (host_hex), shared-library loading (dynamic_library), and the project's
# CMake helpers (cmake/multitap.cmake, cmake/copy_presets.cmake). Used by every library and frontend.
# No SDL, no GUI. A library: it doesn't build alone; a frontend adds it first.

include("${CMAKE_CURRENT_LIST_DIR}/cmake/multitap.cmake")

add_library(host_common STATIC
    host_log.cpp
    dynamic_library.cpp
    host_fs.cpp
    host_utf8.cpp
    host_hex.cpp
    settings_file.cpp
)

# The OS's half of host_fs, host_name and dynamic_library.
if(WIN32)
    target_sources(host_common PRIVATE host_fs_windows.cpp host_name_windows.cpp dynamic_library_windows.cpp)
else()
    target_sources(host_common PRIVATE host_fs_posix.cpp host_name_posix.cpp dynamic_library_posix.cpp)
endif()

target_include_directories(host_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(host_common PUBLIC ${CMAKE_DL_LIBS})
if(ANDROID)
    target_link_libraries(host_common PRIVATE log)   # host_log writes to logcat (stderr is lost there)
endif()

multitap_set_project_flags(host_common)

# test_check.h, for every repo's tests.
add_library(host_test INTERFACE)
target_include_directories(host_test INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/testing)

if(MULTITAP_BUILD_TESTS)
    add_executable(host_settings_file_test tests/settings_file_test.cpp)
    target_link_libraries(host_settings_file_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_settings_file_test)
    add_test(NAME host_settings_file
             COMMAND host_settings_file_test "${CMAKE_CURRENT_BINARY_DIR}/settings_file_test")
    set_tests_properties(host_settings_file PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:")

    add_executable(host_name_test tests/host_name_test.cpp)
    target_link_libraries(host_name_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_name_test)
    add_test(NAME host_name COMMAND host_name_test)
    set_tests_properties(host_name PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|FAIL ")

    add_executable(host_utf8_test tests/host_utf8_test.cpp)
    target_link_libraries(host_utf8_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_utf8_test)
    add_test(NAME host_utf8 COMMAND host_utf8_test)
    set_tests_properties(host_utf8 PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|FAIL ")

    add_executable(host_hex_test tests/host_hex_test.cpp)
    target_link_libraries(host_hex_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_hex_test)
    add_test(NAME host_hex COMMAND host_hex_test)
    set_tests_properties(host_hex PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|FAIL ")

    add_test(NAME host_cmake_helpers
             COMMAND "${CMAKE_COMMAND}" -DSCRATCH=${CMAKE_CURRENT_BINARY_DIR}/cmake_helpers_test
                     -DCMAKE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/cmake
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake_helpers_test.cmake")

    add_executable(host_log_test tests/host_log_test.cpp)
    target_link_libraries(host_log_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_log_test)
    add_test(NAME host_log COMMAND host_log_test "${CMAKE_CURRENT_BINARY_DIR}/host_log_test_scratch")
    set_tests_properties(host_log PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|FAIL ")

    add_executable(host_fs_test tests/host_fs_test.cpp)
    target_link_libraries(host_fs_test PRIVATE host_test host_common)
    multitap_set_project_flags(host_fs_test)
    add_test(NAME host_fs COMMAND host_fs_test "${CMAKE_CURRENT_BINARY_DIR}/host_fs_test_scratch")
    set_tests_properties(host_fs PROPERTIES
                         FAIL_REGULAR_EXPRESSION "ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|FAIL ")
endif()
