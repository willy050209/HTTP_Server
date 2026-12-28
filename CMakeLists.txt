cmake_minimum_required(VERSION 3.20)
project(httplib23 VERSION 2.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(HTTPLIB23_BUILD_TESTS "Build httplib23 unit and integration tests" ON)
option(HTTPLIB23_BUILD_FUZZERS "Build libFuzzer targets (requires Clang with libFuzzer)" OFF)
option(HTTPLIB23_USE_IO_URING "Enable Linux io_uring backend" OFF)

add_library(httplib23 INTERFACE)
add_library(httplib23::httplib23 ALIAS httplib23)

target_include_directories(httplib23 INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(WIN32)
    target_link_libraries(httplib23 INTERFACE ws2_32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(httplib23 INTERFACE Threads::Threads)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HTTPLIB23_USE_IO_URING)
        target_compile_definitions(httplib23 INTERFACE HTTPLIB23_USE_IO_URING=1)
    endif()
endif()

if(HTTPLIB23_BUILD_TESTS)
    enable_testing()
    add_executable(httplib23_tests src/test_runner.cpp)
    target_link_libraries(httplib23_tests PRIVATE httplib23::httplib23)
    target_compile_features(httplib23_tests PRIVATE cxx_std_23)
    if(MSVC)
        target_compile_options(httplib23_tests PRIVATE /W4 /WX /EHsc /utf-8)
    else()
        target_compile_options(httplib23_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME httplib23_tests COMMAND httplib23_tests)
endif()

if(HTTPLIB23_BUILD_FUZZERS)
    foreach(fuzz_name fuzz_http_parser fuzz_router fuzz_url_decoder)
        add_executable(${fuzz_name} fuzz/${fuzz_name}.cpp)
        target_link_libraries(${fuzz_name} PRIVATE httplib23::httplib23)
        target_compile_features(${fuzz_name} PRIVATE cxx_std_23)
        target_compile_options(${fuzz_name} PRIVATE -fsanitize=fuzzer,address,undefined -O1 -g -fno-omit-frame-pointer)
        target_link_options(${fuzz_name} PRIVATE -fsanitize=fuzzer,address,undefined)
        if(WIN32)
            target_compile_definitions(${fuzz_name} PRIVATE _DISABLE_STL_ANNOTATION)
        endif()
    endforeach()
endif()

install(TARGETS httplib23 EXPORT httplib23Targets)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES httplib23.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/httplib23)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/httplib23Config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/httplib23Config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/httplib23
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/httplib23ConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(EXPORT httplib23Targets
    FILE httplib23Targets.cmake
    NAMESPACE httplib23::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/httplib23
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/httplib23Config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/httplib23ConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/httplib23
)
