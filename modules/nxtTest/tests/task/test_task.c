/******************************************************************************
 * @file    test_task.c
 * @author  NxtCore-SRT
 *
 * @brief   Task kernel tests.
 *
 * Tests:
 *  - Task creation and startup
 *  - Delay behavior for task scheduling
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_task.h"
#include "nxt_tcb.h"

#define TASK_TEST_STACK_SIZE         256

static nxt_tcb_t task_create_tcb;
static nxt_tcb_t task_delay_tcb;

static uint32_t task_create_stack[TASK_TEST_STACK_SIZE];
static uint32_t task_delay_stack[TASK_TEST_STACK_SIZE];

static volatile bool task_created;
static volatile uint32_t task_delay_count;

static void task_create_entry(void *arg)
{
    (void)arg;

    task_created = true;

    while (1)
    {
        nxt_delay(1000);
    }
}

static void task_delay_entry(void *arg)
{
    (void)arg;

    task_delay_count = 1;
    nxt_delay(20);
    task_delay_count = 2;

    while (1)
    {
        nxt_delay(1000);
    }
}

static void task_test_create(void)
{
    nxt_api_status_t status;

    task_created = false;

    status = nxt_task_create(
                &task_create_tcb,
                task_create_entry,
                NULL,
                (uint8_t*)"Task",
                task_create_stack,
                TASK_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (task_created == false)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(task_created == true);
}

static void task_test_delay(void)
{
    nxt_api_status_t status;

    task_delay_count = 0;

    status = nxt_task_create(
                &task_delay_tcb,
                task_delay_entry,
                NULL,
                (uint8_t*)"Task",
                task_delay_stack,
                TASK_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (task_delay_count < 2)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(task_delay_count == 2);
}

static void task_test_teardown(void)
{
}

static const nxt_test_t test_task_create =
{
    .id       = NXT_TEST_TASK_CREATE,
    .name     = "task_create",
    .setup    = NULL,
    .run      = task_test_create,
    .teardown = task_test_teardown
};

static const nxt_test_t test_task_delay =
{
    .id       = NXT_TEST_TASK_DELAY,
    .name     = "task_delay",
    .setup    = NULL,
    .run      = task_test_delay,
    .teardown = task_test_teardown
};

void nxt_test_task_register(void)
{
    nxt_test_register(&test_task_create);
    nxt_test_register(&test_task_delay);
}
