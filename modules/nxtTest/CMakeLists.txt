# ============================================================================
# NxtTest
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake build configuration for the NxtTest framework.
#
# NxtTest provides:
#
#   - Test framework
#   - Test task management
#   - Kernel component tests
#   - RTT test transport
#
# Dependency:
#
#       nxtTest
#          |
#          +----> nxtCore
#          |
#          +----> nxtTrace
#
# NxtTest is a development and verification component.
#
# It should normally be disabled for production firmware.
#
# ============================================================================


# ============================================================================
# NxtTest Configuration
# ============================================================================

set(
    NXT_CONFIG_TEST_EVENT_FLAGS
    1
    CACHE BOOL
    "Enable Event Flags tests"
)

set(
    NXT_CONFIG_TEST_MUTEX
    1
    CACHE BOOL
    "Enable Mutex tests"
)

set(
    NXT_CONFIG_TEST_SCHEDULER
    1
    CACHE BOOL
    "Enable Scheduler tests"
)

set(
    NXT_CONFIG_TEST_TASK
    1
    CACHE BOOL
    "Enable Task tests"
)

set(
    NXT_CONFIG_TEST_TIMER
    1
    CACHE BOOL
    "Enable Timer tests"
)


# ============================================================================
# NxtTest Version
# ============================================================================

set(
    NXT_TEST_VERSION_MAJOR
    0
    CACHE STRING
    "NxtTest major version"
)

set(
    NXT_TEST_VERSION_MINOR
    1
    CACHE STRING
    "NxtTest minor version"
)

set(
    NXT_TEST_VERSION_PATCH
    0
    CACHE STRING
    "NxtTest patch version"
)

set(
    NXT_TEST_VERSION
    "${NXT_TEST_VERSION_MAJOR}.${NXT_TEST_VERSION_MINOR}.${NXT_TEST_VERSION_PATCH}"
)


# ============================================================================
# Generated Headers
# ============================================================================

set(
    NXT_TEST_GENERATED_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

file(
    MAKE_DIRECTORY
    ${NXT_TEST_GENERATED_DIR}
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config/nxt_test_version.h.in
    ${NXT_TEST_GENERATED_DIR}/nxt_test_version.h
    @ONLY
)


# ============================================================================
# Source Files
# ============================================================================

set(
    NXT_TEST_SOURCES

    # ------------------------------------------------------------------------
    # Test Framework
    # ------------------------------------------------------------------------
    ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test_task.c
)


# ============================================================================
# Event Flags Tests
# ============================================================================

if(NXT_CONFIG_TEST_EVENT_FLAGS)

    list(
        APPEND
        NXT_TEST_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/tests/event_flags/test_event_flags.c
    )

endif()


# ============================================================================
# Mutex Tests
# ============================================================================

if(NXT_CONFIG_TEST_MUTEX)

    list(
        APPEND
        NXT_TEST_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/tests/mutex/test_mutex.c
    )

endif()


# ============================================================================
# Scheduler Tests
# ============================================================================

if(NXT_CONFIG_TEST_SCHEDULER)

    list(
        APPEND
        NXT_TEST_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler.c
    )

endif()


# ============================================================================
# Task Tests
# ============================================================================

if(NXT_CONFIG_TEST_TASK)

    list(
        APPEND
        NXT_TEST_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/tests/task/test_task.c
    )

endif()


# ============================================================================
# Timer Tests
# ============================================================================

if(NXT_CONFIG_TEST_TIMER)

    list(
        APPEND
        NXT_TEST_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/tests/timer/test_timer.c
    )

endif()


# ============================================================================
# NxtTest Library
# ============================================================================
add_library(
    nxtTest
    STATIC
)

target_sources(
    nxtTest

    PRIVATE
        ${NXT_TEST_SOURCES}
)


# ============================================================================
# Public Alias
# ============================================================================
add_library(
    NxtCore::Test
    ALIAS
    nxtTest
)


# ============================================================================
# Include Directories
# ============================================================================
target_include_directories(
    nxtTest

    PUBLIC
        # Public NxtTest API
        ${CMAKE_CURRENT_SOURCE_DIR}/include

        # Generated headers
        ${NXT_TEST_GENERATED_DIR}
    PRIVATE
        # Test framework
        ${CMAKE_CURRENT_SOURCE_DIR}/core

        # Test sources
        ${CMAKE_CURRENT_SOURCE_DIR}/tests

        # Kernel-specific test helpers
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flags
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer

        # RTT transport
        ${CMAKE_CURRENT_SOURCE_DIR}/rtt
)


# ============================================================================
# Dependencies
# ============================================================================
#
# NxtTest requires both the RTOS kernel and tracing subsystem.
#
# ============================================================================

target_link_libraries(
    nxtTest

    PUBLIC
        nxtCore

    PRIVATE
        nxtTrace
)

if(NXT_CONFIG_TRACE_ENABLE)
    target_link_libraries(
        nxtTest
        PRIVATE
            NxtCore::Trace
    )
endif()


# ============================================================================
# Compile Definitions
# ============================================================================
target_compile_definitions(
    nxtTest
    PUBLIC
        NXT_TEST_ENABLED
    PRIVATE
        NXT_TEST_VERSION_MAJOR=${NXT_TEST_VERSION_MAJOR}
        NXT_TEST_VERSION_MINOR=${NXT_TEST_VERSION_MINOR}
        NXT_TEST_VERSION_PATCH=${NXT_TEST_VERSION_PATCH}
)


# ============================================================================
# Size Report
# ============================================================================
add_custom_command(
    TARGET nxtTest
    POST_BUILD

    COMMAND
        ${CMAKE_SIZE}
        $<TARGET_FILE:nxtTest>

    COMMENT
        "NxtTest size:"
)
