# ============================================================================
# NxtTrace
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake build configuration for the NxtTrace subsystem.
#
# NxtTrace provides:
#
#   - Kernel trace event generation
#   - Trace event/message encoding
#   - Trace command processing
#   - Trace runtime management
#
# NxtTrace does NOT implement communication transports.
#
# Communication is handled by NxtChannel:
#
#       NxtTrace
#           |
#           v
#       NxtChannel
#           |
#           +---- RTT
#           +---- ITM
#           +---- UART
#           +---- USB
#           +---- CAN
#
# IMPORTANT:
#   NxtTrace is built as part of the NxtCore library.
#   NxtTrace does NOT create a separate static library.
#   All NxtTrace sources are added directly to the nxtCore target.
#   Final build artifact:
#       libnxtCore.a
#
# ============================================================================


# ============================================================================
# NxtTrace Configuration
# ============================================================================
#
# NxtTrace enable/disable configuration is controlled by:
#
#       config/nxt_config.h
#
# CMake only uses the configuration value to determine whether the NxtTrace
# source files should be included in the NxtCore build.
#
# ============================================================================

# ============================================================================
# NxtTrace Version
# ============================================================================

set(NXT_TRACE_VERSION_MAJOR 0 CACHE STRING "NxtTrace major version")
set(NXT_TRACE_VERSION_MINOR 1 CACHE STRING "NxtTrace minor version")
set(NXT_TRACE_VERSION_PATCH 0 CACHE STRING "NxtTrace patch version")

set(
    NXT_TRACE_VERSION
    "${NXT_TRACE_VERSION_MAJOR}.${NXT_TRACE_VERSION_MINOR}.${NXT_TRACE_VERSION_PATCH}"
)

message(STATUS "nxtTrace NXT_ENABLE_TESTS       : ${NXT_ENABLE_TESTS}")
if(NXT_ENABLE_TESTS)
    set(NXT_CONFIG_TEST_ENABLE  1 CACHE BOOL "NxtTrace Test Enabled")
endif()

message(STATUS "nxtTrace NXT_CONFIG_TEST_ENABLE       : ${NXT_CONFIG_TEST_ENABLE}")

# ============================================================================
# Generated Version Header
# ============================================================================
#
# Generates:
#     nxt_trace_version.h
#
# This header allows NxtTrace source code and applications to access the
# NxtTrace module version.
# ============================================================================

set(
    NXT_TRACE_GENERATED_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

file(
    MAKE_DIRECTORY
    ${NXT_TRACE_GENERATED_DIR}
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config/nxt_trace_version.h.in
    ${NXT_TRACE_GENERATED_DIR}/nxt_trace_version.h
    @ONLY
)

# ============================================================================
# NxtTrace Sources
# ============================================================================
if(NXT_CONFIG_TRACE_ENABLE)
    target_sources(
        nxtCore

        PRIVATE
            # ----------------------------------------------------------------
            # Trace Core
            # ----------------------------------------------------------------
            ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_trace.c
            ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_trace_command.c
    )

    # ========================================================================
    # Include Directories
    # ========================================================================
    target_include_directories(
        nxtCore

        PRIVATE
            # ----------------------------------------------------------------
            # Public NxtTrace headers
            # ----------------------------------------------------------------
            ${CMAKE_CURRENT_SOURCE_DIR}/include

            # ----------------------------------------------------------------
            # Internal NxtTrace implementation
            # ----------------------------------------------------------------
            ${CMAKE_CURRENT_SOURCE_DIR}/core

            # ----------------------------------------------------------------
            # Generated NxtTrace headers
            # ----------------------------------------------------------------
            ${NXT_TRACE_GENERATED_DIR}
    )

    # ========================================================================
    # Compile Definitions
    # ========================================================================
    target_compile_definitions(
        nxtCore

        PRIVATE
            NXT_TRACE_VERSION_MAJOR=${NXT_TRACE_VERSION_MAJOR}
            NXT_TRACE_VERSION_MINOR=${NXT_TRACE_VERSION_MINOR}
            NXT_TRACE_VERSION_PATCH=${NXT_TRACE_VERSION_PATCH}
    )
endif()
