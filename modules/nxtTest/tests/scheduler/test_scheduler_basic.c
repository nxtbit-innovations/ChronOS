/****************************************************************************
 * @file    test_scheduler_basic.c
 * @brief   Verify highest-priority selection with two ready tasks.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_scheduler.h"
#include "nxt_test_task.h"

#define SCHEDULER_BASIC_LOW_PRIORITY  1U
#define SCHEDULER_BASIC_HIGH_PRIORITY 2U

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
    nxt_tcb_t *selected;

    status = nxt_test_task_create(&low_handle, low_task, NULL,
                                  SCHEDULER_BASIC_LOW_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&high_handle, high_task, NULL,
                                  SCHEDULER_BASIC_HIGH_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    selected = nxt_scheduler_pick_highest_ready();
    NXT_TEST_ASSERT_NOT_NULL(selected);
    NXT_TEST_ASSERT(selected->priority == SCHEDULER_BASIC_HIGH_PRIORITY);

    nxt_test_task_wait_all();
    NXT_TEST_ASSERT(low_count == 1);
    NXT_TEST_ASSERT(high_count == 1);
}

NXT_TEST_DEFINE(test_scheduler_basic)
=
{
    .id       = NXT_TEST_SCHEDULER_BASIC,
    .name     = "scheduler_basic",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_basic_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_basic);
}

extern void nxt_test_scheduler_preemption_register(void);
extern void nxt_test_scheduler_round_robin_register(void);
extern void nxt_test_scheduler_delay_register(void);
extern void nxt_test_scheduler_suspend_resume_register(void);
extern void nxt_test_scheduler_three_priorities_register(void);
extern void nxt_test_scheduler_execution_register(void);
extern void nxt_test_scheduler_invalid_register(void);

void nxt_test_scheduler_register(void)
{
    nxt_test_scheduler_basic_register();
    nxt_test_scheduler_preemption_register();
    nxt_test_scheduler_round_robin_register();
    nxt_test_scheduler_delay_register();
    nxt_test_scheduler_suspend_resume_register();
    nxt_test_scheduler_three_priorities_register();
    nxt_test_scheduler_execution_register();
    nxt_test_scheduler_invalid_register();
}
