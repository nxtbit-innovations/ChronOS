/****************************************************************************
 * @file    test_scheduler_suspend_resume.c
 * @brief   Verify suspended tasks do not run until resumed.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_test_task.h"

#define SCHEDULER_SUSPEND_PRIORITY 1U

static nxt_test_task_handle_t task_handle;
static volatile uint32_t execution_count;

static void task_entry(void *argument)
{
    (void)argument;
    execution_count++;
    nxt_test_task_finish(&task_handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
    execution_count = 0;
}

static void run(void)
{
    nxt_kernel_status_t status;
    nxt_tcb_t *task_tcb;

    status = nxt_test_task_create(&task_handle, task_entry, NULL,
                                  SCHEDULER_SUSPEND_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    task_tcb = nxt_test_task_get_tcb(&task_handle);
    NXT_TEST_ASSERT_NOT_NULL(task_tcb);

    status = nxt_task_suspend(task_tcb);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(task_tcb->state == NXT_TASK_SUSPENDED);

    nxt_delay(10);
    NXT_TEST_ASSERT(execution_count == 0);

    status = nxt_task_resume(task_tcb);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(task_tcb->state == NXT_TASK_RUNNING ||
                    execution_count == 1);
    NXT_TEST_ASSERT(execution_count == 1);
}

NXT_TEST_DEFINE(test_scheduler_suspend_resume)
=
{
    .id       = NXT_TEST_SCHEDULER_SUSPEND_RESUME,
    .name     = "scheduler_suspend_resume",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_suspend_resume_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_suspend_resume);
}
