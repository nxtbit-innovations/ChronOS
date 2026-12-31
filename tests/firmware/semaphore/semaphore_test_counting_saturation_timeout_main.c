/******************************************************************************
 * @file    semaphore_test_counting_saturation_timeout_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise semaphore counting, saturation and timed waits on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_semaphore.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1104U

static nxt_semaphore_t test_semaphore;
static nxt_tcb_t taker_tcb;
static nxt_tcb_t giver_tcb;
static uint32_t taker_stack[STACK_SIZE_WORDS];
static uint32_t giver_stack[STACK_SIZE_WORDS];

static void giver_task(void *arg)
{
    (void)arg;
    (void)nxt_delay(5U);
    (void)nxt_semaphore_give(&test_semaphore);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

static void taker_task(void *arg)
{
    uint32_t results = 0U;
    uint32_t count = UINT32_MAX;
    uint32_t maximum = 0U;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_semaphore_get_count(&test_semaphore, &count) == NXT_KERNEL_OK &&
            count == 1U &&
            nxt_semaphore_get_max_count(&test_semaphore, &maximum) == NXT_KERNEL_OK &&
            maximum == 3U,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_take(&test_semaphore, NXT_NO_WAIT) == NXT_KERNEL_OK &&
            nxt_semaphore_take(&test_semaphore, NXT_NO_WAIT) == NXT_KERNEL_TIMEOUT,
        TEST_SUITE_ID, 1U << 1, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_give(&test_semaphore) == NXT_KERNEL_OK &&
            nxt_semaphore_give(&test_semaphore) == NXT_KERNEL_OK &&
            nxt_semaphore_give(&test_semaphore) == NXT_KERNEL_OK &&
            nxt_semaphore_give(&test_semaphore) == NXT_KERNEL_ERR,
        TEST_SUITE_ID, 1U << 2, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_reset(&test_semaphore) == NXT_KERNEL_OK &&
            nxt_semaphore_get_count(&test_semaphore, &count) == NXT_KERNEL_OK &&
            count == 0U,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_take(&test_semaphore, 20U) == NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_take(&test_semaphore, 3U) == NXT_KERNEL_TIMEOUT &&
            nxt_semaphore_reset(&test_semaphore) == NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 5, results);

    NXT_TEST_ASSERT(
        nxt_semaphore_destroy(&test_semaphore) == NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 6, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_semaphore_create(
            &test_semaphore, 1U, 3U,
            NXT_PRIV_KERNEL, NXT_PERM_NONE,
            NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC) != NXT_KERNEL_OK ||
        nxt_object_set_shared(&test_semaphore.object) != NXT_KERNEL_OK ||
        nxt_task_create(
            &taker_tcb, taker_task, NULL,
            (uint8_t *)"SemaphoreTake", taker_stack,
            STACK_SIZE_WORDS, 2U) != NXT_TEST_API_OK ||
        nxt_task_create(
            &giver_tcb, giver_task, NULL,
            (uint8_t *)"SemaphoreGive", giver_stack,
            STACK_SIZE_WORDS, 1U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
