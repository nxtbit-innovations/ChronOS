# ============================================================================
# @file    CMakeLists.txt
# @author  NxtCore-SRT
# @brief   Define STM32 hardware test and benchmark firmware targets.
# ============================================================================

# =============================================================================
# NxtCore Firmware Tests
# =============================================================================

set(NXT_FIRMWARE_TEST_DIR
    ${CMAKE_CURRENT_LIST_DIR}
)

# -----------------------------------------------------------------------------
# NxtChannel
# -----------------------------------------------------------------------------

if(CONFIG_NXT_CHANNEL_ENABLE)
    add_subdirectory(
        ${CMAKE_BINARY_DIR}/nxtCore/modules/nxtChannel
    )
endif()


# -----------------------------------------------------------------------------
# NxtTrace
# -----------------------------------------------------------------------------

if(CONFIG_NXT_TRACE_ENABLE)
    add_subdirectory(
        ${CMAKE_BINARY_DIR}/nxtCore/modules/nxtTrace
    )
endif()


# -----------------------------------------------------------------------------
# Helper function for creating an STM32 firmware test
#
# TEST_NAME   : CMake target name
# TEST_ID     : Unique logical test ID
# TEST_SOURCE : Firmware test source
#
# Example:
#
#   nxt_add_firmware_test(
#       test_scheduler_many_task
#       scheduler.many_task
#       ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_many_task_main.c
#   )
#
# -----------------------------------------------------------------------------
function(nxt_add_firmware_test TEST_NAME TEST_ID TEST_SOURCE)

    add_executable(${TEST_NAME})

    target_sources(${TEST_NAME} PRIVATE
        ${TEST_SOURCE}
        ${NXT_FIRMWARE_TEST_DIR}/nxt_firmware_test_id.c
        ${FIRMWARE_PLATFORM_SRCS}

        ${CMAKE_SOURCE_DIR}/Src/syscall.c
	    ${CMAKE_SOURCE_DIR}/Src/sysmem.c
    )

    target_include_directories(${TEST_NAME} PRIVATE
        ${CMAKE_BINARY_DIR}/nxtCore/kconfig
        ${CMAKE_SOURCE_DIR}/nxtCore/api
        ${CMAKE_SOURCE_DIR}/nxtCore/config
        ${CMAKE_SOURCE_DIR}/nxtCore/modules/nxtTrace/include

        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Core/Include
        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
    )

    target_compile_definitions(${TEST_NAME} PRIVATE
        STM32F401xE
        NXT_FIRMWARE_TEST_ID="${TEST_ID}"

        $<$<CONFIG:Debug>:DEBUG>
    )

    target_link_libraries(${TEST_NAME}
        PRIVATE
            nxtCore
    )

    target_compile_options(${TEST_NAME} PRIVATE
        ${cpu_PARAMS}
        -fstack-usage

        -Wall
        -Wextra
        -Wpedantic
        -Wno-unused-parameter

        $<$<COMPILE_LANGUAGE:ASM>:
            -x assembler-with-cpp
            -MMD
            -MP
        >

        $<$<CONFIG:Debug>:-O0 -g3 -ggdb>
        $<$<CONFIG:Release>:-Os>
    )

    target_link_options(${TEST_NAME} PRIVATE
        -T${linker_script_SRC}

        ${cpu_PARAMS}

        -Wl,-Map=${TEST_NAME}.map

        --specs=nosys.specs

        -Wl,--start-group
        -lc
        -lm
        -Wl,--end-group

        -Wl,--print-memory-usage
    )

    set_target_properties(${TEST_NAME} PROPERTIES
        LINK_DEPENDS ${linker_script_SRC}
    )

    add_custom_command(TARGET ${TEST_NAME} POST_BUILD
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${TEST_NAME}>

        COMMAND ${CMAKE_OBJCOPY}
            -O ihex
            $<TARGET_FILE:${TEST_NAME}>
            ${TEST_NAME}.hex

        COMMAND ${CMAKE_OBJCOPY}
            -O binary
            $<TARGET_FILE:${TEST_NAME}>
            ${TEST_NAME}.bin
    )

endfunction()


# =============================================================================
# Test applications
# =============================================================================

