/******************************************************************************
 * @file    test_task.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 *
 * @brief   Task kernel tests.
 *
 * @details
 * Verifies that a created task is scheduled and that a delayed task resumes
 * after its delay interval. Each worker remains alive in a long-delay loop
 * after recording its result because this suite does not delete tasks.
 *
 * @note
 * The polling loops yield with nxt_delay() but have no failure timeout.
 *
 * @warning
 * Teardown does not stop the worker tasks or release their static resources.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_task.h"
#include "nxt_tcb.h"

/** @brief Stack size, in uint32_t elements, assigned to each test task. */
#define TASK_TEST_STACK_SIZE         256

static nxt_tcb_t task_create_tcb;
static nxt_tcb_t task_delay_tcb;

static uint32_t task_create_stack[TASK_TEST_STACK_SIZE];
static uint32_t task_delay_stack[TASK_TEST_STACK_SIZE];

static volatile bool task_created;
static volatile uint32_t task_delay_count;

/**
 * @brief Marks successful startup and then keeps the created task dormant.
 * @param[in] arg Unused task argument.
 */
static void task_create_entry(void *arg)
{
    (void)arg;

    task_created = true;

    while (1)
    {
        nxt_delay(1000);
    }
}

/**
 * @brief Records execution before and after a 20-tick task delay.
 * @param[in] arg Unused task argument.
 */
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

/** @brief Verifies that a successfully created task is scheduled to run. */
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

/** @brief Verifies that a delayed task wakes and continues execution. */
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

/** @brief Performs no cleanup; created tasks remain in their idle loops. */
static void task_test_teardown(void)
{
}

/** @brief Test descriptor for task creation and initial scheduling. */
static const nxt_test_t test_task_create =
{
    .id       = NXT_TEST_TASK_CREATE,
    .name     = "task_create",
    .setup    = NULL,
    .run      = task_test_create,
    .teardown = task_test_teardown
};

/** @brief Test descriptor for delay and wakeup behavior. */
static const nxt_test_t test_task_delay =
{
    .id       = NXT_TEST_TASK_DELAY,
    .name     = "task_delay",
    .setup    = NULL,
    .run      = task_test_delay,
    .teardown = task_test_teardown
};

/** @brief Registers all task test descriptors with the test framework. */
void nxt_test_task_register(void)
{
    nxt_test_register(&test_task_create);
    nxt_test_register(&test_task_delay);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
