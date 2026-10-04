/****************************************************************************
 * @file    test_scheduler_delay.c
 * @brief   Verify delayed task wakeup and continued execution.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_test_task.h"

#define SCHEDULER_DELAY_PRIORITY 1U
#define SCHEDULER_DELAY_MS       20U

static nxt_test_task_handle_t task_handle;
static volatile uint32_t before_delay_count;
static volatile uint32_t after_delay_count;

static void delay_task(void *argument)
{
    (void)argument;

    before_delay_count++;
    nxt_delay(SCHEDULER_DELAY_MS);
    after_delay_count++;
    nxt_test_task_finish(&task_handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
    before_delay_count = 0;
    after_delay_count = 0;
}

static void run(void)
{
    nxt_kernel_status_t status;
    nxt_tcb_t *task_tcb;

    status = nxt_test_task_create(&task_handle, delay_task, NULL,
                                  SCHEDULER_DELAY_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    task_tcb = nxt_test_task_get_tcb(&task_handle);
    NXT_TEST_ASSERT_NOT_NULL(task_tcb);

    while (before_delay_count == 0)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(task_tcb->state == NXT_TASK_DELAYED ||
                    after_delay_count != 0);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(before_delay_count == 1);
    NXT_TEST_ASSERT(after_delay_count == 1);
}

NXT_TEST_DEFINE(test_scheduler_delay_wakeup)
=
{
    .id       = NXT_TEST_SCHEDULER_DELAY_WAKEUP,
    .name     = "scheduler_delay_wakeup",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_delay_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_delay_wakeup);
}
