/****************************************************************************
 * @file    test_scheduler_preemption.c
 * @brief   Verify that a higher-priority task preempts a lower-priority task.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_test_task.h"

#define SCHEDULER_PREEMPTION_LOW_PRIORITY  1U
#define SCHEDULER_PREEMPTION_HIGH_PRIORITY 2U

static nxt_test_task_handle_t low_handle;
static nxt_test_task_handle_t high_handle;
static volatile uint32_t low_count;
static volatile uint32_t high_count;

static void low_task(void *argument)
{
    (void)argument;
    low_count++;
    nxt_test_task_finish(&low_handle);
    nxt_test_task_idle();
}

static void high_task(void *argument)
{
    (void)argument;
    high_count++;
    nxt_test_task_finish(&high_handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
    low_count = 0;
    high_count = 0;
}

static void run(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&low_handle, low_task, NULL,
                                  SCHEDULER_PREEMPTION_LOW_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&high_handle, high_task, NULL,
                                  SCHEDULER_PREEMPTION_HIGH_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (high_count == 0)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(low_count == 0);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(high_count == 1);
    NXT_TEST_ASSERT(low_count == 1);
}

NXT_TEST_DEFINE(test_scheduler_preemption)
=
{
    .id       = NXT_TEST_SCHEDULER_PREEMPTION,
    .name     = "scheduler_preemption",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_preemption_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_preemption);
}
