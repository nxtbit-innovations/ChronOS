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

# ============================================================================
# Target System
# ============================================================================

set(
    CMAKE_SYSTEM_NAME
    Windows
)

# ============================================================================
# Host Compiler
# ============================================================================

set(
    CMAKE_C_COMPILER
    "C:/msys64/ucrt64/bin/cc.exe"
)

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
