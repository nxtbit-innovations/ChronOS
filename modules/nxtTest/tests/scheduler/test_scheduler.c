/****************************************************************************
 * @file    test_scheduler.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 *
 * @brief   Scheduler kernel tests.
 *
 * @details
 * Exercises highest-ready selection, higher-priority execution, equal-priority
 * progress, delayed wakeup, and task suspension and resumption.
 *
 * @note
 * Worker tasks use the nxtTest task pool and mark themselves finished before
 * entering the pool's permanent idle loop.
 *
 * @warning
 * Polling and nxt_test_task_wait_all() have no timeout. The pool reset used by
 * setup clears bookkeeping but does not delete previously created kernel tasks.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"
#include "nxt_task.h"
#include "nxt_test_task.h"

#define SCHEDULER_TEST_TASK_PRIORITY_HIGH   2
#define SCHEDULER_TEST_TASK_PRIORITY_LOW    1
#define SCHEDULER_TEST_ROUND_ROBIN_ITER     6
#define SCHEDULER_TEST_DELAY_MS             20

static nxt_test_task_handle_t scheduler_high_handle;
static nxt_test_task_handle_t scheduler_low_handle;
static nxt_test_task_handle_t scheduler_rr_handle_a;
static nxt_test_task_handle_t scheduler_rr_handle_b;
static nxt_test_task_handle_t scheduler_delay_handle;
static nxt_test_task_handle_t scheduler_suspend_handle;

static volatile uint32_t scheduler_high_count;
static volatile uint32_t scheduler_low_count;
static volatile uint32_t scheduler_rr_count_a;
static volatile uint32_t scheduler_rr_count_b;
static volatile uint32_t scheduler_delay_count;
static volatile uint32_t scheduler_suspend_count;

/**
 * @brief Records execution of the lower-priority worker and marks it finished.
 * @param[in] arg Unused task argument.
 */
static void scheduler_priority_low_task(void *arg)
{
    (void)arg;

    scheduler_low_count++;
    nxt_test_task_finish(&scheduler_low_handle);
    nxt_delay(1000);
    nxt_test_task_idle();
}

/**
 * @brief Records execution of the higher-priority worker and marks it finished.
 * @param[in] arg Unused task argument.
 */
static void scheduler_priority_high_task(void *arg)
{
    (void)arg;

    scheduler_high_count++;
    nxt_test_task_finish(&scheduler_high_handle);
    nxt_delay(1000);
    nxt_test_task_idle();
}

/**
 * @brief Performs the first equal-priority progress loop.
 * @param[in] arg Unused task argument.
 */
static void scheduler_rr_task_a(void *arg)
{
    (void)arg;

    for (uint32_t i = 0; i < SCHEDULER_TEST_ROUND_ROBIN_ITER; i++)
    {
        scheduler_rr_count_a++;
        nxt_delay(1);
    }

    nxt_test_task_finish(&scheduler_rr_handle_a);
    nxt_test_task_idle();
}

/**
 * @brief Performs the second equal-priority progress loop.
 * @param[in] arg Unused task argument.
 */
static void scheduler_rr_task_b(void *arg)
{
    (void)arg;

    for (uint32_t i = 0; i < SCHEDULER_TEST_ROUND_ROBIN_ITER; i++)
    {
        scheduler_rr_count_b++;
        nxt_delay(1);
    }

    nxt_test_task_finish(&scheduler_rr_handle_b);
    nxt_test_task_idle();
}

/**
 * @brief Delays before recording wakeup and marking the worker finished.
 * @param[in] arg Unused task argument.
 */
static void scheduler_delay_task(void *arg)
{
    (void)arg;

    nxt_delay(SCHEDULER_TEST_DELAY_MS);
    scheduler_delay_count++;
    nxt_test_task_finish(&scheduler_delay_handle);
    nxt_test_task_idle();
}

/**
 * @brief Records execution after the test permits this worker to run.
 * @param[in] arg Unused task argument.
 */
static void scheduler_suspend_task(void *arg)
{
    (void)arg;

    scheduler_suspend_count++;
    nxt_test_task_finish(&scheduler_suspend_handle);
    nxt_test_task_idle();
}

/** @brief Resets task-pool bookkeeping and all scheduler observation counters. */
static void scheduler_test_setup(void)
{
    nxt_test_task_reset();

    scheduler_high_count = 0;
    scheduler_low_count = 0;
    scheduler_rr_count_a = 0;
    scheduler_rr_count_b = 0;
    scheduler_delay_count = 0;
    scheduler_suspend_count = 0;
}

