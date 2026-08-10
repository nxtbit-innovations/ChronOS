# NxtCore/CMakeLists.txt

add_library(nxtCore STATIC)

target_sources(nxtCore
    PRIVATE

    # =========================
    # Kernel Core
    # =========================
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_kernel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/nxt_object.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_idle_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/nxt_stack.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/nxt_scheduler_policy.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_edf.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_fixed_priority.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_priority_rr.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/policy/nxt_policy_rms.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils/nxt_list.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic/nxt_panic.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats/nxt_cpu_stats.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timeout.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/nxt_timer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex/nxt_mutex.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace/nxt_trace.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace/nxt_trace_backend.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace/nxt_trace_itm.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace/nxt_trace_rtt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flag/nxt_event_flags.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory/nxt_mempool.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mailbox/nxt_mailbox.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/queue/nxt_queue.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/semaphore/nxt_semaphore.c


    # =========================
    # Syscall Layer
    # =========================
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_handler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_table.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall/nxt_syscall_validate.c

    # =========================
    # Architecture / Port
    # =========================
    ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port.c
    # ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port_asm.s

    # nxtCore public API ONLY
    ${CMAKE_CURRENT_SOURCE_DIR}/api/nxt_api.c

    # Cortex-M context switch (enable later)
    # ${CMAKE_CURRENT_SOURCE_DIR}/arch/cortex_m/nxt_context.s
)

target_include_directories(nxtCore
    PUBLIC

    ${CMAKE_CURRENT_SOURCE_DIR}/tests/rtt
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/common
    
    # Internal kernel headers (TCB, list, scheduler internal)
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/core
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/panic
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/stats
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/trace
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flag
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/memory
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mailbox
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/queue
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/semaphore

    # Syscall headers
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/syscall

    # Port layer
    ${CMAKE_CURRENT_SOURCE_DIR}/port

    # Configuration headers
    ${CMAKE_CURRENT_SOURCE_DIR}/config

    # CMSIS (STM32F4)
    ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Core/Include
    ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include

    # nxtCore public API ONLY
    ${CMAKE_CURRENT_SOURCE_DIR}/api
)

# =========================
# Size report 
# =========================
add_custom_command(TARGET nxtCore POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:nxtCore>
)
