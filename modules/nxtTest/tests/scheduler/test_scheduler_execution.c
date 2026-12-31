/****************************************************************************
 * @file    test_scheduler_execution.c
 * @brief   Verify task entry execution and argument propagation.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_test_task.h"

#define SCHEDULER_EXECUTION_PRIORITY 1U

static nxt_test_task_handle_t task_handle;
static volatile uint32_t execution_count;
static volatile uintptr_t received_argument;

static void task_entry(void *argument)
{
    received_argument = (uintptr_t)argument;
    execution_count++;
    nxt_test_task_finish(&task_handle);
    nxt_test_task_idle();
}

static void setup(void)
{
    nxt_test_task_reset();
    execution_count = 0;
    received_argument = 0;
}

static void run(void)
{
    nxt_kernel_status_t status;
    const uintptr_t expected_argument = (uintptr_t)0x12345678U;

    status = nxt_test_task_create(&task_handle, task_entry,
                                  (void *)expected_argument,
                                  SCHEDULER_EXECUTION_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(execution_count == 1);
    NXT_TEST_ASSERT(received_argument == expected_argument);
}

NXT_TEST_DEFINE(test_scheduler_task_execution)
=
{
    .id       = NXT_TEST_SCHEDULER_TASK_EXECUTION,
    .name     = "scheduler_task_execution",
    .setup    = setup,
    .run      = run,
    .teardown = NULL
};

void nxt_test_scheduler_execution_register(void)
{
    NXT_REGISTER_TEST(test_scheduler_task_execution);
}
