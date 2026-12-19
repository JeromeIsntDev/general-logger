# =============================================================================
#  JerLogger - general purpose C++17 logger
#
#  Targets
#    JerLogger::JerLogger    compiled library (static by default, shared with
#                            -DJERLOGGER_BUILD_SHARED=ON or -DBUILD_SHARED_LIBS=ON)
#    JerLogger::HeaderOnly   no library: define JERLOGGER_IMPLEMENTATION in one .cpp
# =============================================================================
cmake_minimum_required(VERSION 3.16)

project(JerLogger
    VERSION     1.0.0
    DESCRIPTION "General purpose, thread-safe C++17 logger with an optional frame profiler"
    LANGUAGES   CXX)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(JERLOGGER_IS_TOP_LEVEL ON)
else()
    set(JERLOGGER_IS_TOP_LEVEL OFF)
endif()

option(JERLOGGER_BUILD_SHARED   "Build JerLogger as a shared library (DLL) instead of a static one" ${BUILD_SHARED_LIBS})
option(JERLOGGER_BUILD_EXAMPLES "Build the JerLogger examples" ${JERLOGGER_IS_TOP_LEVEL})
option(JERLOGGER_BUILD_TESTS    "Build the JerLogger tests"    ${JERLOGGER_IS_TOP_LEVEL})
option(JERLOGGER_INSTALL        "Generate install and export rules" ${JERLOGGER_IS_TOP_LEVEL})

# Not a third-party library: Threads is how CMake links the standard library's own
# threading support (std::thread/std::mutex need -pthread on some Linux toolchains).
find_package(Threads REQUIRED)
include(GNUInstallDirs)

if(JERLOGGER_IS_TOP_LEVEL)      # keep executables and DLLs side by side
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY  ${CMAKE_BINARY_DIR}/lib)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY  ${CMAKE_BINARY_DIR}/lib)
endif()

set(JERLOGGER_PUBLIC_HEADERS
    include/jerlogger/jerlogger.h
    include/jerlogger/logger_config.h
    include/jerlogger/logger.h
    include/jerlogger/logger_macros.h
    include/jerlogger/logger_performance.h
    include/jerlogger/detail/logger_impl.h
    include/jerlogger/detail/logger_performance_impl.h)

# Warning flags for JerLogger's own sources only; never forced on consumers.
set(JERLOGGER_WARNINGS
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /utf-8 /Zc:__cplusplus>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Wshadow -Wformat=2>)

# -----------------------------------------------------------------------------
# Compiled library: JerLogger::JerLogger
# -----------------------------------------------------------------------------
if(JERLOGGER_BUILD_SHARED)
    set(_jerlogger_lib_type SHARED)
else()
    set(_jerlogger_lib_type STATIC)
endif()

add_library(JerLogger ${_jerlogger_lib_type} src/jerlogger.cpp ${JERLOGGER_PUBLIC_HEADERS})
add_library(JerLogger::JerLogger ALIAS JerLogger)

target_include_directories(JerLogger PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(JerLogger PUBLIC cxx_std_17)   # consumers may use a newer standard
target_link_libraries(JerLogger PRIVATE Threads::Threads)

set_target_properties(JerLogger PROPERTIES
    CXX_VISIBILITY_PRESET     hidden
    VISIBILITY_INLINES_HIDDEN ON
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME               jerlogger
    VERSION                   ${PROJECT_VERSION}
    SOVERSION                 ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME               JerLogger)

if(JERLOGGER_BUILD_SHARED)
    # JERLOGGER_SHARED = dllimport for consumers, JERLOGGER_BUILDING = dllexport here.
    target_compile_definitions(JerLogger PUBLIC JERLOGGER_SHARED PRIVATE JERLOGGER_BUILDING)
endif()

# -----------------------------------------------------------------------------
# Header-only interface: JerLogger::HeaderOnly
# -----------------------------------------------------------------------------
add_library(JerLoggerHeaderOnly INTERFACE)
add_library(JerLogger::HeaderOnly ALIAS JerLoggerHeaderOnly)

target_include_directories(JerLoggerHeaderOnly INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(JerLoggerHeaderOnly INTERFACE cxx_std_17)
target_link_libraries(JerLoggerHeaderOnly INTERFACE Threads::Threads)
set_target_properties(JerLoggerHeaderOnly PROPERTIES EXPORT_NAME HeaderOnly)

# -----------------------------------------------------------------------------
# Examples and tests
# -----------------------------------------------------------------------------
if(JERLOGGER_BUILD_EXAMPLES)
    add_executable(jerlogger_example examples/basic.cpp)
    target_link_libraries(jerlogger_example PRIVATE JerLogger::JerLogger)
endif()

if(JERLOGGER_BUILD_TESTS)
    enable_testing()

    add_executable(jerlogger_tests tests/test_logger.cpp)
    target_link_libraries(jerlogger_tests PRIVATE JerLogger::JerLogger)
    target_compile_options(jerlogger_tests PRIVATE ${JERLOGGER_WARNINGS})
    add_test(NAME jerlogger_tests COMMAND jerlogger_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

    add_executable(jerlogger_tests_header_only tests/test_logger.cpp tests/header_only_impl.cpp)
    target_link_libraries(jerlogger_tests_header_only PRIVATE JerLogger::HeaderOnly)
    target_compile_options(jerlogger_tests_header_only PRIVATE ${JERLOGGER_WARNINGS})
    add_test(NAME jerlogger_tests_header_only COMMAND jerlogger_tests_header_only
             WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()

# -----------------------------------------------------------------------------
# Install / package config (find_package(JerLogger))
# -----------------------------------------------------------------------------
if(JERLOGGER_INSTALL)
    include(CMakePackageConfigHelpers)

    install(TARGETS JerLogger JerLoggerHeaderOnly
        EXPORT JerLoggerTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

    install(DIRECTORY include/jerlogger DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    install(EXPORT JerLoggerTargets
        NAMESPACE JerLogger::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/JerLogger)

    configure_package_config_file(cmake/JerLoggerConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/JerLoggerConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/JerLogger)

    write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/JerLoggerConfigVersion.cmake
        VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)

    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/JerLoggerConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/JerLoggerConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/JerLogger)
endif()
