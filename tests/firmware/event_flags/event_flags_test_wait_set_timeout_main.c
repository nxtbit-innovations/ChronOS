/******************************************************************************
 * @file    event_flags_test_wait_set_timeout_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise event flag waits, signalling and timeout on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_event_flags.h"
#include "nxt_object.h"
#include "nxt_task.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1101U

static nxt_event_flags_t test_flags;
static nxt_tcb_t consumer_tcb;
static nxt_tcb_t setter_tcb;
static uint32_t consumer_stack[STACK_SIZE_WORDS];
static uint32_t setter_stack[STACK_SIZE_WORDS];

static void setter_task(void *arg)
{
    (void)arg;
    (void)nxt_delay(2U);
    (void)nxt_event_flags_set(&test_flags, 0x1U);
    (void)nxt_delay(2U);
    (void)nxt_event_flags_set(&test_flags, 0x2U);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

static void consumer_task(void *arg)
{
    uint32_t results = 0U;
    nxt_event_flags_bits_t value = UINT32_MAX;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_event_flags_get(&test_flags, &value) == NXT_TEST_API_OK &&
            value == 0U,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_event_flags_wait(
            &test_flags,
            0x3U,
            NXT_EVENT_WAIT_ALL | NXT_EVENT_AUTO_CLEAR,
            30U) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 1, results);

    value = UINT32_MAX;
    NXT_TEST_ASSERT(
        nxt_event_flags_get(&test_flags, &value) == NXT_TEST_API_OK &&
            value == 0U,
        TEST_SUITE_ID, 1U << 2, results);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(&test_flags, 0x4U) == NXT_TEST_API_OK &&
            nxt_event_flags_wait(
                &test_flags,
                0x4U,
                NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
                NXT_NO_WAIT) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_event_flags_wait(
            &test_flags,
            0x8U,
            NXT_EVENT_WAIT_ANY,
            3U) == NXT_KERNEL_TIMEOUT,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_ASSERT(
        nxt_event_flags_clear(&test_flags, 0x2U) == NXT_TEST_API_OK &&
            nxt_event_flags_destroy(&test_flags) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 5, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();

    if (nxt_event_flags_create(&test_flags) != NXT_TEST_API_OK ||
        nxt_object_set_shared(&test_flags.obj_header) != NXT_KERNEL_OK) {
        for (;;) {
        }
    }

    if (nxt_task_create(
            &consumer_tcb, consumer_task, NULL,
            (uint8_t *)"FlagConsumer", consumer_stack,
            STACK_SIZE_WORDS, 2U) != NXT_TEST_API_OK ||
        nxt_task_create(
            &setter_tcb, setter_task, NULL,
            (uint8_t *)"FlagSetter", setter_stack,
            STACK_SIZE_WORDS, 1U) != NXT_TEST_API_OK) {
        for (;;) {
        }
    }

    nxt_os_start();
    for (;;) {
    }
}
