
# =============================================================================
# ChronOS
#
# Project : ChronOS Real-Time Operating System
# Version : 0.1.0
#
# Purpose:
#   - Build the generic ChronOS kernel.
#   - Configure kernel features through Kconfig.
#   - Select and integrate an architecture-specific port.
#   - Provide optional ChronOS modules.
#
# Hardware-specific configuration and vendor dependencies are provided
# externally by ChronOS-CI.
#
# ChronOS Kernel MUST NOT link against optional modules.
# =============================================================================


# -----------------------------------------------------------------------------
# 1. CMake requirements
# -----------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.22)

project(ChronOS
    VERSION 0.1.0
    DESCRIPTION "ChronOS Real-Time Operating System"
    LANGUAGES C ASM
)


# -----------------------------------------------------------------------------
# 2. ChronOS options
# -----------------------------------------------------------------------------

option(CHRONOS_ENABLE_DOCUMENTATION
    "Enable ChronOS documentation generation"
    OFF
)

option(CHRONOS_ENABLE_WARNINGS
    "Enable compiler warnings"
    OFF
)

option(CHRONOS_BUILD_CHANNEL
    "Build the ChronOS Channel module"
    OFF
)

option(CHRONOS_BUILD_TEST
    "Build the ChronOS Test module"
    OFF
)

option(CHRONOS_BUILD_TRACE
    "Build the ChronOS Trace module"
    OFF
)

# -----------------------------------------------------------------------------
# 3. Architecture selection
# -----------------------------------------------------------------------------

if(NOT DEFINED CHRONOS_ARCH OR CHRONOS_ARCH STREQUAL "")
    message(FATAL_ERROR
        "CHRONOS_ARCH is not defined. "
        "Provide an architecture through the external target configuration."
    )
endif()

if(NOT DEFINED CHRONOS_ARCH_VARIANT OR CHRONOS_ARCH_VARIANT STREQUAL "")
    message(FATAL_ERROR
        "CHRONOS_ARCH_VARIANT is not defined. "
        "Provide an architecture variant through the external target configuration."
    )
endif()

set(CHRONOS_ARCH_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/port/arch/${CHRONOS_ARCH}/${CHRONOS_ARCH_VARIANT}"
)

if(NOT EXISTS "${CHRONOS_ARCH_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "ChronOS architecture port not found:\n"
        "  ${CHRONOS_ARCH_DIR}/CMakeLists.txt"
    )
endif()


# -----------------------------------------------------------------------------
# 4. Kconfig configuration
# -----------------------------------------------------------------------------

include(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/chronos_kconfig.cmake"
)

chronos_configure_kconfig()

include("${CHRONOS_KCONFIG_CMAKE}")


# -----------------------------------------------------------------------------
# 5. Kernel configuration validation
# -----------------------------------------------------------------------------

# The current public API and bootstrap implementation require validated
# system-call dispatch.

if(NOT CONFIG_NXT_SYSCALL_ENABLE)
    message(FATAL_ERROR
        "ChronOS currently requires system-call support."
    )
endif()

if(NOT CONFIG_NXT_SYSCALL_VALIDATE)
    message(FATAL_ERROR
        "ChronOS currently requires system-call validation."
    )
endif()


# -----------------------------------------------------------------------------
# 6. Kernel target
# -----------------------------------------------------------------------------

add_library(chronos_kernel STATIC)

add_library(ChronOS::Kernel ALIAS chronos_kernel)


# -----------------------------------------------------------------------------
# 7. Kernel source configuration
# -----------------------------------------------------------------------------

set(CHRONOS_KERNEL_SOURCES)


# -----------------------------------------------------------------------------
# 7.1 Core
# -----------------------------------------------------------------------------

set(CHRONOS_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_kernel.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_object.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_task.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_idle_task.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_stack.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils/nxt_list.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic/nxt_panic.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats/nxt_cpu_stats.c"
)


# -----------------------------------------------------------------------------
# 7.2 Scheduler
# -----------------------------------------------------------------------------

set(CHRONOS_SCHEDULER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler_policy.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_edf.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_fixed_priority.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_priority_rr.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_rms.c"
)


# -----------------------------------------------------------------------------
# 7.3 Timers
# -----------------------------------------------------------------------------

