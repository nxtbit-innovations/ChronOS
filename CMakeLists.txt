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
# External users can use:
#     target_link_libraries(app PRIVATE NxtCore::Core)
#
# ============================================================================
add_library(NxtCore::Core ALIAS nxtCore)

# ============================================================================
# NxtCore Version
# ============================================================================
set(NXT_VERSION_MAJOR 0 CACHE STRING "NxtCore major version")
set(NXT_VERSION_MINOR 1 CACHE STRING "NxtCore minor version")
set(NXT_VERSION_PATCH 0 CACHE STRING "NxtCore patch version")

set(
    NXT_VERSION
    "${NXT_VERSION_MAJOR}.${NXT_VERSION_MINOR}.${NXT_VERSION_PATCH}"
    CACHE STRING
    "NxtCore version"
)


# ============================================================================
# Kconfig
# ============================================================================
include(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/nxt_kconfig.cmake
)

nxt_configure_kconfig(
    SOURCE_DIR
        ${CMAKE_CURRENT_SOURCE_DIR}

    KCONFIG
        ${CMAKE_CURRENT_SOURCE_DIR}/Kconfig

    CONFIG_FILE
        ${CMAKE_CURRENT_BINARY_DIR}/.config

    HEADER_FILE
        ${CMAKE_CURRENT_BINARY_DIR}/generated/nxt_config.h
)

# ============================================================================
# Documentation
# ============================================================================
option(
    NXT_DOCS_GEN_ENABLE
    "Enable NxtCore documentation generation"
    ON
)

if (NXT_DOCS_GEN_ENABLE)
    include(
        cmake/nxt_docs.cmake
    )
endif()

# ============================================================================
# Import Kconfig CMake Configuration
# ============================================================================
#
# Imports CONFIG_NXT_* variables generated from the Kconfig .config file.
#
# Kconfig remains the single source of truth.
#
# ============================================================================

include(
    "${NXT_KCONFIG_CMAKE}"
)

# ============================================================================
# Generated Configuration
# ============================================================================
set(
    NXT_GENERATED_CONFIG_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)


# ============================================================================
# Generated Version Header
# ============================================================================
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

if(CONFIG_NXT_TIMER_ENABLE)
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
if(CONFIG_NXT_MUTEX_ENABLE)
    list(APPEND NXTCORE_SYNC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/mutex/nxt_mutex.c
    )
endif()

# ----------------------------------------------------------------------------
# Event Flags
# ----------------------------------------------------------------------------
if(CONFIG_NXT_EVENT_FLAGS_ENABLE)
    list(APPEND NXTCORE_SYNC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/event_flag/nxt_event_flags.c
    )
endif()

# ----------------------------------------------------------------------------
# Semaphore
# ----------------------------------------------------------------------------
if(CONFIG_NXT_SEMAPHORE_ENABLE)
    list(APPEND NXTCORE_SYNC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/semaphore/nxt_semaphore.c
    )
endif()

# ============================================================================
# IPC
# ============================================================================
set(NXTCORE_IPC_SOURCES)

if(CONFIG_NXT_MAILBOX_ENABLE)
    list(APPEND NXTCORE_IPC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/mailbox/nxt_mailbox.c
    )
endif()

if(CONFIG_NXT_QUEUE_ENABLE)
    list(APPEND NXTCORE_IPC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/queue/nxt_queue.c
    )
endif()

# ============================================================================
# Memory
# ============================================================================
set(NXTCORE_MEMORY_SOURCES)

if(CONFIG_NXT_STREAM_BUFFER_ENABLE)
    list(APPEND NXTCORE_IPC_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/stream_buffer/nxt_stream_buffer.c
    )
endif()

if(CONFIG_NXT_MEMPOOL_ENABLE)
    list(APPEND NXTCORE_MEMORY_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory/nxt_mempool.c
    )
endif()

# ============================================================================
# Syscall
# ============================================================================
# The current public API and bootstrap require validated SVC dispatch.
if(NOT CONFIG_NXT_SYSCALL_ENABLE OR NOT CONFIG_NXT_SYSCALL_VALIDATE)
    message(FATAL_ERROR
        "NxtCore currently requires NXT_SYSCALL_ENABLE and NXT_SYSCALL_VALIDATE"
    )
endif()

set(NXTCORE_SYSCALL_SOURCES)

if(CONFIG_NXT_SYSCALL_ENABLE)
    list(APPEND NXTCORE_SYSCALL_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall.c
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_handler.c
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_table.c
    )

    if(CONFIG_NXT_SYSCALL_VALIDATE)
        list(APPEND NXTCORE_SYSCALL_SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_validate.c
        )
    endif()
endif()

# ============================================================================
# Architecture / Port
# ============================================================================
set(NXTCORE_PORT_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/port/arch/arm/cortex_m4/nxt_port.c

    # Assembly is supplied by the board/application target.
    #
    # ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port_asm.s
    ${CMAKE_CURRENT_SOURCE_DIR}/port/arch/arm/cortex_m4/nxt_port_context.S
    ${CMAKE_CURRENT_SOURCE_DIR}/port/arch/arm/cortex_m4/nxt_port_fault.S
    ${CMAKE_CURRENT_SOURCE_DIR}/port/arch/arm/cortex_m4/nxt_port_svc.S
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

    PRIVATE
        # Generated configuration
        ${NXT_KCONFIG_OUTPUT_DIR}

    PUBLIC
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
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/mutex
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/event_flag
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/sync/semaphore
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/mailbox
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/stream_buffer
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/ipc/queue

        # Syscall
        ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall

        # # Port
        ${CMAKE_CURRENT_SOURCE_DIR}/port/include
        ${CMAKE_CURRENT_SOURCE_DIR}/port/arch/arm/cortex_m4/include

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
)

# ============================================================================
# Compile Definitions
# ============================================================================
target_compile_definitions(
    nxtCore

    PUBLIC
        NXT_CONFIGURED

    PRIVATE
        NXT_PORT_MEMORY_START=0x20000000UL
        NXT_PORT_MEMORY_END=0x20018000UL
        NXT_PORT_FLASH_START=0x08000000UL
        NXT_PORT_FLASH_END=0x08080000UL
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
if(CONFIG_NXT_CHANNEL_ENABLE)
    add_subdirectory(modules/nxtChannel)
endif()

# ----------------------------------------------------------------------------
# NxtTest
# ----------------------------------------------------------------------------
if(CONFIG_NXT_TEST_ENABLE)
    add_subdirectory(modules/nxtTest)
endif()

# ----------------------------------------------------------------------------
# NxtTrace
# ----------------------------------------------------------------------------
if(CONFIG_NXT_TRACE_ENABLE)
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

# Extract the strong fault handlers even when startup supplies weak aliases.
target_link_options(nxtCore INTERFACE "-Wl,-u,nxt_port_fault_entry")
