# ============================================================================
# NxtCore
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   CMake build configuration for the NxtCore-SRT RTOS kernel.
#
# NxtCore provides:
#
#   - Kernel core
#   - Task management
#   - Scheduler
#   - Synchronization primitives
#   - Software timers
#   - IPC
#   - Memory management
#   - Syscall subsystem
#   - Architecture port
#   - Public API
#
# Optional development modules:
#
#   - NxtTrace
#   - NxtTest
#
# Dependency architecture:
#
#       NxtTrace  -----> NxtCore
#       NxtTest   -----> NxtCore
#       NxtTest   -----> NxtTrace
#
# IMPORTANT:
#
#   NxtCore MUST NOT link against NxtTrace or NxtTest.
#
#   NxtCore may include NxtTrace headers when tracing is enabled, but the
#   final application is responsible for linking NxtTrace.
#
# ============================================================================


# ============================================================================
# NxtCore Library
# ============================================================================

add_library(nxtCore STATIC)


# ============================================================================
# Public Alias
# ============================================================================
#
# External users can use:
#
#     target_link_libraries(app PRIVATE NxtCore::Core)
#
# ============================================================================

add_library(NxtCore::Core ALIAS nxtCore)


# ============================================================================
# NxtCore Version
# ============================================================================

set(NXT_VERSION_MAJOR 0 CACHE STRING
    "NxtCore major version"
)

set(NXT_VERSION_MINOR 1 CACHE STRING
    "NxtCore minor version"
)

set(NXT_VERSION_PATCH 0 CACHE STRING
    "NxtCore patch version"
)

set(
    NXT_VERSION
    "${NXT_VERSION_MAJOR}.${NXT_VERSION_MINOR}.${NXT_VERSION_PATCH}"
    CACHE STRING
    "NxtCore version"
)


# ============================================================================
# General Configuration
# ============================================================================

set(NXT_CONFIG_MAX_TASKS
    4
    CACHE STRING
    "Maximum number of tasks"
)

set(NXT_CONFIG_STACK_SIZE
    256
    CACHE STRING
    "Default task stack size in words"
)

set(NXT_CONFIG_USE_IDLE_TASK
    1
    CACHE BOOL
    "Enable idle task"
)


# ============================================================================
# Scheduler Configuration
# ============================================================================

set(NXT_CONFIG_SCHEDULER_POLICY
    NXT_SCHED_POLICY_PRIORITY_RR
    CACHE STRING
    "Scheduler policy"
)

set(NXT_CONFIG_PREEMPTIVE
    1
    CACHE BOOL
    "Enable preemptive scheduling"
)

set(NXT_CONFIG_ROUND_ROBIN
    1
    CACHE BOOL
    "Enable round robin scheduling"
)

set(NXT_CONFIG_TIME_SLICE_TICKS
    10
    CACHE STRING
    "Scheduler time slice in ticks"
)

set(NXT_CONFIG_MAX_PRIORITY
    8
    CACHE STRING
    "Maximum scheduler priority levels"
)


# ============================================================================
# System Timing
# ============================================================================

set(NXT_CONFIG_TICK_FREQUENCY_HZ
    1000
    CACHE STRING
    "System tick frequency in Hz"
)


# ============================================================================
# Stack Protection
# ============================================================================

set(NXT_CONFIG_STACK_OVERFLOW_CHECK
    1
    CACHE BOOL
    "Enable stack overflow detection"
)

set(NXT_CONFIG_STACK_WATERMARK
    1
    CACHE BOOL
    "Enable stack watermark tracking"
)

set(NXT_CONFIG_STACK_CANARY
    1
    CACHE BOOL
    "Enable stack canary"
)


# ============================================================================
# Statistics
# ============================================================================

set(NXT_CONFIG_CPU_STATS_ENABLE
    1
    CACHE BOOL
    "Enable CPU statistics"
)


# ============================================================================
# Kernel Components
# ============================================================================

set(NXT_CONFIG_MUTEX_ENABLE
    1
    CACHE BOOL
    "Enable mutex support"
)

set(NXT_CONFIG_EVENT_FLAGS_ENABLE
    1
    CACHE BOOL
    "Enable event flags support"
)

set(NXT_CONFIG_TIMER_ENABLE
    1
    CACHE BOOL
    "Enable software timers"
)

