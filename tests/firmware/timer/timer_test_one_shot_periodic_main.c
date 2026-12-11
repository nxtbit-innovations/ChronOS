/******************************************************************************
 * @file    timer_test_one_shot_periodic_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise one-shot and periodic software timers on target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_task.h"
#include "nxt_timer.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1102U

static nxt_tcb_t test_tcb;
static uint32_t test_stack[STACK_SIZE_WORDS];
static nxt_timer_t one_shot;
static nxt_timer_t periodic;
static volatile uint32_t one_shot_count;
static volatile uint32_t periodic_count;

static void one_shot_callback(void *arg)
{
    (void)arg;
    one_shot_count++;
}

static void periodic_callback(void *arg)
{
    (void)arg;
    periodic_count++;
}

static void timer_test_task(void *arg)
{
    uint32_t results = 0U;
    nxt_timer_state_t state = NXT_TIMER_RUNNING;
    uint32_t remaining = UINT32_MAX;
    uint32_t stopped_count;

    (void)arg;
    NXT_TEST_ASSERT(
        nxt_timer_create(
                &one_shot, NXT_TIMER_ONE_SHOT, 4U,
            one_shot_callback, NULL) == NXT_TEST_API_OK &&
            nxt_timer_create(
                &periodic, NXT_TIMER_PERIODIC, 2U,
                periodic_callback, NULL) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 0, results);

    NXT_TEST_ASSERT(
        nxt_timer_get_state(&one_shot, &state) == NXT_TEST_API_OK &&
            state == NXT_TIMER_STOPPED &&
            nxt_timer_get_remaining(&one_shot, &remaining) == NXT_TEST_API_OK &&
            remaining == 0U,
        TEST_SUITE_ID, 1U << 1, results);

    NXT_TEST_ASSERT(
        nxt_timer_start(&one_shot) == NXT_TEST_API_OK &&
            nxt_timer_start(&periodic) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 2, results);
    (void)nxt_delay(8U);

    NXT_TEST_ASSERT(
        one_shot_count == 1U && periodic_count >= 2U &&
            nxt_timer_get_state(&one_shot, &state) == NXT_TEST_API_OK &&
            state == NXT_TIMER_STOPPED,
        TEST_SUITE_ID, 1U << 3, results);

    NXT_TEST_ASSERT(
        nxt_timer_stop(&periodic) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 4, results);
    stopped_count = periodic_count;
    (void)nxt_delay(3U);
    NXT_TEST_ASSERT(
        periodic_count == stopped_count &&
            nxt_timer_restart(&one_shot) == NXT_TEST_API_OK &&
            nxt_timer_change_period(&periodic, 1U) == NXT_TEST_API_OK &&
            nxt_timer_start(&periodic) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 5, results);
    (void)nxt_delay(5U);

    NXT_TEST_ASSERT(
        one_shot_count == 2U && periodic_count > stopped_count &&
            nxt_timer_stop(&periodic) == NXT_TEST_API_OK &&
            nxt_timer_destroy(&one_shot) == NXT_TEST_API_OK &&
            nxt_timer_destroy(&periodic) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 6, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (__nxt_internal_task_create(
            &test_tcb, timer_test_task, NULL,
            (uint8_t *)"TimerTest", test_stack,
            STACK_SIZE_WORDS, 2U,
            NXT_PRIV_KERNEL,
            NXT_PERM_TASK_DELAY |
                NXT_PERM_TIMER_CREATE |
                NXT_PERM_TIMER_DESTROY |
                NXT_PERM_TIMER_START |
                NXT_PERM_TIMER_RESTART |
                NXT_PERM_TIMER_STOP |
                NXT_PERM_TIMER_CHANGE_PERIOD |
                NXT_PERM_TIMER_QUERY) != NXT_KERNEL_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