/** @brief Verifies highest-ready selection favors the higher priority value. */
static void scheduler_test_basic(void)
{
    nxt_kernel_status_t status;
    nxt_tcb_t *selected;

    status = nxt_test_task_create(
                &scheduler_low_handle,
                scheduler_priority_low_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(
                &scheduler_high_handle,
                scheduler_priority_high_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_HIGH);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    selected = nxt_scheduler_pick_highest_ready();
    NXT_TEST_ASSERT_NOT_NULL(selected);
    NXT_TEST_ASSERT(selected->priority == SCHEDULER_TEST_TASK_PRIORITY_HIGH);
}

/** @brief Verifies the high-priority worker runs before the low-priority worker. */
static void scheduler_test_preemption(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(
                &scheduler_low_handle,
                scheduler_priority_low_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(
                &scheduler_high_handle,
                scheduler_priority_high_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_HIGH);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (scheduler_high_count == 0)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(scheduler_low_count == 0);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(scheduler_high_count == 1);
    NXT_TEST_ASSERT(scheduler_low_count == 1);
}

/** @brief Verifies two equal-priority workers both progress with limited skew. */
static void scheduler_test_priority_round_robin(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(
                &scheduler_rr_handle_a,
                scheduler_rr_task_a,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(
                &scheduler_rr_handle_b,
                scheduler_rr_task_b,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while ((scheduler_rr_count_a + scheduler_rr_count_b) <
           (SCHEDULER_TEST_ROUND_ROBIN_ITER * 2))
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(scheduler_rr_count_a > 0);
    NXT_TEST_ASSERT(scheduler_rr_count_b > 0);

    uint32_t diff = (scheduler_rr_count_a > scheduler_rr_count_b)
                    ? (scheduler_rr_count_a - scheduler_rr_count_b)
                    : (scheduler_rr_count_b - scheduler_rr_count_a);

    NXT_TEST_ASSERT(diff <= 2);

    nxt_test_task_wait_all();
}

/** @brief Verifies a delayed worker wakes and completes. */
static void scheduler_test_delay_wakeup(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(
                &scheduler_delay_handle,
                scheduler_delay_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(scheduler_delay_count == 1);
}

/** @brief Verifies a suspended task does not run until it is resumed. */
static void scheduler_test_suspend_resume(void)
{
    nxt_kernel_status_t status;
    nxt_tcb_t *task_tcb;

    status = nxt_test_task_create(
                &scheduler_suspend_handle,
                scheduler_suspend_task,
                NULL,
                SCHEDULER_TEST_TASK_PRIORITY_LOW);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    task_tcb = nxt_test_task_get_tcb(&scheduler_suspend_handle);
    NXT_TEST_ASSERT_NOT_NULL(task_tcb);

    status = nxt_task_suspend(task_tcb);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_delay(10);
    NXT_TEST_ASSERT(scheduler_suspend_count == 0);

    status = nxt_task_resume(task_tcb);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(scheduler_suspend_count == 1);
}

/** @brief Performs no task cleanup. */
static void scheduler_test_teardown(void)
{
}

/** @brief Test descriptor for highest-ready selection. */
NXT_TEST_DEFINE(test_scheduler_basic)
=
{
    .id       = NXT_TEST_SCHEDULER_BASIC,
    .name     = "scheduler_basic",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_basic,
    .teardown = scheduler_test_teardown
};

/** @brief Test descriptor for higher-priority execution ordering. */
NXT_TEST_DEFINE(test_scheduler_preemption)
=
{
    .id       = NXT_TEST_SCHEDULER_PREEMPTION,
    .name     = "scheduler_preemption",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_preemption,
    .teardown = scheduler_test_teardown
};

/** @brief Test descriptor for equal-priority progress. */
NXT_TEST_DEFINE(test_scheduler_priority_rr)
=
{
    .id       = NXT_TEST_SCHEDULER_PRIORITY_RR,
    .name     = "scheduler_priority_rr",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_priority_round_robin,
    .teardown = scheduler_test_teardown
};

/** @brief Test descriptor for delayed wakeup. */
NXT_TEST_DEFINE(test_scheduler_delay_wakeup)
=
{
    .id       = NXT_TEST_SCHEDULER_DELAY_WAKEUP,
    .name     = "scheduler_delay_wakeup",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_delay_wakeup,
    .teardown = scheduler_test_teardown
};

/** @brief Test descriptor for suspend/resume behavior. */
NXT_TEST_DEFINE(test_scheduler_suspend_resume)
=
{
    .id       = NXT_TEST_SCHEDULER_SUSPEND_RESUME,
    .name     = "scheduler_suspend_resume",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_suspend_resume,
    .teardown = scheduler_test_teardown
};

/** @brief Registers all scheduler test descriptors with the test framework. */
void nxt_test_scheduler_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_basic);
    NXT_REGISTER_TEST(test_scheduler_preemption);
    NXT_REGISTER_TEST(test_scheduler_priority_rr);
    NXT_REGISTER_TEST(test_scheduler_delay_wakeup);
    NXT_REGISTER_TEST(test_scheduler_suspend_resume);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
