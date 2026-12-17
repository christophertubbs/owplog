cmake_minimum_required(VERSION 3.20)
project(owplog VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(OWPLOG_BUILD_TESTS "Build owplog tests" ON)
option(OWPLOG_BUILD_SHARED_C_API "Build owplog C ABI shared library" ON)
option(OWPLOG_BUILD_E2E_EXAMPLES "Build end-to-end cross-language examples" ON)
option(OWPLOG_BUILD_PYTHON_WHEEL "Build the pure Python owplog wheel" ON)
option(OWPLOG_BUILD_FORTRAN "Build Fortran bindings when a compiler is available" ON)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS json)

file(GLOB_RECURSE OWPLOG_SOURCE_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cxx"
)

file(GLOB_RECURSE OWPLOG_INCLUDE_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/include/owplog/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/owplog/*.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/owplog/*.hxx"
)

add_library(owplog STATIC)
add_library(OWPLOG::owplog ALIAS owplog)

target_sources(owplog
    PRIVATE
        ${OWPLOG_SOURCE_FILES}
        ${OWPLOG_INCLUDE_FILES}
)

target_include_directories(owplog
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)
target_link_libraries(owplog
    PUBLIC
        Threads::Threads
        Boost::json
)

if(OWPLOG_BUILD_SHARED_C_API)
    add_library(owplog_c SHARED src/owplog_c_api.cpp
        include/owplog/utility.hpp
        src/formatters/log_formatter.cpp
        examples/e2e/runtime/no_python_runtime.cpp
    )
    add_library(OWPLOG::owplog_c ALIAS owplog_c)
    target_include_directories(owplog_c PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    )
    target_link_libraries(owplog_c PRIVATE owplog)
endif()

if(OWPLOG_BUILD_PYTHON_WHEEL)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

    # Setuptools writes intermediate files alongside the packaging sources.
    # Stage those sources in the build tree and give each configuration its
    # own staging and output directories so Debug and Release wheels can coexist.
    set(OWPLOG_PYTHON_SOURCE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/interop/python")
    set(OWPLOG_PYTHON_WHEEL_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python-wheel/$<CONFIG>")
    # Use a fresh staging path so an existing build tree cannot pick up the
    # previous setup.py or its native artifacts.
    set(OWPLOG_PYTHON_STAGING_DIRECTORY "${OWPLOG_PYTHON_WHEEL_DIRECTORY}/python-source")
    add_custom_target(owplog_python_wheel ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${OWPLOG_PYTHON_STAGING_DIRECTORY}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${OWPLOG_PYTHON_SOURCE_DIRECTORY}/__init__.py"
            "${OWPLOG_PYTHON_SOURCE_DIRECTORY}/owplog_api.py"
            "${OWPLOG_PYTHON_SOURCE_DIRECTORY}/owplog_logger.py"
            "${OWPLOG_PYTHON_SOURCE_DIRECTORY}/pyproject.toml"
            "${OWPLOG_PYTHON_SOURCE_DIRECTORY}/README.md"
            "${OWPLOG_PYTHON_STAGING_DIRECTORY}"
        COMMAND "${Python3_EXECUTABLE}" -m build --wheel --no-isolation
            --outdir "${OWPLOG_PYTHON_WHEEL_DIRECTORY}/dist"
            "${OWPLOG_PYTHON_STAGING_DIRECTORY}"
        COMMENT "Building the pure Python owplog wheel"
        VERBATIM
    )
endif()

if(OWPLOG_BUILD_TESTS)
    include(CTest)
    enable_testing()

    find_package(GTest CONFIG QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(owplog_tests tests/logger_tests.cpp)
    target_link_libraries(owplog_tests PRIVATE owplog GTest::gtest_main)
    if(TARGET owplog_c)
        target_link_libraries(
                owplog_tests
                PRIVATE
                    owplog
                    owplog_c
                    stdc++fs
        )
    endif()

    include(GoogleTest)
    gtest_discover_tests(owplog_tests)
endif()

# Bindings are reusable even when the example executable is disabled.
# Enable the language in this common parent so all consumers can use it.
if(OWPLOG_BUILD_FORTRAN)
    include(CheckLanguage)
    check_language(Fortran)
    if(CMAKE_Fortran_COMPILER)
        enable_language(Fortran)
        add_subdirectory(interop/fortran)
    else()
        message(STATUS "Fortran bindings disabled: no Fortran compiler found")
    endif()
endif()

if(OWPLOG_BUILD_E2E_EXAMPLES)
    add_subdirectory(examples/e2e)
endif()
