# StandardProjectSettings.cmake
# ─────────────────────────────────────────────────────────────────────────────
# Common project-wide compiler and build settings.
# Include this AFTER cmake_minimum_required() but BEFORE project(), so the
# build-type default is visible to the Conan install step.
# Call enable_compiler_settings() and enable_ipo() AFTER project(), because
# they need the compiler to be known.
# ─────────────────────────────────────────────────────────────────────────────
include_guard(GLOBAL)

# -- Build type default -------------------------------------------------------
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to 'RelWithDebInfo' as none was specified.")
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Choose the type of build." FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
    "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# -- Compiler-specific settings (call AFTER project()) ------------------------
# Coloured diagnostics come from CMAKE_COLOR_DIAGNOSTICS in CMakePresets.json.
function(enable_compiler_settings)
  message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID}  Build type: ${CMAKE_BUILD_TYPE}")

  # MSVC conformance
  if(MSVC)
    # Report correct __cplusplus value (MSVC defaults to 199711L otherwise)
    add_compile_options(/Zc:__cplusplus)
    # Use UTF-8 source and execution character sets
    add_compile_options(/utf-8)
    # Conform to the standard regarding extern constexpr
    add_compile_options(/Zc:externConstexpr)
  endif()
endfunction()

# -- Inter-Procedural Optimisation (LTO) for Release builds -------------------
# NOTE: This option is declared here but the actual check must happen
# AFTER project() because CheckIPOSupported needs a compiler set.
# See the enable_ipo() function below — call it from CMakeLists.txt.
option(ENABLE_IPO "Enable inter-procedural / link-time optimisation for Release builds" OFF)

function(enable_ipo)
  if(NOT ENABLE_IPO)
    return()
  endif()

  include(CheckIPOSupported)
  check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_output)
  if(_ipo_supported)
    message(STATUS "IPO / LTO enabled")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE        ON PARENT_SCOPE)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON PARENT_SCOPE)
  else()
    message(WARNING "IPO requested but not supported: ${_ipo_output}")
  endif()
endfunction()