set(NXT_CONFIG_MEMPOOL_ENABLE
    1
    CACHE BOOL
    "Enable memory pools"
)

set(NXT_CONFIG_MAILBOX_ENABLE
    1
    CACHE BOOL
    "Enable mailbox"
)

set(NXT_CONFIG_QUEUE_ENABLE
    1
    CACHE BOOL
    "Enable queue"
)

set(NXT_CONFIG_SEMAPHORE_ENABLE
    1
    CACHE BOOL
    "Enable semaphore"
)


# ============================================================================
# Mutex Configuration
# ============================================================================

set(NXT_CONFIG_MUTEX_RECURSIVE
    1
    CACHE BOOL
    "Enable recursive mutex"
)

set(NXT_CONFIG_MUTEX_TIMEOUT
    1
    CACHE BOOL
    "Enable mutex timeout"
)

set(NXT_CONFIG_MUTEX_PRIORITY_INHERITANCE
    0
    CACHE BOOL
    "Enable mutex priority inheritance"
)


# ============================================================================
# Software Timer Configuration
# ============================================================================

set(NXT_CONFIG_MAX_TIMERS
    8
    CACHE STRING
    "Maximum number of software timers"
)


# ============================================================================
# Trace Configuration
# ============================================================================
#
# These variables are defined here because NxtCore source code uses the
# trace configuration.
#
# NxtCore itself does NOT link to NxtTrace.
#
# ============================================================================

if(DEFINED NXT_ENABLE_TRACE)
    set(NXT_CONFIG_TRACE_ENABLE
        ${NXT_ENABLE_TRACE}
        CACHE BOOL
        "Enable NxtTrace integration"
        FORCE
    )
else()
    set(NXT_CONFIG_TRACE_ENABLE
        0
        CACHE BOOL
        "Enable NxtTrace integration"
    )
endif()

if(DEFINED NXT_ENABLE_CHANNEL)
    set(NXT_CONFIG_CHANNEL_ENABLE
        ${NXT_ENABLE_CHANNEL}
        CACHE BOOL
        "Enable NxtTransport layer"
        FORCE
    )
else()
    set(NXT_CONFIG_CHANNEL_ENABLE
        0
        CACHE BOOL
        "Enable NxtTransport layer"
    )
endif()

set(NXT_CONFIG_TRACE_RTT
    1
    CACHE BOOL
    "Enable SEGGER RTT trace backend"
)

set(NXT_CONFIG_TRACE_ITM
    0
    CACHE BOOL
    "Enable ARM ITM trace backend"
)

set(NXT_CONFIG_TRACE_BACKEND
    NXT_TRACE_BACKEND_RTT
    CACHE STRING
    "Default trace backend"
)

set(NXT_CONFIG_TRACE_TIMESTAMP_DWT
    1
    CACHE BOOL
    "Enable DWT trace timestamp"
)

set(NXT_CONFIG_TRACE_ITM_TIMEOUT
    1000
    CACHE STRING
    "Maximum ITM wait cycles"
)

set(NXT_CONFIG_TRACE_RTT_BUFFER_SIZE
    6144
    CACHE STRING
    "RTT trace buffer size"
)

set(NXT_CONFIG_TRACE_RESPONSE_BUFFER_SIZE
    2048
    CACHE STRING
    "RTT response buffer size"
)

set(NXT_CONFIG_TRACE_RTT_BUFFER_COUNT
    2
    CACHE STRING
    "Number of RTT buffers"
)


# ============================================================================
# Syscall Configuration
# ============================================================================

set(NXT_CONFIG_SYSCALL_ENABLE
    1
    CACHE BOOL
    "Enable syscall support"
)

set(NXT_CONFIG_SYSCALL_VALIDATE
    1
    CACHE BOOL
    "Enable syscall validation"
)


# ============================================================================
# Test Configuration
# ============================================================================
#
# Test configuration is defined here so that the top-level project controls
# whether the NxtTest module is built.
#
# NxtCore itself does NOT depend on NxtTest.
#
# ============================================================================

if(DEFINED NXT_ENABLE_TESTS)
    set(NXT_CONFIG_TEST_ENABLE
        ${NXT_ENABLE_TESTS}
        CACHE BOOL
        "Enable NxtTest framework"
        FORCE
    )
