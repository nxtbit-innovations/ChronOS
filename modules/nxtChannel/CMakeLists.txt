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
# IMPORTANT:
#
#   NxtChannel is built as part of the NxtCore library.
#
#   NxtChannel does NOT create a separate static library.
#
#   All NxtChannel sources are added directly to the nxtCore target.
#
#   Final build artifact:
#
#       libnxtCore.a
#
# ============================================================================


# ============================================================================
# NxtChannel Version
# ============================================================================

set(
    NXT_CHANNEL_VERSION_MAJOR
    0
    CACHE STRING
    "NxtChannel major version"
)

set(
    NXT_CHANNEL_VERSION_MINOR
    1
    CACHE STRING
    "NxtChannel minor version"
)

set(
    NXT_CHANNEL_VERSION_PATCH
    0
    CACHE STRING
    "NxtChannel patch version"
)

set(
    NXT_CHANNEL_VERSION
    "${NXT_CHANNEL_VERSION_MAJOR}.${NXT_CHANNEL_VERSION_MINOR}.${NXT_CHANNEL_VERSION_PATCH}"
)


set(
    NXT_CONFIG_CHANNEL_RTT
    1
    CACHE BOOL
    "NxtChannel patch version"
)

# ============================================================================
# Core Sources
# ============================================================================

if(NXT_CONFIG_CHANNEL_ENABLE)

    target_sources(
        nxtCore

        PRIVATE

            # ----------------------------------------------------------------
            # Channel Core
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_channel.c
    )


    # ========================================================================
    # Channel Backends
    # ========================================================================

    # ------------------------------------------------------------------------
    # RTT Backend
    # ------------------------------------------------------------------------

    if(NXT_CONFIG_CHANNEL_RTT)

        message(STATUS "NxtChannel: enabling RTT backend")

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/backend/rtt/nxt_channel_rtt.c
        )

        target_compile_definitions(
            nxtCore

            PRIVATE
                NXT_CHANNEL_HAS_RTT=1
        )

    endif()


    # ------------------------------------------------------------------------
    # UART Backend
    # ------------------------------------------------------------------------

    if(NXT_CONFIG_CHANNEL_UART)

        message(STATUS "NxtChannel: enabling UART backend")

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/backend/uart/nxt_channel_uart.c
        )

        target_compile_definitions(
            nxtCore

            PRIVATE
                NXT_CHANNEL_HAS_UART=1
        )

    endif()


    # ------------------------------------------------------------------------
    # ITM / SWO Backend
    # ------------------------------------------------------------------------

    if(NXT_CONFIG_CHANNEL_ITM)

        message(STATUS "NxtChannel: enabling ITM backend")

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/backend/itm/nxt_channel_itm.c
        )

        target_compile_definitions(
            nxtCore

            PRIVATE
                NXT_CHANNEL_HAS_ITM=1
        )

    endif()


    # ========================================================================
    # Include Directories
    # ========================================================================

    target_include_directories(
        nxtCore

        PRIVATE

            # ----------------------------------------------------------------
            # Public Channel API
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/include

            # ----------------------------------------------------------------
            # Channel Core
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/core

            # ----------------------------------------------------------------
            # Backend Base
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/backend

            # ----------------------------------------------------------------
            # RTT Backend
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/backend/rtt

            # ----------------------------------------------------------------
            # UART Backend
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/backend/uart

            # ----------------------------------------------------------------
            # ITM Backend
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/backend/itm
    )


    # ========================================================================
    # Version Compile Definitions
    # ========================================================================

    target_compile_definitions(
        nxtCore

        PRIVATE

            NXT_CHANNEL_VERSION_MAJOR=${NXT_CHANNEL_VERSION_MAJOR}
            NXT_CHANNEL_VERSION_MINOR=${NXT_CHANNEL_VERSION_MINOR}
            NXT_CHANNEL_VERSION_PATCH=${NXT_CHANNEL_VERSION_PATCH}
    )


    # ========================================================================
    # Configuration Summary
    # ========================================================================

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

endif()