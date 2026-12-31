/******************************************************************************
 * @file    task_test_suspend_resume_delete_main.c
 * @author  NxtCore-SRT
 * @brief   Exercise task suspension, exit, destruction and storage reuse.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "../test_common.h"

#include "nxt_task.h"
#include "nxt_object.h"
#include "nxt_syscall.h"

#define STACK_SIZE_WORDS 512U
#define TEST_SUITE_ID 0x1103U
#define TRACE_CAPTURE_SETTLE_TICKS 10000U

static nxt_tcb_t worker_tcb;
static nxt_tcb_t controller_tcb;
static uint32_t worker_stack[STACK_SIZE_WORDS];
static uint32_t controller_stack[STACK_SIZE_WORDS];
static volatile uint32_t worker_count;
static volatile bool returning_worker_ran;
static volatile bool self_destroy_worker_ran;
static volatile bool self_destroy_returned;

static void worker_task(void *arg)
{
    (void)arg;
    for (;;) {
        worker_count++;
        (void)nxt_delay(50U);
    }
}

/* Returning from the entry function must release the task registration. */
static void returning_worker(void *arg)
{
    (void)arg;
    returning_worker_ran = true;
}

/* A shared task can destroy itself without resuming this call site. */
static void self_destroy_worker(void *arg)
{
    (void)arg;
    self_destroy_worker_ran = true;
    (void)nxt_task_destroy(&worker_tcb);
    self_destroy_returned = true;
}

static void controller_task(void *arg)
{
    uint32_t results = 0U;
    uint32_t stopped_count;

    (void)arg;
    (void)nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);
    (void)nxt_delay(5U);
    NXT_TEST_ASSERT(
        worker_count > 0U &&
            nxt_task_suspend(&worker_tcb) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 0, results);

    stopped_count = worker_count;
    (void)nxt_delay(4U);
    NXT_TEST_ASSERT(
        worker_count == stopped_count &&
            nxt_task_resume(&worker_tcb) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 1, results);

    (void)nxt_delay(3U);
    NXT_TEST_ASSERT(
        worker_count > stopped_count &&
            nxt_task_suspend(&worker_tcb) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 2, results);

    stopped_count = worker_count;
    NXT_TEST_ASSERT(
        nxt_task_destroy(&worker_tcb) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 3, results);
    (void)nxt_delay(3U);
    NXT_TEST_ASSERT(
        worker_count == stopped_count,
        TEST_SUITE_ID, 1U << 4, results);

    NXT_TEST_ASSERT(
        nxt_task_create(
            &worker_tcb, returning_worker, NULL,
            (uint8_t *)"LifecycleReturn", worker_stack,
            STACK_SIZE_WORDS, 1U) == NXT_TEST_API_OK,
        TEST_SUITE_ID, 1U << 5, results);
    (void)nxt_delay(5U);
    NXT_TEST_ASSERT(
        returning_worker_ran &&
            nxt_object_is_valid(&worker_tcb.obj_header, NXT_OBJECT_TASK) != NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 6, results);

    NXT_TEST_ASSERT(
        nxt_task_create(
            &worker_tcb, self_destroy_worker, NULL,
            (uint8_t *)"LifecycleSelfDestroy", worker_stack,
            STACK_SIZE_WORDS, 1U) == NXT_TEST_API_OK &&
            nxt_object_set_shared(&worker_tcb.obj_header) == NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 7, results);
    (void)nxt_delay(5U);
    NXT_TEST_ASSERT(
        self_destroy_worker_ran && !self_destroy_returned &&
            nxt_object_is_valid(&worker_tcb.obj_header, NXT_OBJECT_TASK) != NXT_KERNEL_OK,
        TEST_SUITE_ID, 1U << 8, results);

    NXT_TEST_FINISH(TEST_SUITE_ID, results);
    for (;;) {
        (void)nxt_delay(100U);
    }
}

int main(void)
{
    nxt_test_init();
    if (nxt_task_create(
            &worker_tcb, worker_task, NULL,
            (uint8_t *)"LifecycleWorker", worker_stack,
            STACK_SIZE_WORDS, 1U) != NXT_TEST_API_OK ||
        __nxt_internal_task_create(
            &controller_tcb, controller_task, NULL,
            (uint8_t *)"LifecycleCtrl", controller_stack,
            STACK_SIZE_WORDS, 3U, NXT_PRIV_USER,
            NXT_PERM_USER_TASK | NXT_PERM_TASK_CREATE) != NXT_TEST_API_OK ||
        nxt_object_set_shared(&worker_tcb.obj_header) != NXT_KERNEL_OK) {
        for (;;) {
        }
    }
    nxt_os_start();
    for (;;) {
    }
}
