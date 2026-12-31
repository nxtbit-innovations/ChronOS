/******************************************************************************
 * @file    system_soak_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise kernel components in the integration soak workload.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_event_flags.h"
#include "nxt_mempool.h"
#include "nxt_mutex.h"
#include "nxt_object.h"
#include "nxt_queue.h"
#include "nxt_semaphore.h"
#include "nxt_stream_buffer.h"
#include "nxt_task.h"
#include "nxt_timer.h"

#include <stdbool.h>
#include <stdint.h>

#define STACK_SIZE_WORDS 512U
#define SOAK_CYCLE_TICKS 60000U
#define SOAK_CAPTURE_SETTLE_TICKS 10000U
#define SOAK_WAIT_TICKS 120000U
#define SOAK_TIMER_PERIOD_TICKS (SOAK_CYCLE_TICKS / 2U)
#define SOAK_LED_BLINK_TICKS 500U
#define SOAK_LED_FAILURE_BLINK_TICKS 100U
#define SOAK_REPORT_READY 0x1U
#define SOAK_CYCLE_MARKER 0x534F414BU
#define SOAK_FAILURE_MARKER 0xBAD00000U
#define SOAK_CHECKSUM_SEED 0xA51C0DE1U
#define SOAK_POOL_BLOCK_COUNT 2U

typedef struct
{
    uint32_t sequence;
    uint32_t temperature_millidegrees;
    uint32_t supply_millivolts;
    uint32_t checksum;
} soak_sample_t;

typedef struct
{
    uint32_t sequence;
    uint32_t checksum;
} soak_report_t;

static nxt_tcb_t g_sampler_tcb;
static nxt_tcb_t g_processor_tcb;
static nxt_tcb_t g_reporter_tcb;
static nxt_tcb_t g_heartbeat_tcb;
static uint32_t g_sampler_stack[STACK_SIZE_WORDS];
static uint32_t g_processor_stack[STACK_SIZE_WORDS];
static uint32_t g_reporter_stack[STACK_SIZE_WORDS];
static uint32_t g_heartbeat_stack[STACK_SIZE_WORDS];

static nxt_mutex_t g_pipeline_mutex;
static nxt_semaphore_t g_sample_ready;
static nxt_event_flags_t g_report_flags;
static nxt_queue_t g_sample_queue;
static void *g_sample_queue_storage[SOAK_POOL_BLOCK_COUNT];
static nxt_mailbox_t g_sample_mailbox;
static soak_sample_t g_mailbox_storage;
static nxt_stream_buffer_t g_report_stream;
static uint8_t g_report_stream_storage[sizeof(soak_report_t) * 2U];
static nxt_mempool_t g_sample_pool;
static uint32_t g_sample_pool_storage[
    SOAK_POOL_BLOCK_COUNT * (sizeof(soak_sample_t) / sizeof(uint32_t))];
static nxt_timer_t g_heartbeat_timer;

static volatile uint32_t g_timer_expirations;
static volatile bool g_soak_failed;
static uint32_t g_reported_cycles;
static uint32_t g_last_report_timer_expirations;

static void soak_led_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;

    GPIOA->MODER &= ~(3U << 10U);
    GPIOA->MODER |= (1U << 10U);
    GPIOA->OTYPER &= ~(1U << 5U);
    GPIOA->PUPDR &= ~(3U << 10U);
    GPIOA->BSRR = GPIO_BSRR_BR5;
}

static uint32_t soak_sample_checksum(uint32_t sequence)
{
    uint32_t temperature_millidegrees = 20000U + (sequence % 5000U);
    uint32_t supply_millivolts = 3300U + (sequence % 101U);

    return SOAK_CHECKSUM_SEED ^ sequence ^
           temperature_millidegrees ^ supply_millivolts;
}

static bool soak_samples_equal(
    const soak_sample_t *left,
    const soak_sample_t *right)
{
    return left->sequence == right->sequence &&
           left->temperature_millidegrees == right->temperature_millidegrees &&
           left->supply_millivolts == right->supply_millivolts &&
           left->checksum == right->checksum;
}

static nxt_api_status_t soak_mutex_lock(void)
{
    nxt_api_status_t status;

    for (;;) {
        status = nxt_mutex_lock(&g_pipeline_mutex, NXT_NO_WAIT);
        if (status != NXT_KERNEL_BUSY) {
            return status;
        }

        status = nxt_delay(1U);
        if (status != NXT_TEST_API_OK) {
            return status;
        }
    }
}

static void soak_fail(uint32_t code, int status)
{
    g_soak_failed = true;
    NXTRACE_EVENT_PARAM(
        NXT_TRACE_EVENT_USER,
        SOAK_FAILURE_MARKER,
        ((code & 0xFFFFU) << 16U) | ((uint32_t)status & 0xFFFFU));
    printf("[SOAK FAIL] code=0x%08lX status=%d\r\n",
           (unsigned long)code,
           status);

    for (;;) {
        (void)nxt_delay(1000U);
    }
}

static void soak_timer_callback(void *argument)
{
    (void)argument;
    g_timer_expirations++;
}

static void soak_heartbeat_task(void *argument)
{
    bool led_on = false;

    (void)argument;

    for (;;) {
        nxt_api_status_t status;
        uint32_t blink_ticks = g_soak_failed
            ? SOAK_LED_FAILURE_BLINK_TICKS
            : SOAK_LED_BLINK_TICKS;

        led_on = !led_on;
        GPIOA->BSRR = led_on ? GPIO_BSRR_BS5 : GPIO_BSRR_BR5;

        status = nxt_delay(blink_ticks);
        if (status != NXT_TEST_API_OK) {
            soak_fail(20U, status);
        }
    }
}

static void soak_sampler_task(void *argument)
{
    nxt_api_status_t status;
    uint32_t sequence = 0U;

    (void)argument;

    status = nxt_timer_start(&g_heartbeat_timer);
    if (status != NXT_TEST_API_OK) {
        soak_fail(1U, status);
    }

    status = nxt_delay(SOAK_CAPTURE_SETTLE_TICKS);
    if (status != NXT_TEST_API_OK) {
        soak_fail(2U, status);
    }

    for (;;) {
        soak_sample_t *sample;
        void *block = NULL;

        status = soak_mutex_lock();
        if (status != NXT_TEST_API_OK) {
            soak_fail(3U, status);
        }
        status = (nxt_api_status_t)nxt_mempool_alloc(
            &g_sample_pool, &block, NXT_NO_WAIT);
        if (nxt_mutex_unlock(&g_pipeline_mutex) != NXT_TEST_API_OK) {
            soak_fail(4U, NXT_KERNEL_PERMISSION_DENIED);
        }
        if (status != NXT_KERNEL_OK || block == NULL) {
            soak_fail(5U, status);
        }

        sample = (soak_sample_t *)block;
        sample->sequence = ++sequence;
        sample->temperature_millidegrees = 20000U + (sequence % 5000U);
        sample->supply_millivolts = 3300U + (sequence % 101U);
        sample->checksum = soak_sample_checksum(sequence);

        status = soak_mutex_lock();
        if (status != NXT_TEST_API_OK) {
            soak_fail(6U, status);
        }
        status = (nxt_api_status_t)nxt_queue_send(
            &g_sample_queue, &block, NXT_NO_WAIT);
        if (status == NXT_KERNEL_OK) {
            status = (nxt_api_status_t)nxt_mailbox_send(
                &g_sample_mailbox, sample, NXT_NO_WAIT);
        }
        if (nxt_mutex_unlock(&g_pipeline_mutex) != NXT_TEST_API_OK) {
            soak_fail(7U, NXT_KERNEL_PERMISSION_DENIED);
        }
        if (status != NXT_KERNEL_OK) {
            soak_fail(8U, status);
        }

        status = (nxt_api_status_t)nxt_semaphore_give(&g_sample_ready);
        if (status != NXT_KERNEL_OK) {
            soak_fail(9U, status);
        }

        status = nxt_delay(SOAK_CYCLE_TICKS);
        if (status != NXT_TEST_API_OK) {
            soak_fail(10U, status);
        }
    }
}

static void soak_processor_task(void *argument)
{
    (void)argument;

    for (;;) {
        nxt_kernel_status_t kernel_status;
        nxt_api_status_t status;
        soak_sample_t *queued_sample = NULL;
        soak_sample_t mailbox_sample;
        soak_report_t report;
        size_t transferred = 0U;

        kernel_status = nxt_semaphore_take(&g_sample_ready, SOAK_WAIT_TICKS);
        if (kernel_status != NXT_KERNEL_OK) {
            soak_fail(11U, kernel_status);
        }

        status = soak_mutex_lock();
        if (status != NXT_TEST_API_OK) {
            soak_fail(12U, status);
        }

        kernel_status = nxt_queue_receive(
            &g_sample_queue, &queued_sample, NXT_NO_WAIT);
        if (kernel_status == NXT_KERNEL_OK) {
            kernel_status = nxt_mailbox_receive(
                &g_sample_mailbox, &mailbox_sample, NXT_NO_WAIT);
        }
        if (kernel_status == NXT_KERNEL_OK &&
            (queued_sample == NULL ||
             !soak_samples_equal(queued_sample, &mailbox_sample) ||
             mailbox_sample.checksum !=
                 soak_sample_checksum(mailbox_sample.sequence))) {
            kernel_status = NXT_KERNEL_INVALID_PARAM;
        }

        if (kernel_status == NXT_KERNEL_OK) {
            report.sequence = mailbox_sample.sequence;
            report.checksum = mailbox_sample.checksum;
            if (nxt_stream_buffer_send(
                    &g_report_stream,
                    &report,
                    sizeof(report),
                    NXT_NO_WAIT, &transferred) != NXT_KERNEL_OK ||
                transferred != sizeof(report)) {
                kernel_status = NXT_KERNEL_ERR;
            }
        }
        if (kernel_status == NXT_KERNEL_OK) {
            kernel_status = nxt_mempool_free(&g_sample_pool, queued_sample);
        }

        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            soak_fail(13U, status);
        }
        if (kernel_status != NXT_KERNEL_OK) {
            soak_fail(14U, kernel_status);
        }

        status = nxt_event_flags_set(&g_report_flags, SOAK_REPORT_READY);
        if (status != NXT_TEST_API_OK) {
            soak_fail(15U, status);
        }
    }
}

static void soak_reporter_task(void *argument)
{
    (void)argument;

    for (;;) {
        nxt_api_status_t status;
        soak_report_t report;
        nxt_mempool_stats_t pool_stats;
        nxt_queue_stats_t queue_stats;
        nxt_mailbox_stats_t mailbox_stats;
        nxt_api_status_t queue_status;
        nxt_api_status_t mailbox_status;
        nxt_api_status_t stream_status;
        nxt_api_status_t available_status;
        size_t available = 0U;
        uint32_t timer_expirations;
        size_t received;

        status = nxt_event_flags_wait(
            &g_report_flags,
            SOAK_REPORT_READY,
            NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
            SOAK_WAIT_TICKS);
        if (status != NXT_TEST_API_OK) {
            soak_fail(16U, status);
        }

        status = soak_mutex_lock();
        if (status != NXT_TEST_API_OK) {
            soak_fail(17U, status);
        }

        stream_status = nxt_stream_buffer_receive(
            &g_report_stream,
            &report,
            sizeof(report),
            NXT_NO_WAIT, &received);
        queue_status = nxt_queue_get_stats(&g_sample_queue, &queue_stats);
        mailbox_status = nxt_mailbox_get_stats(&g_sample_mailbox, &mailbox_stats);
        available_status = nxt_stream_buffer_bytes_available(&g_report_stream, &available);
        status = (nxt_api_status_t)nxt_mempool_get_stats(
            &g_sample_pool, &pool_stats);
        timer_expirations = g_timer_expirations;

        if (stream_status != NXT_KERNEL_OK ||
            received != sizeof(report) ||
            report.sequence != g_reported_cycles + 1U ||
            report.checksum != soak_sample_checksum(report.sequence) ||
            status != NXT_KERNEL_OK ||
            queue_status != NXT_KERNEL_OK ||
            queue_stats.send_count != report.sequence ||
            queue_stats.receive_count != report.sequence ||
            queue_stats.overflow_count != 0U ||
            mailbox_status != NXT_KERNEL_OK ||
            mailbox_stats.send_count != report.sequence ||
            mailbox_stats.receive_count != report.sequence ||
            mailbox_stats.overwrite_count != 0U ||
            mailbox_stats.receive_fail != 0U ||
            pool_stats.free_blocks != SOAK_POOL_BLOCK_COUNT ||
            pool_stats.used_blocks != 0U ||
            pool_stats.allocation_count != report.sequence ||
            pool_stats.free_count != report.sequence ||
            pool_stats.allocation_failures != 0U ||
            available_status != NXT_KERNEL_OK || available != 0U ||
            (report.sequence > 1U &&
             timer_expirations == g_last_report_timer_expirations)) {
            (void)nxt_mutex_unlock(&g_pipeline_mutex);
            soak_fail(18U, NXT_KERNEL_INVALID_PARAM);
        }

        g_reported_cycles = report.sequence;
        g_last_report_timer_expirations = timer_expirations;

        status = nxt_mutex_unlock(&g_pipeline_mutex);
        if (status != NXT_TEST_API_OK) {
            soak_fail(19U, status);
        }

        NXTRACE_EVENT_PARAM(
            NXT_TRACE_EVENT_USER,
            SOAK_CYCLE_MARKER,
            report.sequence);
        printf(
            "[SOAK] PASS cycle=%lu checksum=0x%08lX timer_expirations=%lu\r\n",
            (unsigned long)report.sequence,
            (unsigned long)report.checksum,
            (unsigned long)timer_expirations);
    }
}

static void soak_boot_failure(const char *step, int status)
{
    g_soak_failed = true;
    GPIOA->BSRR = GPIO_BSRR_BS5;
    printf("[SOAK INIT FAIL] %s status=%d\r\n", step, status);
    for (;;) {
    }
}

int main(void)
{
    nxt_kernel_status_t kernel_status;
    nxt_api_status_t api_status;
    nxt_api_status_t stream_status;

    nxt_test_init();
    soak_led_init();
    printf("[SOAK] UART2 logging enabled (115200 8N1); LD2 heartbeat on PA5\r\n");

    api_status = nxt_mutex_create(&g_pipeline_mutex);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("mutex create", api_status);
    }
    kernel_status = nxt_object_set_shared(&g_pipeline_mutex.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("mutex share", kernel_status);
    }

    api_status = nxt_event_flags_create(&g_report_flags);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("event flags create", api_status);
    }
    kernel_status = nxt_object_set_shared(&g_report_flags.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("event flags share", kernel_status);
    }

    kernel_status = nxt_semaphore_create(
        &g_sample_ready,
        0U,
        1U,
        NXT_PRIV_KERNEL,
        NXT_PERM_NONE,
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("semaphore", kernel_status);
    }
    kernel_status = nxt_object_set_shared(&g_sample_ready.object);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("semaphore share", kernel_status);
    }

    kernel_status = nxt_queue_create(
        &g_sample_queue,
        g_sample_queue_storage,
        sizeof(g_sample_queue_storage[0]),
        SOAK_POOL_BLOCK_COUNT);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("queue", kernel_status);
    }
    kernel_status = nxt_object_set_shared(&g_sample_queue.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("queue share", kernel_status);
    }

    kernel_status = nxt_mailbox_create(
        &g_sample_mailbox,
        &g_mailbox_storage,
        sizeof(g_mailbox_storage));
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("mailbox", kernel_status);
    }
    kernel_status = nxt_object_set_shared(&g_sample_mailbox.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("mailbox share", kernel_status);
    }

    stream_status = nxt_stream_buffer_create(
        &g_report_stream,
        g_report_stream_storage,
        sizeof(g_report_stream_storage));
    if (stream_status != NXT_KERNEL_OK) {
        soak_boot_failure("stream buffer", stream_status);
    }
    kernel_status = nxt_object_set_shared(&g_report_stream.object);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("stream buffer share", kernel_status);
    }
    kernel_status = nxt_mempool_create(
        &g_sample_pool,
        g_sample_pool_storage,
        SOAK_POOL_BLOCK_COUNT,
        sizeof(soak_sample_t));
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("memory pool", kernel_status);
    }
    kernel_status = nxt_object_set_shared(&g_sample_pool.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("memory pool share", kernel_status);
    }

    api_status = nxt_timer_create(
        &g_heartbeat_timer,
        NXT_TIMER_PERIODIC,
        SOAK_TIMER_PERIOD_TICKS,
        soak_timer_callback,
        NULL);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("heartbeat timer", api_status);
    }
    kernel_status = nxt_object_set_shared(&g_heartbeat_timer.obj_header);
    if (kernel_status != NXT_KERNEL_OK) {
        soak_boot_failure("heartbeat timer share", kernel_status);
    }

    api_status = nxt_task_create(
        &g_sampler_tcb,
        soak_sampler_task,
        NULL,
        (uint8_t *)"SoakSampler",
        g_sampler_stack,
        STACK_SIZE_WORDS,
        3U);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("sampler task", api_status);
    }

    api_status = nxt_task_create(
        &g_processor_tcb,
        soak_processor_task,
        NULL,
        (uint8_t *)"SoakProcessor",
        g_processor_stack,
        STACK_SIZE_WORDS,
        2U);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("processor task", api_status);
    }

    api_status = nxt_task_create(
        &g_reporter_tcb,
        soak_reporter_task,
        NULL,
        (uint8_t *)"SoakReporter",
        g_reporter_stack,
        STACK_SIZE_WORDS,
        1U);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("reporter task", api_status);
    }

    api_status = nxt_task_create(
        &g_heartbeat_tcb,
        soak_heartbeat_task,
        NULL,
        (uint8_t *)"SoakHeartbeat",
        g_heartbeat_stack,
        STACK_SIZE_WORDS,
        4U);
    if (api_status != NXT_TEST_API_OK) {
        soak_boot_failure("heartbeat task", api_status);
    }

    printf("[SOAK] Starting integrated telemetry pipeline\r\n");
    printf("[SOAK] Sample period=%lu ticks timer period=%lu ticks\r\n",
           (unsigned long)SOAK_CYCLE_TICKS,
           (unsigned long)SOAK_TIMER_PERIOD_TICKS);
    printf("[SOAK] LD2 toggles every %lu ms; failures use a faster blink\r\n",
           (unsigned long)SOAK_LED_BLINK_TICKS);
    nxt_os_start();

    for (;;) {
    }
}
