cmake_minimum_required(VERSION 3.20)
project(httplib23 VERSION 2.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(HTTPLIB23_BUILD_TESTS "Build httplib23 unit and integration tests" ON)
option(HTTPLIB23_BUILD_FUZZERS "Build libFuzzer targets (requires Clang with libFuzzer)" OFF)
option(HTTPLIB23_USE_IO_URING "Enable Linux io_uring Proactor backend" OFF)
option(HTTPLIB23_ENABLE_ZLIB "Enable optional gzip compression middleware via zlib" OFF)
option(HTTPLIB23_ENABLE_ZSTD "Enable optional zstd compression middleware via zstd" OFF)
option(HTTPLIB23_ENABLE_TLS "Enable optional TLS transport (Schannel on Windows, OpenSSL on POSIX)" OFF)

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

if(HTTPLIB23_ENABLE_ZLIB)
    find_package(ZLIB REQUIRED)
    target_compile_definitions(httplib23 INTERFACE HTTPLIB23_ENABLE_ZLIB=1)
    target_link_libraries(httplib23 INTERFACE ZLIB::ZLIB)
endif()

if(HTTPLIB23_ENABLE_ZSTD)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(ZSTD QUIET libzstd)
    endif()
    if(ZSTD_FOUND)
        target_compile_definitions(httplib23 INTERFACE HTTPLIB23_ENABLE_ZSTD=1)
        target_include_directories(httplib23 INTERFACE ${ZSTD_INCLUDE_DIRS})
        target_link_libraries(httplib23 INTERFACE ${ZSTD_LINK_LIBRARIES})
    else()
        find_path(ZSTD_INCLUDE_DIR zstd.h)
        find_library(ZSTD_LIBRARY NAMES zstd libzstd)
        if(NOT ZSTD_INCLUDE_DIR OR NOT ZSTD_LIBRARY)
            message(FATAL_ERROR "HTTPLIB23_ENABLE_ZSTD=ON but libzstd was not found.")
        endif()
        target_compile_definitions(httplib23 INTERFACE HTTPLIB23_ENABLE_ZSTD=1)
        target_include_directories(httplib23 INTERFACE ${ZSTD_INCLUDE_DIR})
        target_link_libraries(httplib23 INTERFACE ${ZSTD_LIBRARY})
    endif()
endif()

if(HTTPLIB23_ENABLE_TLS)
    target_compile_definitions(httplib23 INTERFACE HTTPLIB23_ENABLE_TLS=1)
    if(WIN32)
        target_link_libraries(httplib23 INTERFACE secur32 crypt32 advapi32)
    else()
        find_package(OpenSSL REQUIRED)
        target_link_libraries(httplib23 INTERFACE OpenSSL::SSL OpenSSL::Crypto)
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