# =============================================================================
# Scheduler Test applications
# =============================================================================
# =============================================================================
# Scheduler Test Applications
# =============================================================================

set(NXT_SCHEDULER_TEST
    "all"
    CACHE STRING
    "Scheduler firmware test to build"
)

set_property(CACHE NXT_SCHEDULER_TEST PROPERTY STRINGS
    all
    none
    basic_priority
    delay_wakeup
    equal_priority
    idle
    long_stress
    many_task
    mixed_work_load
    preemption
    priority_chain
    rapid_switch
)

set(NXT_MUTEX_TEST
    "all"
    CACHE STRING
    "Mutex firmware test to build"
)

set_property(CACHE NXT_MUTEX_TEST PROPERTY STRINGS
    all
    none
    basic_lock_unlock
    contention
    recursive_lock
    timeout
)

if(NXT_SCHEDULER_TEST STREQUAL "none")

    message(STATUS "No scheduler firmware test selected")

elseif(NXT_SCHEDULER_TEST STREQUAL "all")

    nxt_add_firmware_test(
        test_scheduler_basic_priority
        "scheduler.basic_priority"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_basic_priority_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_delay_wakeup
        "scheduler.delay_wakeup"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_delay_wakeup_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_equal_priority
        "scheduler.equal_priority"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_equal_priority_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_idle
        "scheduler.idle"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_idle_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_long_stress
        "scheduler.long_stress"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_long_stress_main.c
    )

    nxt_add_firmware_test(
        test_scheduler
        "scheduler.basic"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_many_task
        "scheduler.many_task"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_many_task_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_mixed_work_load
        "scheduler.mixed_workload"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_mixed_work_load_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_preemption
        "scheduler.preemption"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_preemption_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_priority_chain
        "scheduler.priority_chain"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_priority_chain_main.c
    )

    nxt_add_firmware_test(
        test_scheduler_rapid_switch
        "scheduler.rapid_switch"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_rapid_switch_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "basic_priority")

    nxt_add_firmware_test(
        test_scheduler_basic_priority
        "scheduler.basic_priority"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_basic_priority_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "delay_wakeup")

    nxt_add_firmware_test(
        test_scheduler_delay_wakeup
        "scheduler.delay_wakeup"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_delay_wakeup_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "equal_priority")

    nxt_add_firmware_test(
        test_scheduler_equal_priority
        "scheduler.equal_priority"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_equal_priority_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "idle")

    nxt_add_firmware_test(
        test_scheduler_idle
        "scheduler.idle"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_idle_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "long_stress")

    nxt_add_firmware_test(
        test_scheduler_long_stress
        "scheduler.long_stress"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_long_stress_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "many_task")

    nxt_add_firmware_test(
        test_scheduler_many_task
        "scheduler.many_task"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_many_task_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "mixed_work_load")

    nxt_add_firmware_test(
        test_scheduler_mixed_work_load
        "scheduler.mixed_work_load"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_mixed_work_load_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "preemption")

    nxt_add_firmware_test(
        test_scheduler_preemption
        "scheduler.preemption"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_preemption_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "priority_chain")

    nxt_add_firmware_test(
        test_scheduler_priority_chain
        "scheduler.priority_chain"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_priority_chain_main.c
    )

elseif(NXT_SCHEDULER_TEST STREQUAL "rapid_switch")

    nxt_add_firmware_test(
        test_scheduler_rapid_switch
        "scheduler.rapid_switch"
        ${NXT_FIRMWARE_TEST_DIR}/scheduler/sched_test_rapid_switch_main.c
    )

else()

    message(FATAL_ERROR
        "Unknown NXT_SCHEDULER_TEST='${NXT_SCHEDULER_TEST}'. "
        "Use one of: all, none, basic_priority, delay_wakeup, equal_priority, "
        "idle, long_stress, many_task, mixed_work_load, preemption, "
        "priority_chain, rapid_switch"
    )

endif()

if(NXT_MUTEX_TEST STREQUAL "none")

    message(STATUS "No mutex firmware test selected")

