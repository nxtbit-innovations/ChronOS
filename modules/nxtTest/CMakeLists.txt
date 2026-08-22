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
# NxtTest
# ============================================================================

if(NXT_CONFIG_TEST_ENABLE)

    # ========================================================================
    # Test Framework
    # ========================================================================

    target_sources(
        nxtCore

        PRIVATE

            # ----------------------------------------------------------------
            # Test Framework
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test.c
            ${CMAKE_CURRENT_SOURCE_DIR}/core/nxt_test_task.c
            ${CMAKE_CURRENT_SOURCE_DIR}/transport/rtt/nxt_test_command.c
    )


    # ========================================================================
    # Event Flags Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_EVENT_FLAGS)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/event_flags/test_event_flags.c
        )

    endif()


    # ========================================================================
    # Mutex Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_MUTEX)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/mutex/test_mutex.c
        )

    endif()


    # ========================================================================
    # Scheduler Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_SCHEDULER)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/scheduler/test_scheduler.c
        )

    endif()


    # ========================================================================
    # Task Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_TASK)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/task/test_task.c
        )

    endif()


    # ========================================================================
    # Timer Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_TIMER)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/timer/test_timer.c
        )

    endif()


    # ========================================================================
    # Security / Validation Tests
    # ========================================================================

    if(NXT_CONFIG_TEST_SECURITY)

        target_sources(
            nxtCore

            PRIVATE

                ${CMAKE_CURRENT_SOURCE_DIR}/tests/security/test_security.c
        )

    endif()


    # ========================================================================
    # Include Directories
    # ========================================================================

    target_include_directories(
        nxtCore

        PRIVATE

            # ----------------------------------------------------------------
            # Public NxtTest API
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/include

            # ----------------------------------------------------------------
            # Generated headers
            # ----------------------------------------------------------------

            ${NXT_TEST_GENERATED_DIR}

            # ----------------------------------------------------------------
            # Test framework
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/core

            # ----------------------------------------------------------------
            # Test sources
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/tests

            # ----------------------------------------------------------------
            # Kernel-specific test helpers
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flags
            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task
            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer

            # ----------------------------------------------------------------
            # RTT / test transport
            # ----------------------------------------------------------------

            ${CMAKE_CURRENT_SOURCE_DIR}/transport/rtt
    )


    # ========================================================================
    # Compile Definitions
    # ========================================================================

    target_compile_definitions(
        nxtCore

        PRIVATE

            NXT_TEST_ENABLED

            NXT_TEST_VERSION_MAJOR=${NXT_TEST_VERSION_MAJOR}
            NXT_TEST_VERSION_MINOR=${NXT_TEST_VERSION_MINOR}
            NXT_TEST_VERSION_PATCH=${NXT_TEST_VERSION_PATCH}
    )


    # ========================================================================
    # Configuration Summary
    # ========================================================================

    message(STATUS "")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "NxtTest Configuration")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "Version       : ${NXT_TEST_VERSION}")
    message(STATUS "Event Flags   : ${NXT_CONFIG_TEST_EVENT_FLAGS}")
    message(STATUS "Mutex         : ${NXT_CONFIG_TEST_MUTEX}")
    message(STATUS "Scheduler     : ${NXT_CONFIG_TEST_SCHEDULER}")
    message(STATUS "Task          : ${NXT_CONFIG_TEST_TASK}")
    message(STATUS "Timer         : ${NXT_CONFIG_TEST_TIMER}")
    message(STATUS "Security      : ${NXT_CONFIG_TEST_SECURITY}")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "")

endif()
