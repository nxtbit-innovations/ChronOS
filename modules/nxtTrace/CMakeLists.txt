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
# Dependency:
#
#       NxtTrace
#           |
#           v
#       NxtChannel
#           |
#           v
#       Channel Backend
#
# IMPORTANT:
#
#   NxtTrace is an optional module.
#   NxtCore does NOT depend on NxtTrace.
#
# ============================================================================


# ============================================================================
# NxtTrace Configuration
# ============================================================================

set(
    NXT_CONFIG_TRACE
    1
    CACHE BOOL
    "Enable NxtTrace"
)


# ============================================================================
# NxtTrace Version
# ============================================================================

set(
    NXT_TRACE_VERSION_MAJOR
    0
    CACHE STRING
    "NxtTrace major version"
)

set(
    NXT_TRACE_VERSION_MINOR
    1
    CACHE STRING
    "NxtTrace minor version"
)

set(
    NXT_TRACE_VERSION_PATCH
    0
    CACHE STRING
    "NxtTrace patch version"
)

set(
    NXT_TRACE_VERSION
    "${NXT_TRACE_VERSION_MAJOR}.${NXT_TRACE_VERSION_MINOR}.${NXT_TRACE_VERSION_PATCH}"
)


# ============================================================================
# Generated Files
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
# Source Files
# ============================================================================

set(
    NXT_TRACE_SOURCES

    # ------------------------------------------------------------------------
    # Trace Core
    # ------------------------------------------------------------------------
    ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_trace.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_trace_command.c
)

# ============================================================================
# NxtTrace Library
# ============================================================================

add_library(
    nxtTrace
    STATIC
)

target_sources(
    nxtTrace
    PRIVATE
        ${NXT_TRACE_SOURCES}
)


# ============================================================================
# Public Alias
# ============================================================================

add_library(
    NxtCore::Trace
    ALIAS
    nxtTrace
)


# ============================================================================
# Include Directories
# ============================================================================

target_include_directories(
    nxtTrace

    PUBLIC

        # Public NxtTrace API
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>

        # Generated headers
        $<BUILD_INTERFACE:${NXT_TRACE_GENERATED_DIR}>

    PRIVATE

        # Internal implementation
        ${CMAKE_CURRENT_SOURCE_DIR}/core
)


# ============================================================================
# Dependencies
# ============================================================================
#
# NxtTrace uses NxtChannel for communication.
#
# NxtTrace does NOT directly depend on RTT, ITM, UART, etc.
#
# The selected communication backend is an implementation detail of
# NxtChannel.
#
# ============================================================================

target_link_libraries(
    nxtTrace
    PUBLIC
        nxtChannel
)


# ============================================================================
# Compile Definitions
# ============================================================================

target_compile_definitions(
    nxtTrace

    PRIVATE

        NXT_TRACE_VERSION_MAJOR=${NXT_TRACE_VERSION_MAJOR}
        NXT_TRACE_VERSION_MINOR=${NXT_TRACE_VERSION_MINOR}
        NXT_TRACE_VERSION_PATCH=${NXT_TRACE_VERSION_PATCH}
)


# ============================================================================
# Size Report
# ============================================================================

add_custom_command(
    TARGET nxtTrace
    POST_BUILD

    COMMAND
        ${CMAKE_SIZE}
        $<TARGET_FILE:nxtTrace>

    COMMENT
        "NxtTrace size:"
)
