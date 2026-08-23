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
# CONFIGURATION:
#
#   NxtTrace configuration is owned by Kconfig.
#   This CMake file consumes the generated CONFIG_* values and controls:
#       - Source selection
#       - Include directories
#       - Compile definitions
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

# ============================================================================
# Optional Trace Features
# ============================================================================
if(CONFIG_NXT_TRACE_TIMESTAMP_DWT)
    target_compile_definitions(
        nxtCore

        PRIVATE
            NXT_TRACE_TIMESTAMP_DWT
    )
endif()

if(CONFIG_NXT_TRACE_COMMANDS)
    target_compile_definitions(
        nxtCore

        PRIVATE
            NXT_TRACE_COMMANDS
    )
endif()

if(CONFIG_NXT_TRACE_DIAGNOSTICS)
    target_compile_definitions(
        nxtCore

        PRIVATE
            NXT_TRACE_DIAGNOSTICS
    )
endif()

# ============================================================================
# Configuration Summary
# ============================================================================
message(STATUS "")
message(STATUS "------------------------------------------------------------")
message(STATUS "NxtTrace Configuration")
message(STATUS "------------------------------------------------------------")
message(STATUS "Version              : ${NXT_TRACE_VERSION}")
message(STATUS "Enabled              : ${CONFIG_NXT_TRACE_ENABLE}")
message(STATUS "DWT Timestamp        : ${CONFIG_NXT_TRACE_TIMESTAMP_DWT}")
message(STATUS "Command Processing   : ${CONFIG_NXT_TRACE_COMMANDS}")
message(STATUS "Diagnostics          : ${CONFIG_NXT_TRACE_DIAGNOSTICS}")
message(STATUS "Event Buffer         : ${CONFIG_NXT_TRACE_EVENT_BUFFER_SIZE}")
message(STATUS "Response Buffer      : ${CONFIG_NXT_TRACE_RESPONSE_BUFFER_SIZE}")
message(STATUS "Maximum Events       : ${CONFIG_NXT_TRACE_MAX_EVENTS}")
message(STATUS "------------------------------------------------------------")
message(STATUS "")
