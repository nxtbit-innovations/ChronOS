# ============================================================================
# NxtChannel
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake build configuration for the NxtChannel module.
#
# NxtChannel provides a hardware-independent communication channel
# abstraction for NxtCore modules such as:
#
#     - NxtTrace
#     - NxtTest
#     - NxtCLI
#     - NxtDownload
#     - Future diagnostic/debug modules
#
# The channel layer is responsible for:
#
#     - Channel abstraction
#     - Channel registration
#     - Channel selection
#     - Read/write operations
#     - Backend capability management
#
# Hardware-specific implementation is delegated to channel backends.
#
# Architecture:
#
#                  NxtTrace / NxtTest / NxtCLI
#                              |
#                              v
#                       NxtChannel API
#                              |
#              +---------------+---------------+
#              |               |               |
#              v               v               v
#             RTT             UART             ITM
#              |               |               |
#              +---------------+---------------+
#                              |
#                              v
#                         NxtCore Port
#
# Design goals:
#     - Hardware independent
#     - No dependency on NxtTrace
#     - No dependency on NxtTest
#     - No dynamic allocation
#     - Deterministic behaviour
#     - Configurable at build time
#     - Multiple backends supported
#
# ============================================================================

# ============================================================================
# Version
# ============================================================================
set(NXT_CHANNEL_VERSION_MAJOR 0 CACHE STRING "NxtChannel major version")
set(NXT_CHANNEL_VERSION_MINOR 1 CACHE STRING "NxtChannel minor version")
set(NXT_CHANNEL_VERSION_PATCH 0 CACHE STRING "NxtChannel patch version")

set(
    NXT_CHANNEL_VERSION
    "${NXT_CHANNEL_VERSION_MAJOR}.${NXT_CHANNEL_VERSION_MINOR}.${NXT_CHANNEL_VERSION_PATCH}"
)

set(NXT_CONFIG_CHANNEL_RTT 1 CACHE BOOL "NxtChannel RTT")

# ============================================================================
# Generated Files
# ============================================================================
# set(
#     NXT_CHANNEL_GENERATED_DIR
#     ${CMAKE_CURRENT_BINARY_DIR}/generated
# )

# file(MAKE_DIRECTORY ${NXT_CHANNEL_GENERATED_DIR})

# configure_file(
#     ${CMAKE_CURRENT_SOURCE_DIR}/config/nxt_channel_config.h.in
#     ${NXT_CHANNEL_GENERATED_DIR}/nxt_channel_config.h
#     @ONLY
# )

# ============================================================================
# Core Sources
# ============================================================================
set(
    NXT_CHANNEL_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_channel.c
)

# ============================================================================
# Channel Backend Configuration
# ============================================================================
# Available backends:
#     NXT_CONFIG_CHANNEL_RTT
#     NXT_CONFIG_CHANNEL_UART - NOT IMPLEMENTED
#     NXT_CONFIG_CHANNEL_ITM  - NOT IMPLEMENTED
#
# A backend is compiled only when explicitly enabled.
# ============================================================================
# ----------------------------------------------------------------------------
# RTT Backend
# ----------------------------------------------------------------------------
if(NXT_CONFIG_CHANNEL_RTT)
    message(STATUS "NxtChannel: enabling RTT backend")
    list(APPEND NXT_CHANNEL_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/backend/rtt/nxt_channel_rtt.c
    )
endif()

# ----------------------------------------------------------------------------
# UART Backend
# ----------------------------------------------------------------------------
if(NXT_CONFIG_CHANNEL_UART)
    message(STATUS"NxtChannel: enabling UART backend")
    list(APPEND NXT_CHANNEL_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/uart/nxt_channel_uart.c
    )
endif()

# ----------------------------------------------------------------------------
# ITM / SWO Backend
# ----------------------------------------------------------------------------
if(NXT_CONFIG_CHANNEL_ITM)
    message(STATUS "NxtChannel: enabling ITM backend")
    list(APPEND NXT_CHANNEL_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/itm/nxt_channel_itm.c
    )
endif()


# ============================================================================
# Channel Library
# ============================================================================
add_library(
    nxtChannel
    STATIC
)


target_sources(
    nxtChannel
    PRIVATE
        ${NXT_CHANNEL_SOURCES}
)

# ============================================================================
# Public Interface
# ============================================================================
target_include_directories(
    nxtChannel
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${NXT_CHANNEL_GENERATED_DIR}
)

# ============================================================================
# Private Includes
# ============================================================================
target_include_directories(
    nxtChannel
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/core
        ${CMAKE_CURRENT_SOURCE_DIR}/backend
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/rtt
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/uart
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/itm
)

# ============================================================================
# Dependencies
# ============================================================================
#
# NxtChannel depends on the core/port abstraction.
# NxtChannel must NOT link against:
#     nxtTrace
#     nxtTest
# Those modules consume NxtChannel.
# ============================================================================
target_link_libraries(
    nxtChannel
    PUBLIC
        nxtCore
)

# ============================================================================
# Compiler Definitions
# ============================================================================
target_compile_definitions(
    nxtChannel
    PRIVATE
        NXT_CHANNEL_VERSION_MAJOR=${NXT_CHANNEL_VERSION_MAJOR}
        NXT_CHANNEL_VERSION_MINOR=${NXT_CHANNEL_VERSION_MINOR}
        NXT_CHANNEL_VERSION_PATCH=${NXT_CHANNEL_VERSION_PATCH}
)

# ============================================================================
# Backend Compile Definitions
# ============================================================================
if(NXT_CONFIG_CHANNEL_RTT)
    target_compile_definitions(
        nxtChannel
        PRIVATE
            NXT_CHANNEL_HAS_RTT=1
    )

endif()


if(NXT_CONFIG_CHANNEL_UART)
    target_compile_definitions(
        nxtChannel
        PRIVATE
            NXT_CHANNEL_HAS_UART=1
    )
endif()


if(NXT_CONFIG_CHANNEL_ITM)
    target_compile_definitions(
        nxtChannel
        PRIVATE
            NXT_CHANNEL_HAS_ITM=1
    )
endif()



# ============================================================================
# Library Alias
# ============================================================================
# Preferred dependency notation:
#     NxtCore::Channel
# ============================================================================
add_library(
    NxtCore::Channel
    ALIAS
    nxtChannel
)


# ============================================================================
# Configuration Summary
# ============================================================================
message(STATUS "")
message(STATUS "------------------------------------------------------------")
message(STATUS "NxtChannel Configuration")
message(STATUS "------------------------------------------------------------")
message(STATUS "Version : ${NXT_CHANNEL_VERSION}")
message(STATUS "RTT     : ${NXT_CONFIG_CHANNEL_RTT}")
message(STATUS "UART    : ${NXT_CONFIG_CHANNEL_UART}")
message(STATUS "ITM     : ${NXT_CONFIG_CHANNEL_ITM}")
message(STATUS "------------------------------------------------------------")
message(STATUS "")

add_custom_command(
    TARGET nxtChannel
    POST_BUILD

    COMMAND
        ${CMAKE_SIZE}
        $<TARGET_FILE:nxtChannel>

    COMMENT
        "nxtChannel size:"
)
