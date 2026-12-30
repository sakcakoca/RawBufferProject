cmake_minimum_required(VERSION 4.0)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# This project must be the top-level project: it runs Conan into the build
# directory and is driven by CMakePresets.json. Consume it as a Conan package
# instead of via add_subdirectory().
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  message(FATAL_ERROR
    "This project must be built as the top-level project "
    "(add_subdirectory is not supported).")
endif()

# Set standard project settings
include(cmake/StandardProjectSettings.cmake)
include(cmake/PreventInSourceBuilds.cmake)

# The C++ standard has a single source of truth: CMAKE_CXX_STANDARD in
# CMakePresets.json. It is applied to all targets and passed to Conan as
# compiler.cppstd, so it must be known before the Conan install step.
if(NOT CMAKE_CXX_STANDARD)
  message(FATAL_ERROR
    "CMAKE_CXX_STANDARD is not set. Configure with a preset: cmake --preset <name>")
endif()

# Conan 2 integration (runs conan install before project() when needed)
include(cmake/ExecuteConanInstall.cmake)

# Project identity and version.
project(
  Rawbufferproject
  VERSION 0.1
  DESCRIPTION "Header-only C++23 raw byte buffer library"
  LANGUAGES CXX)

# MSVC conformance flags (need the compiler to be known)
enable_compiler_settings()

# IPO / LTO (must be after project() so the compiler is known)
enable_ipo()

# Compiler warnings
add_library(project_warnings INTERFACE)
include(cmake/CompilerWarnings.cmake)
set_project_warnings(project_warnings)

# Sanitizers — applied globally so every target in the build is consistent.
# Controlled via CMake presets / cache variables (e.g. ENABLE_SANITIZER_ADDRESS).
include(cmake/Sanitizers.cmake)
enable_sanitizers_global()

# IDE folder support
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Testing. CTest also finds Valgrind (MEMORYCHECK_COMMAND) for
# `ctest -T memcheck`; its options (MEMORYCHECK_COMMAND_OPTIONS) come from
# CMakePresets.json.
include(CTest)

# Coverage (opt-in, GCC/Clang only — not supported on MSVC)
option(ENABLE_COVERAGE "Enable code-coverage instrumentation (--coverage)" OFF)
if(ENABLE_COVERAGE AND NOT MSVC)
  if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate)
  elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    add_compile_options(--coverage)
    add_link_options(--coverage)
  endif()
endif()

# Doxygen
find_package(Doxygen)
if(Doxygen_FOUND)
  add_subdirectory(docs)
else()
  message(STATUS "Doxygen not found, not building docs")
endif()

# PVS-Studio static analysis (creates a 'pvs_analysis' build target)
include(cmake/FindPVSExecutable.cmake)
find_PVS_executable(PVS_FOUND)
if(PVS_FOUND)
  include(cmake/ExecutePVSAnalyzer.cmake)
  add_pvs_analysis_target()
else()
  message(STATUS "PVS Studio not found, not creating pvs_analysis target")
endif()

# Print a diagnostic banner with all detected tool versions
include(cmake/PrintToolVersions.cmake)
print_tool_versions()

# Header-only library. Consumers include as: #include <rawbuffer/rawbuffer.hpp>
add_library(rawbuffer INTERFACE)
add_library(rawbuffer::rawbuffer ALIAS rawbuffer)
target_sources(rawbuffer
  INTERFACE
    FILE_SET HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}/include
    FILES ${PROJECT_SOURCE_DIR}/include/rawbuffer/rawbuffer.hpp
)
# Propagate the preset's C++ standard (CMAKE_CXX_STANDARD) to consumers
target_compile_features(rawbuffer INTERFACE cxx_std_${CMAKE_CXX_STANDARD})

# BUILD_TESTING is provided by include(CTest)
if(BUILD_TESTING)
  add_subdirectory(test)
endif()
