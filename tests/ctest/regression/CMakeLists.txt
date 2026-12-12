# ============================================================================
# NxtCore Correctness Regressions
# ============================================================================
#
# @file    CMakeLists.txt
# @brief   Host regression target for existing kernel correctness fixes.
#
# Exercises real kernel backends with simulated CPU and scheduler hooks.
# Target hardware is still required to validate SVC, PendSV and interrupt timing.
#
# ============================================================================

# ============================================================================
# Kernel Include Directories
# ============================================================================

file(GLOB_RECURSE
    NXT_HOST_HEADERS
    "${NXTCORE_ROOT}/kernel/*.h"
)
set(
    NXT_HOST_INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/stubs"
    "${NXTCORE_ROOT}/tests/ctest/config"
    "${NXTCORE_ROOT}/config"
    "${NXTCORE_ROOT}/api"
)
foreach(header IN LISTS NXT_HOST_HEADERS)
    get_filename_component(header_dir "${header}" DIRECTORY)
    list(APPEND NXT_HOST_INCLUDES "${header_dir}")
endforeach()
list(REMOVE_DUPLICATES NXT_HOST_INCLUDES)

# ============================================================================
# Regression Executable
# ============================================================================

add_executable(
    nxt_correctness_regression
    regression.c
    ${NXTCORE_ROOT}/kernel/syscall/nxt_syscall_handler.c
    ${NXTCORE_ROOT}/kernel/syscall/nxt_syscall_validate.c
    ${NXTCORE_ROOT}/kernel/core/nxt_object.c
    ${NXTCORE_ROOT}/kernel/utils/nxt_list.c
    ${NXTCORE_ROOT}/kernel/timer/nxt_timeout.c
    ${NXTCORE_ROOT}/kernel/timer/nxt_timer.c
    ${NXTCORE_ROOT}/kernel/sync/semaphore/nxt_semaphore.c
    ${NXTCORE_ROOT}/kernel/sync/mutex/nxt_mutex.c
    ${NXTCORE_ROOT}/kernel/sync/event_flag/nxt_event_flags.c
    ${NXTCORE_ROOT}/kernel/ipc/queue/nxt_queue.c
    ${NXTCORE_ROOT}/kernel/ipc/mailbox/nxt_mailbox.c
    ${NXTCORE_ROOT}/kernel/ipc/stream_buffer/nxt_stream_buffer.c
    ${NXTCORE_ROOT}/kernel/memory/nxt_mempool.c
    ${NXTCORE_ROOT}/kernel/stats/nxt_cpu_stats.c
    ${NXTCORE_ROOT}/api/nxt_api.c
    ${NXTCORE_ROOT}/kernel/syscall/nxt_syscall.c
    ${NXTCORE_ROOT}/kernel/core/nxt_kernel.c
    ${NXTCORE_ROOT}/kernel/syscall/nxt_syscall_table.c
)

target_include_directories(
    nxt_correctness_regression
    PRIVATE
    ${NXT_HOST_INCLUDES}
)

target_compile_features(
    nxt_correctness_regression
    PRIVATE
    c_std_11
)

# The host pointer-sized free-list node needs host pointer alignment.
target_compile_definitions(
    nxt_correctness_regression
    PRIVATE
    NXT_MEMPOOL_ALIGNMENT=8
    CONFIG_NXT_SEMAPHORE_ENABLE=1
    CONFIG_NXT_QUEUE_ENABLE=1
    CONFIG_NXT_MUTEX_ENABLE=1
    CONFIG_NXT_TIMER_ENABLE=1
    CONFIG_NXT_EVENT_FLAGS_ENABLE=1
    CONFIG_NXT_MUTEX_RECURSIVE=1
    CONFIG_NXT_MUTEX_TIMEOUT=1
    CONFIG_NXT_MAILBOX_ENABLE=1
    CONFIG_NXT_STREAM_BUFFER_ENABLE=1
    CONFIG_NXT_MEMPOOL_ENABLE=1
)

# ============================================================================
# Host ABI Configuration
# ============================================================================

# The ABI is 32-bit. Keep static test buffers below 4 GiB without changing it.
if(MINGW)
    target_link_options(
        nxt_correctness_regression
        PRIVATE
        "-Wl,--image-base,0x400000"
        "-Wl,--disable-dynamicbase"
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(
        nxt_correctness_regression
        PRIVATE
        -no-pie
    )
endif()

# ============================================================================
# Registered Regression Suites
# ============================================================================

foreach(suite
    object
    timer
    stream
    ipc_wait
    semaphore
    pool
    cpu
    dispatch
    sync
    api
)
    add_test(
        NAME correctness.${suite}
        COMMAND nxt_correctness_regression ${suite}
    )
endforeach()
