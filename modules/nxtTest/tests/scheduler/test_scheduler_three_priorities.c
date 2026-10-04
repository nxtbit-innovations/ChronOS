/****************************************************************************
 * @file    test_scheduler_three_priorities.c
 * @brief   Verify selection across three distinct priority levels.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_scheduler.h"
#include "nxt_test_task.h"

#define SCHEDULER_THREE_LOW_PRIORITY    1U
#define SCHEDULER_THREE_MIDDLE_PRIORITY 2U
#define SCHEDULER_THREE_HIGH_PRIORITY   3U

static nxt_test_task_handle_t low_handle;
static nxt_test_task_handle_t middle_handle;
static nxt_test_task_handle_t high_handle;

static void task_entry(void *argument)
{
    nxt_test_task_handle_t *handle = (nxt_test_task_handle_t *)argument;
    nxt_test_task_finish(handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
}

static void run(void)
{
    nxt_kernel_status_t status;
    nxt_tcb_t *selected;

    status = nxt_test_task_create(&low_handle, task_entry, &low_handle,
                                  SCHEDULER_THREE_LOW_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&middle_handle, task_entry, &middle_handle,
                                  SCHEDULER_THREE_MIDDLE_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&high_handle, task_entry, &high_handle,
                                  SCHEDULER_THREE_HIGH_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    selected = nxt_scheduler_pick_highest_ready();
    NXT_TEST_ASSERT_NOT_NULL(selected);
    NXT_TEST_ASSERT(selected->priority == SCHEDULER_THREE_HIGH_PRIORITY);

    nxt_test_task_wait_all();
}

NXT_TEST_DEFINE(test_scheduler_three_priorities)
=
{
    .id       = NXT_TEST_SCHEDULER_THREE_PRIORITIES,
    .name     = "scheduler_three_priorities",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_three_priorities_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_three_priorities);
}