elseif(NXT_MUTEX_TEST STREQUAL "all")

    nxt_add_firmware_test(
        test_mutex_basic_lock_unlock
        "mutex.basic_lock_unlock"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_basic_lock_unlock_main.c
    )

    nxt_add_firmware_test(
        test_mutex_contention
        "mutex.contention"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_contention_main.c
    )

    nxt_add_firmware_test(
        test_mutex_recursive_lock
        "mutex.recursive_lock"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_recursive_lock_main.c
    )

    nxt_add_firmware_test(
        test_mutex_timeout
        "mutex.timeout"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_timeout_main.c
    )

elseif(NXT_MUTEX_TEST STREQUAL "basic_lock_unlock")

    nxt_add_firmware_test(
        test_mutex_basic_lock_unlock
        "mutex.basic_lock_unlock"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_basic_lock_unlock_main.c
    )

elseif(NXT_MUTEX_TEST STREQUAL "contention")

    nxt_add_firmware_test(
        test_mutex_contention
        "mutex.contention"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_contention_main.c
    )

elseif(NXT_MUTEX_TEST STREQUAL "recursive_lock")

    nxt_add_firmware_test(
        test_mutex_recursive_lock
        "mutex.recursive_lock"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_recursive_lock_main.c
    )

elseif(NXT_MUTEX_TEST STREQUAL "timeout")

    nxt_add_firmware_test(
        test_mutex_timeout
        "mutex.timeout"
        ${NXT_FIRMWARE_TEST_DIR}/mutex/mutex_test_timeout_main.c
    )

else()

    message(FATAL_ERROR
        "Unknown NXT_MUTEX_TEST='${NXT_MUTEX_TEST}'. "
        "Use one of: all, basic_lock_unlock, contention, recursive_lock"
    )

endif()

set(NXT_COMPONENT_TEST
    "all"
    CACHE STRING
    "Additional component firmware test to build"
)

set_property(CACHE NXT_COMPONENT_TEST PROPERTY STRINGS
    all
    system_soak
    system_soak_idle
    event_flags
    timer
    task
    panic
    semaphore
    mailbox
    queue
    stream_buffer
    ipc_concurrent
    syscall_isr
)

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "event_flags")
    nxt_add_firmware_test(
        test_event_flags_wait_set_timeout
        "event_flags.wait_set_timeout"
        ${NXT_FIRMWARE_TEST_DIR}/event_flags/event_flags_test_wait_set_timeout_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "timer")
    nxt_add_firmware_test(
        test_timer_one_shot_periodic
        "timer.one_shot_periodic"
        ${NXT_FIRMWARE_TEST_DIR}/timer/timer_test_one_shot_periodic_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "task")
    nxt_add_firmware_test(
        test_task_suspend_resume_delete
        "task.suspend_resume_delete"
        ${NXT_FIRMWARE_TEST_DIR}/task/task_test_suspend_resume_delete_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "panic")
    nxt_add_firmware_test(
        test_panic_assert
        "panic.assert"
        ${NXT_FIRMWARE_TEST_DIR}/panic/panic_test_main.c
    )
    nxt_add_firmware_test(
        test_panic_hardfault
        "panic.hardfault"
        ${NXT_FIRMWARE_TEST_DIR}/panic/panic_test_main.c
    )
    target_compile_definitions(test_panic_hardfault PRIVATE NXT_TEST_HARDFAULT=1)
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "semaphore")
    nxt_add_firmware_test(
        test_semaphore_counting_saturation_timeout
        "semaphore.counting_saturation_timeout"
        ${NXT_FIRMWARE_TEST_DIR}/semaphore/semaphore_test_counting_saturation_timeout_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "mailbox")
    nxt_add_firmware_test(
        test_mailbox_overwrite_peek_clear
        "mailbox.overwrite_peek_clear"
        ${NXT_FIRMWARE_TEST_DIR}/mailbox/mailbox_test_overwrite_peek_clear_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "queue")
    nxt_add_firmware_test(
        test_queue_fifo_capacity_reset
        "queue.fifo_capacity_reset"
        ${NXT_FIRMWARE_TEST_DIR}/queue/queue_test_fifo_capacity_reset_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "stream_buffer")
    nxt_add_firmware_test(
        test_stream_buffer_partial_wrap_reset
        "stream_buffer.partial_wrap_reset"
        ${NXT_FIRMWARE_TEST_DIR}/stream_buffer/stream_buffer_test_partial_wrap_reset_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "ipc_concurrent")
    nxt_add_firmware_test(
        test_ipc_concurrent_producer_consumer
        "ipc.concurrent_producer_consumer"
        ${NXT_FIRMWARE_TEST_DIR}/ipc/ipc_concurrent_producer_consumer_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "all" OR NXT_COMPONENT_TEST STREQUAL "syscall_isr")
    nxt_add_firmware_test(
        test_syscall_isr_policy
        "syscall.isr_policy"
        ${NXT_FIRMWARE_TEST_DIR}/syscall/syscall_isr_policy_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "system_soak")
    nxt_add_firmware_test(
        test_system_soak
        "integration.system_soak"
        ${NXT_FIRMWARE_TEST_DIR}/integration/system_soak_main.c
    )