set(CHRONOS_TIMER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timeout.c"
)

if(CONFIG_NXT_TIMER_ENABLE)
    list(APPEND CHRONOS_TIMER_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timer.c"
    )
endif()


# -----------------------------------------------------------------------------
# 7.4 Synchronization
# -----------------------------------------------------------------------------

set(CHRONOS_SYNC_SOURCES)


# Mutex

if(CONFIG_NXT_MUTEX_ENABLE)
    list(APPEND CHRONOS_SYNC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/mutex/nxt_mutex.c"
    )
endif()


# Event flags

if(CONFIG_NXT_EVENT_FLAGS_ENABLE)
    list(APPEND CHRONOS_SYNC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/event_flag/nxt_event_flags.c"
    )
endif()


# Semaphore

if(CONFIG_NXT_SEMAPHORE_ENABLE)
    list(APPEND CHRONOS_SYNC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/semaphore/nxt_semaphore.c"
    )
endif()


# -----------------------------------------------------------------------------
# 7.5 Inter-process communication
# -----------------------------------------------------------------------------

set(CHRONOS_IPC_SOURCES)


if(CONFIG_NXT_MAILBOX_ENABLE)
    list(APPEND CHRONOS_IPC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/mailbox/nxt_mailbox.c"
    )
endif()


if(CONFIG_NXT_QUEUE_ENABLE)
    list(APPEND CHRONOS_IPC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/queue/nxt_queue.c"
    )
endif()


# -----------------------------------------------------------------------------
# 7.6 Memory management
# -----------------------------------------------------------------------------

set(CHRONOS_MEMORY_SOURCES)


if(CONFIG_NXT_STREAM_BUFFER_ENABLE)
    list(APPEND CHRONOS_IPC_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/stream_buffer/nxt_stream_buffer.c"
    )
endif()


if(CONFIG_NXT_MEMPOOL_ENABLE)
    list(APPEND CHRONOS_MEMORY_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory/nxt_mempool.c"
    )
endif()


# -----------------------------------------------------------------------------
# 7.7 System calls
# -----------------------------------------------------------------------------

set(CHRONOS_SYSCALL_SOURCES)

if(CONFIG_NXT_SYSCALL_ENABLE)

    list(APPEND CHRONOS_SYSCALL_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_handler.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_table.c"
    )

    if(CONFIG_NXT_SYSCALL_VALIDATE)
        list(APPEND CHRONOS_SYSCALL_SOURCES
            "${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_validate.c"
        )
    endif()

endif()


# -----------------------------------------------------------------------------
# 7.8 Public API
# -----------------------------------------------------------------------------

set(CHRONOS_API_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/api/nxt_api.c"
)


# -----------------------------------------------------------------------------
# 7.9 Combine generic kernel sources
# -----------------------------------------------------------------------------

list(APPEND CHRONOS_KERNEL_SOURCES
    ${CHRONOS_CORE_SOURCES}
    ${CHRONOS_SCHEDULER_SOURCES}
    ${CHRONOS_TIMER_SOURCES}
    ${CHRONOS_SYNC_SOURCES}
    ${CHRONOS_IPC_SOURCES}
    ${CHRONOS_MEMORY_SOURCES}
    ${CHRONOS_SYSCALL_SOURCES}
    ${CHRONOS_API_SOURCES}
)


# -----------------------------------------------------------------------------
# 8. Add generic kernel sources
# -----------------------------------------------------------------------------

target_sources(chronos_kernel
    PRIVATE
        ${CHRONOS_KERNEL_SOURCES}
)


# -----------------------------------------------------------------------------
# 9. Include directories
# -----------------------------------------------------------------------------

target_include_directories(chronos_kernel
    PUBLIC
        # Public API
        "${CMAKE_CURRENT_SOURCE_DIR}/api"

        # Public ChronOS headers
        "${CMAKE_CURRENT_SOURCE_DIR}/include"

        # Generated Kconfig configuration
        "${CHRONOS_KCONFIG_OUTPUT_DIR}"

    # PRIVATE
        # Kernel
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/task"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer"

        # Synchronization
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/mutex"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/event_flag"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/semaphore"

        # IPC
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/mailbox"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/stream_buffer"
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/queue"

        # Memory
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory"

        # System calls
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall"

        # Common architecture-port interface
        "${CMAKE_CURRENT_SOURCE_DIR}/port/include"

        # Trace
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace"

        # Configuration
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
)


