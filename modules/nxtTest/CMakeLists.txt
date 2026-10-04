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
#   - Runtime verification
#
# NxtTest is a development and verification component.
#
# IMPORTANT:
#
#   NxtTest is built as part of the NxtCore library.
#
#   NxtTest does NOT create a separate static library.
#
#   All NxtTest sources are added directly to the nxtCore target.
#
#   Production builds should normally disable NxtTest.
#
#   Final build artifact:
#
#       libnxtCore.a
#
# CONFIGURATION:
#
#   NxtTest configuration is owned by Kconfig.
#
#   This CMake file consumes the generated CONFIG_* values and controls:
#
#       - Source selection
#       - Include directories
#       - Compile definitions
#
#   The configuration source of truth is:
#
#       Kconfig -> .config -> generated configuration
#
# ============================================================================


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
# Generated Version Header
# ============================================================================
#
# Generates:
#
#     nxt_test_version.h
#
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
# NxtTest Core
# ============================================================================
#
# NxtTest is included by the top-level CMake only when:
#
#     CONFIG_NXT_TEST_ENABLE=y
#
# Therefore no additional module-enable check is required here.
#
# ============================================================================

target_sources(
    nxtCore

    PRIVATE

        # --------------------------------------------------------------------
        # Test Framework
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test.c
        ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test_task.c

        # --------------------------------------------------------------------
        # Test Transport
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/transport/rtt/nxt_test_command.c
)


# ============================================================================
# Event Flags Tests
# ============================================================================

if(CONFIG_NXT_TEST_EVENT_FLAGS)

    message(STATUS "NxtTest: enabling Event Flags tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/event_flags/test_event_flags.c
    )

endif()


# ============================================================================
# Mutex Tests
# ============================================================================

if(CONFIG_NXT_TEST_MUTEX)

    message(STATUS "NxtTest: enabling Mutex tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/mutex/test_mutex.c
    )

endif()


# ============================================================================
# Scheduler Tests
# ============================================================================

if(CONFIG_NXT_TEST_SCHEDULER)

    message(STATUS "NxtTest: enabling Scheduler tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_basic.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_preemption.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_round_robin.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_delay.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_suspend_resume.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_three_priorities.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_execution.c
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler_invalid.c
    )

endif()


# ============================================================================
# List Unit Tests
# ============================================================================

if(CONFIG_NXT_TEST_ENABLE)

    message(STATUS "NxtTest: enabling List unit tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/untis/test_list.c
    )

endif()


# ============================================================================
# Task Tests
# ============================================================================

if(CONFIG_NXT_TEST_TASK)

    message(STATUS "NxtTest: enabling Task tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/task/test_task.c
    )

endif()


# ============================================================================
# Timer Tests
# ============================================================================

if(CONFIG_NXT_TEST_TIMER)

    message(STATUS "NxtTest: enabling Timer tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/timer/test_timer.c
    )

endif()


# ============================================================================
# Security / Validation Tests
# ============================================================================

if(CONFIG_NXT_TEST_SECURITY)

    message(STATUS "NxtTest: enabling Security / Validation tests")

    target_sources(
        nxtCore

        PRIVATE

            ${CMAKE_CURRENT_SOURCE_DIR}/tests/security/test_security.c
    )

endif()


# ============================================================================
# Include Directories
# ============================================================================

target_include_directories(
    nxtCore

    PRIVATE

        # --------------------------------------------------------------------
        # Public NxtTest API
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/include

        # --------------------------------------------------------------------
        # Generated Headers
        # --------------------------------------------------------------------

        ${NXT_TEST_GENERATED_DIR}

        # --------------------------------------------------------------------
        # Test Framework
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/core

        # --------------------------------------------------------------------
        # Test Sources
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/tests

        # --------------------------------------------------------------------
        # Kernel-specific Test Helpers
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flags
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer

        # --------------------------------------------------------------------
        # RTT / Test Transport
        # --------------------------------------------------------------------

        ${CMAKE_CURRENT_SOURCE_DIR}/transport/rtt
)


# ============================================================================
# Compile Definitions
# ============================================================================
#
# NXT_TEST_ENABLED is an implementation/build marker.
#
# Configuration options themselves are provided by Kconfig and generated
# into the NxtCore configuration header.
#
# ============================================================================

target_compile_definitions(
    nxtCore

    PRIVATE

        NXT_TEST_ENABLED

        NXT_TEST_VERSION_MAJOR=${NXT_TEST_VERSION_MAJOR}
        NXT_TEST_VERSION_MINOR=${NXT_TEST_VERSION_MINOR}
        NXT_TEST_VERSION_PATCH=${NXT_TEST_VERSION_PATCH}
)


# ============================================================================
# Configuration Summary
# ============================================================================

message(STATUS "")
message(STATUS "------------------------------------------------------------")
message(STATUS "NxtTest Configuration")
message(STATUS "------------------------------------------------------------")
message(STATUS "Version       : ${NXT_TEST_VERSION}")
message(STATUS "Enabled       : ${CONFIG_NXT_TEST_ENABLE}")
message(STATUS "Event Flags   : ${CONFIG_NXT_TEST_EVENT_FLAGS}")
message(STATUS "Mutex         : ${CONFIG_NXT_TEST_MUTEX}")
message(STATUS "Scheduler     : ${CONFIG_NXT_TEST_SCHEDULER}")
message(STATUS "Task          : ${CONFIG_NXT_TEST_TASK}")
message(STATUS "Timer         : ${CONFIG_NXT_TEST_TIMER}")
message(STATUS "Security      : ${CONFIG_NXT_TEST_SECURITY}")
message(STATUS "------------------------------------------------------------")
message(STATUS "")