endif()

if(NXT_COMPONENT_TEST STREQUAL "system_soak" OR
   NXT_COMPONENT_TEST STREQUAL "system_soak_idle")
    nxt_add_firmware_test(
        test_system_soak_idle
        "integration.system_soak_idle"
        ${NXT_FIRMWARE_TEST_DIR}/integration/system_soak_idle_main.c
    )
endif()

if(NOT NXT_COMPONENT_TEST MATCHES "^(all|event_flags|timer|task|panic|semaphore|mailbox|queue|stream_buffer|ipc_concurrent|syscall_isr|system_soak|system_soak_idle)$")
    message(FATAL_ERROR "Unknown NXT_COMPONENT_TEST='${NXT_COMPONENT_TEST}'")
endif()


# =============================================================================
# GPIO Timing Benchmark
# =============================================================================

set(NXT_BENCH_CASE "none" CACHE STRING "GPIO timing benchmark firmware case")
set_property(CACHE NXT_BENCH_CASE PROPERTY STRINGS none tick_idle tick_one_expiry tick_expiry_burst irq_wakeup)

if(NOT NXT_BENCH_CASE STREQUAL "none")
    include("${CMAKE_BINARY_DIR}/nxtCore/kconfig/nxt_config.cmake")
    if(NOT CONFIG_NXT_BENCH_ENABLE)
        message(FATAL_ERROR "Benchmark cases require NXT_BENCH_ENABLE in menuconfig")
    endif()

    if(NOT NXT_BENCH_CASE MATCHES "^(tick_idle|tick_one_expiry|tick_expiry_burst|irq_wakeup)$")
        message(FATAL_ERROR "Unknown NXT_BENCH_CASE='${NXT_BENCH_CASE}'")
    endif()

    if(NXT_BENCH_CASE STREQUAL "irq_wakeup" AND NOT CONFIG_NXT_SEMAPHORE_ENABLE)
        message(FATAL_ERROR "irq_wakeup requires NXT_SEMAPHORE_ENABLE")
    endif()

    set(NXT_BENCH_SOURCE "bench_${NXT_BENCH_CASE}_main.c")
    if(NXT_BENCH_CASE MATCHES "^tick_(one_expiry|expiry_burst)$")
        if(NOT CONFIG_NXT_TIMER_ENABLE)
            message(FATAL_ERROR "Expiry benchmarks require NXT_TIMER_ENABLE")
        endif()
        set(NXT_BENCH_SOURCE "bench_tick_idle_main.c")
    endif()

    set(NXT_BENCH_TARGET "test_bench_${NXT_BENCH_CASE}")
    nxt_add_firmware_test(
        ${NXT_BENCH_TARGET}
        "benchmark.${NXT_BENCH_CASE}"
        ${NXT_FIRMWARE_TEST_DIR}/benchmark/${NXT_BENCH_SOURCE}
    )
    if(NXT_BENCH_CASE STREQUAL "tick_one_expiry")
        target_compile_definitions(${NXT_BENCH_TARGET} PRIVATE NXT_BENCH_TIMER_COUNT=1)
    elseif(NXT_BENCH_CASE STREQUAL "tick_expiry_burst")
        target_compile_definitions(${NXT_BENCH_TARGET} PRIVATE NXT_BENCH_TIMER_COUNT=8)
    endif()
    target_sources(${NXT_BENCH_TARGET} PRIVATE
        ${NXT_FIRMWARE_TEST_DIR}/benchmark/nxt_bench_gpio.c
    )
endif()
