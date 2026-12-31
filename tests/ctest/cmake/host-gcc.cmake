# ============================================================================
# NxtCore Host GCC Toolchain
# ============================================================================
#
# @file    host-gcc.cmake
# @brief   CMake toolchain configuration for NxtCore host-side tests.
#
# @details
# Configures the MSYS2 UCRT64 GCC toolchain used by the NxtCore CTest
# host-side test suite.
#
# This toolchain is intentionally independent from the STM32 embedded
# toolchain.
#
# ============================================================================

if(CMAKE_HOST_WIN32)

# ------------------------------------------------------------------------
# Windows / MSYS2 UCRT64
# ------------------------------------------------------------------------

if(DEFINED ENV{NXT_HOST_TOOLCHAIN_ROOT})
    set(
        NXT_HOST_TOOLCHAIN_ROOT
        "$ENV{NXT_HOST_TOOLCHAIN_ROOT}"
    )
else()
    set(
        NXT_HOST_TOOLCHAIN_ROOT
        "C:/msys64/ucrt64"
    )
endif()

set(
    CMAKE_C_COMPILER
    "${NXT_HOST_TOOLCHAIN_ROOT}/bin/cc.exe"
    CACHE FILEPATH
    "NxtCore host C compiler"
)

set(
    CMAKE_MAKE_PROGRAM
    "${NXT_HOST_TOOLCHAIN_ROOT}/bin/ninja.exe"
    CACHE FILEPATH
    "NxtCore build program"
)

elseif(CMAKE_HOST_UNIX)

# ------------------------------------------------------------------------
# Linux / CI
# ------------------------------------------------------------------------

find_program(
    NXT_HOST_GCC
    NAMES gcc
    REQUIRED
)

find_program(
    NXT_HOST_NINJA
    NAMES ninja
    REQUIRED
)

set(
    CMAKE_C_COMPILER
    "${NXT_HOST_GCC}"
    CACHE FILEPATH
    "NxtCore host C compiler"
)

set(
    CMAKE_MAKE_PROGRAM
    "${NXT_HOST_NINJA}"
    CACHE FILEPATH
    "NxtCore build program"
)

else()

message(
    FATAL_ERROR
    "Unsupported host platform for NxtCore host tests."
)

endif()

# ============================================================================
# Host Compiler Validation
# ============================================================================

if(NOT EXISTS "${CMAKE_C_COMPILER}")

message(
    FATAL_ERROR
    "NxtCore host GCC compiler was not found: "
    "${CMAKE_C_COMPILER}"
)

endif()

if(NOT EXISTS "${CMAKE_MAKE_PROGRAM}")

message(
    FATAL_ERROR
    "NxtCore build program was not found: "
    "${CMAKE_MAKE_PROGRAM}"
)

endif()