else()
    set(NXT_CONFIG_TEST_ENABLE
        0
        CACHE BOOL
        "Enable NxtTest framework"
    )
endif()

set(NXT_CONFIG_TEST_EVENT_FLAGS
    1
    CACHE BOOL
    "Enable Event Flags tests"
)

set(NXT_CONFIG_TEST_MUTEX
    1
    CACHE BOOL
    "Enable Mutex tests"
)

set(NXT_CONFIG_TEST_SCHEDULER
    1
    CACHE BOOL
    "Enable Scheduler tests"
)

set(NXT_CONFIG_TEST_TASK
    1
    CACHE BOOL
    "Enable Task tests"
)

set(NXT_CONFIG_TEST_TIMER
    1
    CACHE BOOL
    "Enable Timer tests"
)

set(NXT_CONFIG_TEST_SECURITY
    1
    CACHE BOOL
    "Enable Security validation tests"
)


# ============================================================================
# Generated Configuration
# ============================================================================

set(
    NXT_GENERATED_CONFIG_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

file(MAKE_DIRECTORY
    ${NXT_GENERATED_CONFIG_DIR}
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config/nxt_config.h.in
    ${NXT_GENERATED_CONFIG_DIR}/nxt_config.h
    @ONLY
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config/nxt_version.h.in
    ${NXT_GENERATED_CONFIG_DIR}/nxt_version.h
    @ONLY
)


# ============================================================================
# Source Lists
# ============================================================================

set(NXTCORE_SOURCES)


# ============================================================================
# Kernel Core
# ============================================================================

set(NXTCORE_KERNEL_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_kernel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_object.c

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_idle_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_stack.c

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils/nxt_list.c

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic/nxt_panic.c

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats/nxt_cpu_stats.c
)


# ============================================================================
# Scheduler
# ============================================================================

set(NXTCORE_SCHEDULER_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler_policy.c

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_edf.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_fixed_priority.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_priority_rr.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_rms.c
)


# ============================================================================
# Timers
# ============================================================================

set(NXTCORE_TIMER_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timeout.c
)

if(NXT_CONFIG_TIMER_ENABLE)

    list(APPEND NXTCORE_TIMER_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timer.c
    )

endif()


# ============================================================================
# Synchronization
# ============================================================================

set(NXTCORE_SYNC_SOURCES)


# ----------------------------------------------------------------------------
# Mutex
# ----------------------------------------------------------------------------

if(NXT_CONFIG_MUTEX_ENABLE)

    list(APPEND NXTCORE_SYNC_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex/nxt_mutex.c
    )

endif()


# ----------------------------------------------------------------------------
# Event Flags
# ----------------------------------------------------------------------------

if(NXT_CONFIG_EVENT_FLAGS_ENABLE)

    list(APPEND NXTCORE_SYNC_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flag/nxt_event_flags.c
    )

endif()


# ----------------------------------------------------------------------------
# Semaphore
# ----------------------------------------------------------------------------

if(NXT_CONFIG_SEMAPHORE_ENABLE)

    list(APPEND NXTCORE_SYNC_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/semaphore/nxt_semaphore.c
    )

endif()


# ============================================================================
# IPC
# ============================================================================

set(NXTCORE_IPC_SOURCES)


if(NXT_CONFIG_MAILBOX_ENABLE)

    list(APPEND NXTCORE_IPC_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mailbox/nxt_mailbox.c
    )

endif()


if(NXT_CONFIG_QUEUE_ENABLE)

    list(APPEND NXTCORE_IPC_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/queue/nxt_queue.c
    )

endif()


# ============================================================================
# Memory
# ============================================================================

set(NXTCORE_MEMORY_SOURCES)


if(NXT_CONFIG_MEMPOOL_ENABLE)

    list(APPEND NXTCORE_MEMORY_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory/nxt_mempool.c
    )

endif()


# ============================================================================
# Syscall
# ============================================================================

set(NXTCORE_SYSCALL_SOURCES)


if(NXT_CONFIG_SYSCALL_ENABLE)

    list(APPEND NXTCORE_SYSCALL_SOURCES

        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall.c
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_handler.c
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_table.c
    )

    if(NXT_CONFIG_SYSCALL_VALIDATE)

        list(APPEND NXTCORE_SYSCALL_SOURCES

            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_validate.c
        )

    endif()

endif()


# ============================================================================
# Architecture / Port
# ============================================================================

set(NXTCORE_PORT_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port.c

    # Assembly is supplied by the board/application target.
    #
    # ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port_asm.s
)


# ============================================================================
# Public API
# ============================================================================

set(NXTCORE_API_SOURCES

    ${CMAKE_CURRENT_SOURCE_DIR}/api/nxt_api.c
)


# ============================================================================
# Combine Sources
# ============================================================================

list(APPEND NXTCORE_SOURCES

    ${NXTCORE_KERNEL_SOURCES}
    ${NXTCORE_SCHEDULER_SOURCES}
    ${NXTCORE_TIMER_SOURCES}
    ${NXTCORE_SYNC_SOURCES}
    ${NXTCORE_IPC_SOURCES}
    ${NXTCORE_MEMORY_SOURCES}
    ${NXTCORE_SYSCALL_SOURCES}
    ${NXTCORE_PORT_SOURCES}
    ${NXTCORE_API_SOURCES}
)


# ============================================================================
# Add Sources
# ============================================================================

target_sources(
    nxtCore
    PRIVATE
        ${NXTCORE_SOURCES}
)


# ============================================================================
# Include Directories
# ============================================================================

target_include_directories(
    nxtCore

    PUBLIC

        # Generated configuration
        ${NXT_GENERATED_CONFIG_DIR}

        # Public API
        ${CMAKE_CURRENT_SOURCE_DIR}/api

        # Configuration
        ${CMAKE_CURRENT_SOURCE_DIR}/config

        # Kernel
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flag
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mailbox
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/queue
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/semaphore

        # Syscall
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall

        # Port
        ${CMAKE_CURRENT_SOURCE_DIR}/port

        # CMSIS
        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Core/Include
        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
)


# ============================================================================
# NxtTrace Header Integration
# ============================================================================
#
# NxtCore source files may use:
#
#     NXTRACE_EVENT_OBJECT(...)
#
# Therefore the NxtTrace public headers must be visible during compilation.
#
# This is intentionally an INCLUDE dependency only.
#
# NxtCore does NOT link to nxtTrace.
#
# ============================================================================

target_include_directories(
    nxtCore
    PRIVATE

        ${CMAKE_CURRENT_SOURCE_DIR}/modules/nxtTrace/include
        ${CMAKE_CURRENT_BINARY_DIR}/modules/nxtTrace/generated
        ${CMAKE_CURRENT_SOURCE_DIR}/modules/nxtTransport/include
        ${CMAKE_CURRENT_BINARY_DIR}/modules/nxtTransport/generated
)


# ============================================================================
# Compile Definitions
# ============================================================================

target_compile_definitions(
    nxtCore

    PUBLIC
        NXT_CONFIGURED
)


# ============================================================================
# Optional Modules
# ============================================================================
#
# IMPORTANT:
#
# nxtCore already exists at this point.
#
# NxtTrace can therefore safely link:
#
#     nxtTrace -> nxtCore
#
# NxtTest can safely link:
#
#     nxtTest -> nxtCore
#     nxtTest -> nxtTrace
#
# ============================================================================
# ----------------------------------------------------------------------------
# NxtChannel
# ----------------------------------------------------------------------------
if(NXT_CONFIG_CHANNEL_ENABLE)
    add_subdirectory(modules/nxtChannel)
endif()

# ----------------------------------------------------------------------------
# NxtTest
# ----------------------------------------------------------------------------
if(NXT_CONFIG_TEST_ENABLE)
    add_subdirectory(modules/nxtTest)
endif()

# ----------------------------------------------------------------------------
# NxtTrace
# ----------------------------------------------------------------------------
if(NXT_CONFIG_TRACE_ENABLE)
    add_subdirectory(modules/nxtTrace)
endif()



# ============================================================================
# Size Report
# ============================================================================

add_custom_command(
    TARGET nxtCore
    POST_BUILD

    COMMAND
        ${CMAKE_SIZE}
        $<TARGET_FILE:nxtCore>

    COMMENT
        "NxtCore size:"
)

