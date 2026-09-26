# ============================================================================
# NxtCore CTest
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake configuration for NxtCore host-side CTest tests.
#
# NxtCore CTest provides host-side tests for kernel components that can be
# validated independently of the target architecture.
#
# Hardware-dependent tests remain part of the NxtTest embedded test module.
#
# ============================================================================

cmake_minimum_required(
    VERSION 3.20
)

project(
    NxtCoreCTest
    LANGUAGES C
)

# ============================================================================ 
# NxtCore Source Root 
# ============================================================================ 

get_filename_component( 
    NXTCORE_ROOT 
    ${CMAKE_CURRENT_SOURCE_DIR}/../.. 
    ABSOLUTE 
)

# ============================================================================
# Testing
# ============================================================================

include(
    CTest
)


# ============================================================================
# NxtCore CTest Configuration
# ============================================================================
add_library(
    nxtCtestNxtCore
    INTERFACE
)

target_include_directories(
    nxtCtestNxtCore
    INTERFACE

    ${NXTCORE_ROOT}/tests/ctest/config
    ${NXTCORE_ROOT}/kernel/core
)

# ============================================================================
# Test Infrastructure
# ============================================================================

if(BUILD_TESTING)

    add_subdirectory(
        common
    )

    add_subdirectory(
        kernel
    )

endif()

