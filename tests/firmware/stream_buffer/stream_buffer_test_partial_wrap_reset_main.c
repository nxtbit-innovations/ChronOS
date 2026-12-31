/******************************************************************************
 * @file    stream_buffer_test_partial_wrap_reset_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise stream buffer partial transfers, wraparound and reset on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_stream_buffer.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1107U

static nxt_tcb_t test_tcb;
static uint32_t test_stack[STACK_SIZE_WORDS];
static nxt_stream_buffer_t test_stream;
static uint8_t stream_storage[5];
static char received[8];

static void stream_buffer_test_task(void *arg)
{
    uint32_t results = 0U;
    size_t transferred = 0U;
    size_t capacity = 0U;
    size_t space = 0U;
    bool empty = false;
    bool full = false;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_stream_buffer_create(
            &test_stream, stream_storage, sizeof(stream_storage)) ==
            NXT_KERNEL_OK &&
            nxt_stream_buffer_capacity(&test_stream, &capacity) == NXT_KERNEL_OK &&
            capacity == sizeof(stream_storage) &&
            nxt_stream_buffer_is_empty(&test_stream, &empty) == NXT_KERNEL_OK && empty,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_stream_buffer_send(
            &test_stream, "ABCD", 4U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 4U &&
            nxt_stream_buffer_receive(
                &test_stream, received, 3U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 3U &&
            received[0] == 'A' && received[1] == 'B' && received[2] == 'C',
        TEST_SUITE_ID, 1U << 1, results);

    NXT_TEST_ASSERT(
        nxt_stream_buffer_send(
            &test_stream, "EFGH", 4U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 4U &&
            nxt_stream_buffer_is_full(&test_stream, &full) == NXT_KERNEL_OK && full &&
            nxt_stream_buffer_send(
                &test_stream, "Z", 1U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 0U,
        TEST_SUITE_ID, 1U << 2, results);

    NXT_TEST_ASSERT(
        nxt_stream_buffer_receive(
            &test_stream, received, 5U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 5U &&
            received[0] == 'D' && received[1] == 'E' &&
            received[2] == 'F' && received[3] == 'G' &&
            received[4] == 'H' &&
            nxt_stream_buffer_is_empty(&test_stream, &empty) == NXT_KERNEL_OK && empty,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_stream_buffer_reset(&test_stream) == NXT_KERNEL_OK &&
            nxt_stream_buffer_space_available(&test_stream, &space) == NXT_KERNEL_OK &&
            space == sizeof(stream_storage) &&
            nxt_stream_buffer_receive(
                &test_stream, received, 1U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK && transferred == 0U,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_task_create(
            &test_tcb, stream_buffer_test_task, NULL,
            (uint8_t *)"StreamTest", test_stack,
            STACK_SIZE_WORDS, 2U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
