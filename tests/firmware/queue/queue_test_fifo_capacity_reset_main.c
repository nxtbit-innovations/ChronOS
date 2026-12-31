/******************************************************************************
 * @file    queue_test_fifo_capacity_reset_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise queue ordering, capacity and reset on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_queue.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1106U

static nxt_tcb_t test_tcb;
static uint32_t test_stack[STACK_SIZE_WORDS];
static nxt_queue_t test_queue;
static uint32_t queue_storage[2];

static void queue_test_task(void *arg)
{
    uint32_t results = 0U;
    uint32_t value = 0U;
    nxt_queue_stats_t stats;
    bool empty = false;
    bool full = false;
    uint32_t free_slots = 0U;
    uint32_t count = 0U;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_queue_create(
            &test_queue, queue_storage, sizeof(queue_storage[0]), 2U) ==
            NXT_KERNEL_OK &&
            nxt_queue_is_empty(&test_queue, &empty) == NXT_KERNEL_OK && empty &&
            nxt_queue_get_free(&test_queue, &free_slots) == NXT_KERNEL_OK && free_slots == 2U,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_queue_receive(&test_queue, &value, NXT_NO_WAIT) ==
            NXT_KERNEL_QUEUE_EMPTY &&
            nxt_queue_send(&test_queue, &(uint32_t){1U}, NXT_NO_WAIT) ==
            NXT_KERNEL_OK &&
            nxt_queue_send(&test_queue, &(uint32_t){2U}, NXT_NO_WAIT) ==
            NXT_KERNEL_OK &&
            nxt_queue_is_full(&test_queue, &full) == NXT_KERNEL_OK && full &&
            nxt_queue_send(&test_queue, &(uint32_t){3U}, NXT_NO_WAIT) ==
            NXT_KERNEL_QUEUE_FULL,
        TEST_SUITE_ID, 1U << 1, results);

    NXT_TEST_ASSERT(
        nxt_queue_peek(&test_queue, &value) == NXT_KERNEL_OK &&
            value == 1U &&
            nxt_queue_receive(&test_queue, &value, NXT_NO_WAIT) ==
                NXT_KERNEL_OK &&
            value == 1U &&
            nxt_queue_send(&test_queue, &(uint32_t){3U}, NXT_NO_WAIT) ==
                NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 2, results);

    NXT_TEST_ASSERT(
        nxt_queue_receive(&test_queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK &&
            value == 2U &&
            nxt_queue_receive(&test_queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK &&
            value == 3U,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_queue_get_stats(&test_queue, &stats) == NXT_KERNEL_OK && stats.send_count == 3U &&
            stats.receive_count == 3U && stats.overflow_count == 1U &&
            stats.peak_used == 2U,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_ASSERT(
        nxt_queue_send(&test_queue, &(uint32_t){9U}, NXT_NO_WAIT) ==
            NXT_KERNEL_OK &&
            nxt_queue_reset(&test_queue) == NXT_KERNEL_OK &&
            nxt_queue_get_count(&test_queue, &count) == NXT_KERNEL_OK && count == 0U &&
            nxt_queue_destroy(&test_queue) == NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 5, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_task_create(
            &test_tcb, queue_test_task, NULL,
            (uint8_t *)"QueueTest", test_stack,
            STACK_SIZE_WORDS, 2U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
