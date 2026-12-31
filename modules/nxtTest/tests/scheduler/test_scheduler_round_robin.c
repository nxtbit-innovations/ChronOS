/****************************************************************************
 * @file    test_scheduler_round_robin.c
 * @brief   Verify fair rotation of equal-priority tasks using yield.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_test_task.h"

#define SCHEDULER_RR_PRIORITY 1U
#define SCHEDULER_RR_ITERATIONS 6U

static nxt_test_task_handle_t task_a_handle;
static nxt_test_task_handle_t task_b_handle;
static volatile uint32_t task_a_count;
static volatile uint32_t task_b_count;

static void task_a(void *argument)
{
    (void)argument;

    for (uint32_t index = 0; index < SCHEDULER_RR_ITERATIONS; index++)
    {
        task_a_count++;
        nxt_yield();
    }

    nxt_test_task_finish(&task_a_handle);
    nxt_test_task_idle();
}

static void task_b(void *argument)
{
    (void)argument;

    for (uint32_t index = 0; index < SCHEDULER_RR_ITERATIONS; index++)
    {
        task_b_count++;
        nxt_yield();
    }

    nxt_test_task_finish(&task_b_handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
    task_a_count = 0;
    task_b_count = 0;
}

static void run(void)
{
    nxt_kernel_status_t status;
    uint32_t difference;

    status = nxt_test_task_create(&task_a_handle, task_a, NULL,
                                  SCHEDULER_RR_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&task_b_handle, task_b, NULL,
                                  SCHEDULER_RR_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(task_a_count == SCHEDULER_RR_ITERATIONS);
    NXT_TEST_ASSERT(task_b_count == SCHEDULER_RR_ITERATIONS);

    difference = (task_a_count > task_b_count)
               ? (task_a_count - task_b_count)
               : (task_b_count - task_a_count);
    NXT_TEST_ASSERT(difference == 0);
}

NXT_TEST_DEFINE(test_scheduler_priority_rr)
=
{
    .id       = NXT_TEST_SCHEDULER_PRIORITY_RR,
    .name     = "scheduler_priority_rr",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_round_robin_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_priority_rr);
}
