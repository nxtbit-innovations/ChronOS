/******************************************************************************
 * @file    test_scheduler.c
 * @author  NxtCore-SRT
 *
 * @brief   Scheduler kernel tests.
 *
 * Tests:
 *  - Ready queue priority selection
 *  - Delay-based scheduler wakeup
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#define SCHEDULER_TEST_STACK_SIZE    256

static nxt_tcb_t scheduler_task_high;
static nxt_tcb_t scheduler_task_low;

static uint32_t scheduler_stack_high[SCHEDULER_TEST_STACK_SIZE];
static uint32_t scheduler_stack_low[SCHEDULER_TEST_STACK_SIZE];

static volatile uint32_t scheduler_high_count;
static volatile uint32_t scheduler_low_count;

static void scheduler_task_high_entry(void *arg)
{
    (void)arg;

    scheduler_high_count++;
    nxt_delay(1000);

    while (1)
    {
        nxt_delay(1000);
    }
}

static void scheduler_task_low_entry(void *arg)
{
    (void)arg;

    scheduler_low_count++;
    nxt_delay(1000);

    while (1)
    {
        nxt_delay(1000);
    }
}

static void scheduler_test_setup(void)
{
    scheduler_high_count = 0;
    scheduler_low_count = 0;
}

static void scheduler_test_basic(void)
{
    nxt_api_status_t status;
    nxt_tcb_t *selected;

    status = nxt_task_create(
                &scheduler_task_low,
                scheduler_task_low_entry,
                NULL,
                scheduler_stack_low,
                SCHEDULER_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_task_create(
                &scheduler_task_high,
                scheduler_task_high_entry,
                NULL,
                scheduler_stack_high,
                SCHEDULER_TEST_STACK_SIZE,
                2);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    selected = nxt_scheduler_pick_highest_ready();
    NXT_TEST_ASSERT_NOT_NULL(selected);
    NXT_TEST_ASSERT(selected->priority == 2);

    nxt_scheduler_delay_current_task(
            nxt_kernel_get_tick() + 1);

    while (scheduler_high_count == 0)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(scheduler_high_count > 0);
}

static void scheduler_test_teardown(void)
{
}

static const nxt_test_t test_scheduler_basic =
{
    .id       = NXT_TEST_SCHEDULER_BASIC,
    .name     = "scheduler_basic",
    .setup    = scheduler_test_setup,
    .run      = scheduler_test_basic,
    .teardown = scheduler_test_teardown
};

void nxt_test_scheduler_register(void)
{
    nxt_test_register(&test_scheduler_basic);
}
