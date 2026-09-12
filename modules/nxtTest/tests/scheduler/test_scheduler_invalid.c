/****************************************************************************
 * @file    test_scheduler_invalid.c
 * @brief   Verify invalid task creation parameters are rejected.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_test_task.h"

#define SCHEDULER_INVALID_PRIORITY 1U

static void task_entry(void *argument)
{
    (void)argument;
}

static void setup(void)
{
    nxt_test_task_reset();
}

static void run(void)
{
    nxt_kernel_status_t status;
    nxt_test_task_handle_t handle;

    status = nxt_test_task_create(NULL, task_entry, NULL,
                                  SCHEDULER_INVALID_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_NULL_PTR);

    status = nxt_test_task_create(&handle, NULL, NULL,
                                  SCHEDULER_INVALID_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_INVALID_PARAM);
}

NXT_TEST_DEFINE(test_scheduler_invalid_task_create)
=
{
    .id       = NXT_TEST_SCHEDULER_INVALID_TASK_CREATE,
    .name     = "scheduler_invalid_task_create",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_invalid_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_invalid_task_create);
}
