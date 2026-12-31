/******************************************************************************
 * @file    system_soak_idle_main.c
 * @author  NxtCore-SRT
 * @brief   Run the idle-load integration workload on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "../../../kernel/task/nxt_idle_task.h"
#include "nxt_event_flags.h"
#include "nxt_mutex.h"
#include "nxt_object.h"
#include "nxt_task.h"

#include <stdbool.h>
#include <stdint.h>

#define STACK_SIZE_WORDS 512U
#define IDLE_LOAD_BUSY_TICKS 9997U
#define IDLE_LOAD_DELAY_TICKS 3U
#define IDLE_PROCESSING_ITEMS 32U
#define IDLE_SAMPLE_READY 0x1U
#define IDLE_REPORT_READY 0x2U
#define IDLE_REPORT_DONE 0x4U
#define IDLE_LOAD_CYCLE_MARKER 0x49444C45U
#define IDLE_UTILIZATION_MARKER 0x49445043U
#define IDLE_PIPELINE_MARKER 0x49445050U
#define IDLE_FAILURE_MARKER 0xBAD10000U

static nxt_tcb_t g_load_tcb;
static nxt_tcb_t g_processor_tcb;
static nxt_tcb_t g_reporter_tcb;
static uint32_t g_load_stack[STACK_SIZE_WORDS];
static uint32_t g_processor_stack[STACK_SIZE_WORDS];
static uint32_t g_reporter_stack[STACK_SIZE_WORDS];
static nxt_mutex_t g_pipeline_mutex;
static nxt_event_flags_t g_pipeline_events;
static struct
{
    uint32_t sequence;
    uint32_t work_items;
    uint32_t input_checksum;
    uint32_t processed_checksum;
    uint32_t report_checksum;
} g_pipeline_sample;
static volatile uint32_t g_idle_runtime_cycles;
static uint32_t g_idle_last_cycle;
static bool g_idle_baseline_valid;

void nxt_idle_hook(void)
{
    uint32_t current_cycle = DWT->CYCCNT;

    if (g_idle_baseline_valid) {
        uint32_t elapsed_cycles = current_cycle - g_idle_last_cycle;
        uint32_t maximum_gap_cycles = SystemCoreClock / 100U;

        if (elapsed_cycles <= maximum_gap_cycles) {
            g_idle_runtime_cycles += elapsed_cycles;
        }
    }

    g_idle_last_cycle = current_cycle;
    g_idle_baseline_valid = true;
}

static uint32_t idle_process_checksum(uint32_t checksum, uint32_t sequence)
{
    uint32_t item;

    for (item = 0U; item < IDLE_PROCESSING_ITEMS; ++item) {
        checksum ^= sequence + 0x9E3779B9U +
                    (checksum << 6U) + (checksum >> 2U) + item;
        checksum = (checksum << 7U) | (checksum >> 25U);
    }

    return checksum;
}

static nxt_api_status_t idle_pipeline_lock(void)
{
    return nxt_mutex_lock(&g_pipeline_mutex, NXT_WAIT_FOREVER);
}

static void idle_load_fail(uint32_t code, int status)
{
    NXTRACE_EVENT_PARAM(
        NXT_TRACE_EVENT_USER,
        IDLE_FAILURE_MARKER,
        ((code & 0xFFFFU) << 16U) | ((uint32_t)status & 0xFFFFU));
    printf("[IDLE LOAD FAIL] code=%lu status=%d\r\n",
           (unsigned long)code,
           status);

    for (;;) {
        (void)nxt_delay(1000U);
    }
}

static void idle_load_task(void *argument)
{
    uint32_t cycle = 0U;
    const uint32_t busy_cycles = (uint32_t)(
        ((uint64_t)SystemCoreClock * IDLE_LOAD_BUSY_TICKS) / 1000U);
    uint32_t sample_start_cycles = DWT->CYCCNT;
    uint32_t sample_start_idle_cycles = g_idle_runtime_cycles;

    (void)argument;

    for (;;) {
        uint32_t start_cycles = DWT->CYCCNT;
        nxt_api_status_t status;
        uint32_t sample_end_cycles;
        uint32_t elapsed_cycles;
        uint32_t idle_cycles;
        uint32_t idle_basis_points;
        uint32_t work_checksum = 0xC001D00DU ^ (cycle + 1U);
        uint32_t work_items = 0U;

        while ((uint32_t)(DWT->CYCCNT - start_cycles) < busy_cycles) {
            work_checksum ^= work_checksum << 13U;
            work_checksum ^= work_checksum >> 17U;
            work_checksum ^= work_checksum << 5U;
            work_checksum += ++work_items;
        }

        status = idle_pipeline_lock();
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(2U, status);
        }
        g_pipeline_sample.sequence = cycle + 1U;
        g_pipeline_sample.work_items = work_items;
        g_pipeline_sample.input_checksum = work_checksum;
        g_pipeline_sample.processed_checksum = 0U;
        g_pipeline_sample.report_checksum = 0U;
        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(3U, status);
        }

        status = nxt_event_flags_set(&g_pipeline_events, IDLE_SAMPLE_READY);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(4U, status);
        }
        status = nxt_event_flags_wait(
            &g_pipeline_events,
            IDLE_REPORT_DONE,
            NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(5U, status);
        }

        NXTRACE_EVENT_PARAM(
            NXT_TRACE_EVENT_USER,
            IDLE_LOAD_CYCLE_MARKER,
            ++cycle);

        status = nxt_delay(IDLE_LOAD_DELAY_TICKS);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(6U, status);
        }

        sample_end_cycles = DWT->CYCCNT;
        elapsed_cycles = sample_end_cycles - sample_start_cycles;
        idle_cycles = g_idle_runtime_cycles - sample_start_idle_cycles;
        if (elapsed_cycles == 0U ||
            idle_cycles > elapsed_cycles ||
            (uint64_t)idle_cycles * 10000U < elapsed_cycles) {
            idle_load_fail(7U, NXT_KERNEL_ERR);
        }

        idle_basis_points = (uint32_t)(
            ((uint64_t)idle_cycles * 10000U) / elapsed_cycles);
        NXTRACE_EVENT_PARAM(
            NXT_TRACE_EVENT_USER,
            IDLE_UTILIZATION_MARKER,
            idle_basis_points);
        printf("[IDLE LOAD] idle=%lu x0.01%% task_load=%lu x0.01%%\r\n",
               (unsigned long)idle_basis_points,
               (unsigned long)(10000U - idle_basis_points));

        sample_start_cycles = sample_end_cycles;
        sample_start_idle_cycles = g_idle_runtime_cycles;
    }
}

static void idle_processor_task(void *argument)
{
    uint32_t last_sequence = 0U;

    (void)argument;

    for (;;) {
        nxt_api_status_t status;
        uint32_t sequence;
        uint32_t work_items;
        uint32_t input_checksum;
        uint32_t processed_checksum;

        status = nxt_event_flags_wait(
            &g_pipeline_events,
            IDLE_SAMPLE_READY,
            NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(10U, status);
        }
        status = idle_pipeline_lock();
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(11U, status);
        }
        sequence = g_pipeline_sample.sequence;
        work_items = g_pipeline_sample.work_items;
        input_checksum = g_pipeline_sample.input_checksum;
        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(12U, status);
        }
        if (sequence != last_sequence + 1U || work_items == 0U) {
            idle_load_fail(13U, NXT_KERNEL_INVALID_PARAM);
        }

        processed_checksum = idle_process_checksum(input_checksum, sequence);

        status = idle_pipeline_lock();
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(14U, status);
        }
        if (g_pipeline_sample.sequence != sequence) {
            (void)nxt_mutex_unlock(&g_pipeline_mutex);
            idle_load_fail(15U, NXT_KERNEL_INVALID_PARAM);
        }
        g_pipeline_sample.processed_checksum = processed_checksum;
        g_pipeline_sample.report_checksum =
            sequence ^ work_items ^ input_checksum ^ processed_checksum;
        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(16U, status);
        }

        last_sequence = sequence;
        status = nxt_event_flags_set(&g_pipeline_events, IDLE_REPORT_READY);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(17U, status);
        }
    }
}

static void idle_reporter_task(void *argument)
{
    uint32_t last_sequence = 0U;

    (void)argument;

    for (;;) {
        nxt_api_status_t status;
        uint32_t sequence;
        uint32_t work_items;
        uint32_t input_checksum;
        uint32_t processed_checksum;
        uint32_t report_checksum;

        status = nxt_event_flags_wait(
            &g_pipeline_events,
            IDLE_REPORT_READY,
            NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(20U, status);
        }
        status = idle_pipeline_lock();
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(21U, status);
        }
        sequence = g_pipeline_sample.sequence;
        work_items = g_pipeline_sample.work_items;
        input_checksum = g_pipeline_sample.input_checksum;
        processed_checksum = g_pipeline_sample.processed_checksum;
        report_checksum = g_pipeline_sample.report_checksum;
        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(22U, status);
        }
        if (sequence != last_sequence + 1U ||
            processed_checksum !=
                idle_process_checksum(input_checksum, sequence) ||
            report_checksum !=
                (sequence ^ work_items ^ input_checksum ^ processed_checksum)) {
            idle_load_fail(23U, NXT_KERNEL_INVALID_PARAM);
        }

        last_sequence = sequence;
        NXTRACE_EVENT_PARAM(
            NXT_TRACE_EVENT_USER,
            IDLE_PIPELINE_MARKER,
            sequence);
        status = nxt_event_flags_set(&g_pipeline_events, IDLE_REPORT_DONE);
        if (status != NXT_TEST_API_OK) {
            idle_load_fail(24U, status);
        }
    }
}

static void idle_load_boot_failure(const char *step, int status)
{
    printf("[IDLE LOAD INIT FAIL] %s status=%d\r\n", step, status);
    for (;;) {
    }
}

int main(void)
{
    nxt_kernel_status_t kernel_status;
    nxt_api_status_t status;

    nxt_test_init();
    printf("[IDLE LOAD] Target application load ~= 99.99%%\r\n");
    printf("[IDLE LOAD] Busy=%lu ticks; delay=%lu ticks\r\n",
           (unsigned long)IDLE_LOAD_BUSY_TICKS,
           (unsigned long)IDLE_LOAD_DELAY_TICKS);

    status = nxt_mutex_create(&g_pipeline_mutex);
    if (status != NXT_TEST_API_OK) {
        idle_load_boot_failure("mutex create", status);
    }
    kernel_status = nxt_object_set_shared(&g_pipeline_mutex.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        idle_load_boot_failure("mutex share", kernel_status);
    }
    status = nxt_event_flags_create(&g_pipeline_events);
    if (status != NXT_TEST_API_OK) {
        idle_load_boot_failure("event flags create", status);
    }
    kernel_status = nxt_object_set_shared(&g_pipeline_events.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        idle_load_boot_failure("event flags share", kernel_status);
    }

    status = nxt_task_create(
        &g_load_tcb,
        idle_load_task,
        NULL,
        (uint8_t *)"IdleLoad",
        g_load_stack,
        STACK_SIZE_WORDS,
        3U);
    if (status != NXT_TEST_API_OK) {
        idle_load_boot_failure("load task", status);
    }

    status = nxt_task_create(
        &g_processor_tcb,
        idle_processor_task,
        NULL,
        (uint8_t *)"IdleProcessor",
        g_processor_stack,
        STACK_SIZE_WORDS,
        2U);
    if (status != NXT_TEST_API_OK) {
        idle_load_boot_failure("processor task", status);
    }
    status = nxt_task_create(
        &g_reporter_tcb,
        idle_reporter_task,
        NULL,
        (uint8_t *)"IdleReporter",
        g_reporter_stack,
        STACK_SIZE_WORDS,
        1U);
    if (status != NXT_TEST_API_OK) {
        idle_load_boot_failure("reporter task", status);
    }

    printf("[IDLE LOAD] Starting producer/processor/reporter pipeline\r\n");
    nxt_os_start();

    for (;;) {
    }
}