# -----------------------------------------------------------------------------
# 10. Compile definitions
# -----------------------------------------------------------------------------

target_compile_definitions(chronos_kernel
    PUBLIC
        CHRONOS_CONFIGURED
)


# -----------------------------------------------------------------------------
# 11. Compiler warnings
# -----------------------------------------------------------------------------

if(CHRONOS_ENABLE_WARNINGS)

    target_compile_options(chronos_kernel
        PRIVATE
            $<$<COMPILE_LANGUAGE:C>:-Wall>
            $<$<COMPILE_LANGUAGE:C>:-Wextra>
            $<$<COMPILE_LANGUAGE:C>:-Wshadow>
            $<$<COMPILE_LANGUAGE:C>:-Wconversion>
            $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
    )

endif()


# -----------------------------------------------------------------------------
# 12. Architecture port
# -----------------------------------------------------------------------------

add_subdirectory(
    "${CHRONOS_ARCH_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}/port"
)


# -----------------------------------------------------------------------------
# 13. Optional ChronOS modules
# -----------------------------------------------------------------------------

# ChronOS Kernel does not link against optional modules.
#
# Each module is responsible for declaring its own dependencies.
#
# The existing module directory names are retained during migration.

if(CHRONOS_BUILD_CHANNEL)
    add_subdirectory(modules/nxtChannel)
endif()

if(CHRONOS_BUILD_TEST)
    add_subdirectory(modules/nxtTest)
endif()

if(CHRONOS_BUILD_TRACE)
    add_subdirectory(modules/nxtTrace)
else()
    target_sources(chronos_kernel PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace/nxt_trace_stub.c"
    )
endif()


# -----------------------------------------------------------------------------
# 14. Documentation
# -----------------------------------------------------------------------------

if(CHRONOS_ENABLE_DOCUMENTATION)

    include(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/chronos_docs.cmake"
    )

endif()


# -----------------------------------------------------------------------------
# 15. Build summary
# -----------------------------------------------------------------------------

message(STATUS "")
message(STATUS "====================================================")
message(STATUS " ChronOS Configuration")
message(STATUS "====================================================")

message(STATUS " Version           : ${PROJECT_VERSION}")
message(STATUS " Architecture      : ${CHRONOS_ARCH}")
message(STATUS " Architecture port : ${CHRONOS_ARCH_VARIANT}")

message(STATUS " Documentation     : ${CHRONOS_ENABLE_DOCUMENTATION}")
message(STATUS " Compiler warnings : ${CHRONOS_ENABLE_WARNINGS}")

message(STATUS " Syscalls          : ${CONFIG_NXT_SYSCALL_ENABLE}")
message(STATUS " Syscall validation: ${CONFIG_NXT_SYSCALL_VALIDATE}")

message(STATUS " Timer             : ${CONFIG_NXT_TIMER_ENABLE}")
message(STATUS " Mutex             : ${CONFIG_NXT_MUTEX_ENABLE}")
message(STATUS " Event flags       : ${CONFIG_NXT_EVENT_FLAGS_ENABLE}")
message(STATUS " Semaphore         : ${CONFIG_NXT_SEMAPHORE_ENABLE}")

message(STATUS " Mailbox           : ${CONFIG_NXT_MAILBOX_ENABLE}")
message(STATUS " Queue             : ${CONFIG_NXT_QUEUE_ENABLE}")
message(STATUS " Stream buffer     : ${CONFIG_NXT_STREAM_BUFFER_ENABLE}")
message(STATUS " Memory pool       : ${CONFIG_NXT_MEMPOOL_ENABLE}")

message(STATUS " Channel module    : ${CONFIG_NXT_CHANNEL_ENABLE}")
message(STATUS " Test module       : ${CONFIG_NXT_TEST_ENABLE}")
message(STATUS " Trace module      : ${CONFIG_NXT_TRACE_ENABLE}")

message(STATUS "====================================================")
message(STATUS "")
