# ============================================================================
# NxtCore CTest Common
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake configuration for common NxtCore CTest utilities.
#
# This directory contains reusable infrastructure shared by host-side
# NxtCore CTest executables.
#
# ============================================================================

# ============================================================================
# Common Test Library
# ============================================================================

add_library(
    nxtCtestCommon
    STATIC

    test_assert.c
)

# ============================================================================
# Include Directories
# ============================================================================

target_include_directories(
    nxtCtestCommon
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

