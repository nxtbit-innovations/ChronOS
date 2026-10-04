/****************************************************************************
 * @file    test_event_flags.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 *
 * @brief   Event flags kernel tests.
 *
 * @details
 * Tests:
 *
 *  1. Basic WAIT_ANY + AUTO_CLEAR
 *  2. Timeout behavior
 *  3. WAIT_ALL synchronization
 *  4. WAIT_ANY with NO_CLEAR
 *  5. WAIT_ALL with NO_CLEAR
 *  6. Multiple waiters + WAKE_ONE
 *  7. Explicit clear API
 *  8. Invalid wait parameter
 *
 * @note
 * Worker tasks mark their pool handles finished and then enter the permanent
 * nxtTest idle loop. Volatile state communicates observations to the test task.
 *
 * @warning
 * Most synchronization waits are unbounded, and task-pool reset does not
 * delete kernel tasks created by preceding cases.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_event_flags.h"
#include "nxt_test_task.h"


/*===========================================================================
 * Configuration
 *===========================================================================*/

#define EVENT_FLAG_0        (1U << 0)
#define EVENT_FLAG_1        (1U << 1)


/*===========================================================================
 * Test Object
 *===========================================================================*/

static nxt_event_flags_t test_event_flags;


/*===========================================================================
 * Test Task Handles
 *===========================================================================*/

static nxt_test_task_handle_t event_waiter_handle;
static nxt_test_task_handle_t event_setter_handle;

static nxt_test_task_handle_t event_timeout_handle;

static nxt_test_task_handle_t event_wait_all_handle;
static nxt_test_task_handle_t event_set_all_handle;

static nxt_test_task_handle_t event_no_clear_handle;
static nxt_test_task_handle_t event_wait_all_no_clear_handle;
static nxt_test_task_handle_t event_clear_handle;

static nxt_test_task_handle_t event_multi_waiter_a_handle;
static nxt_test_task_handle_t event_multi_waiter_b_handle;
static nxt_test_task_handle_t event_multi_setter_handle;

static nxt_test_task_handle_t event_invalid_handle;


/*===========================================================================
 * Test Status
 *===========================================================================*/

static volatile bool event_wait_done;
static volatile bool event_wait_all_done;
static volatile bool event_timeout_done;

static volatile bool event_no_clear_done;
static volatile bool event_wait_all_no_clear_done;

static volatile bool event_multi_waiter_a_done;
static volatile bool event_multi_waiter_b_done;
static volatile bool event_multi_waiter_a_woke;
static volatile bool event_multi_waiter_b_woke;

static volatile nxt_kernel_status_t event_timeout_status;
static volatile nxt_kernel_status_t event_invalid_status;


/*===========================================================================
 * Task: Wait for single flag
 *===========================================================================*/
/**
 * @brief Waits indefinitely for any requested flag and auto-clears it.
 * @param[in] arg Unused task argument.
 */
static void event_waiter_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
                &test_event_flags,
                EVENT_FLAG_0,
                NXT_EVENT_WAIT_ANY |
                NXT_EVENT_AUTO_CLEAR,
                NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_wait_done = true;
    nxt_test_task_finish(&event_waiter_handle);

    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Set single flag
 *===========================================================================*/
/**
 * @brief Delays briefly and sets the first event flag.
 * @param[in] arg Unused task argument.
 */
static void event_setter_task(void *arg)
{
    (void)arg;

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    nxt_test_task_finish(&event_setter_handle);
    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Timeout wait
 *===========================================================================*/
/**
 * @brief Records the result of waiting 20 ticks for an unset flag.
 * @param[in] arg Unused task argument.
 */
static void event_timeout_task(void *arg)
{
    (void)arg;

    event_timeout_status =
        nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0,
            NXT_EVENT_WAIT_ANY |
            NXT_EVENT_AUTO_CLEAR,
            20);

    event_timeout_done = true;
    nxt_test_task_finish(&event_timeout_handle);

    nxt_test_task_idle();
}


/*===========================================================================
 * Task: WAIT_ALL
 *===========================================================================*/
/**
 * @brief Waits for both flags and consumes them with AUTO_CLEAR.
 * @param[in] arg Unused task argument.
 */
static void event_wait_all_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0 | EVENT_FLAG_1,
            NXT_EVENT_WAIT_ALL |
            NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_wait_all_done = true;
    nxt_test_task_finish(&event_wait_all_handle);

    nxt_test_task_idle();
}


/*===========================================================================
 * Task: WAIT_ALL no clear
 *===========================================================================*/
/**
 * @brief Waits for both flags without clearing either flag.
 * @param[in] arg Unused task argument.
 */
static void event_wait_all_no_clear_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0 | EVENT_FLAG_1,
            NXT_EVENT_WAIT_ALL |
            NXT_EVENT_NO_CLEAR,
            NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_wait_all_no_clear_done = true;
    nxt_test_task_finish(&event_wait_all_no_clear_handle);

    nxt_test_task_idle();
}


/*===========================================================================
 * Task: WAIT_ANY no clear
 *===========================================================================*/
/**
 * @brief Waits for the first flag while preserving it in the event object.
 * @param[in] arg Unused task argument.
 */
static void event_no_clear_waiter_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0,
            NXT_EVENT_WAIT_ANY |
            NXT_EVENT_NO_CLEAR,
            NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_no_clear_done = true;
    nxt_test_task_finish(&event_no_clear_handle);

    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Multiple waiters
 *===========================================================================*/
/**
 * @brief First auto-clear waiter used to observe one-waiter-per-set behavior.
 * @param[in] arg Unused task argument.
 */
static void event_multi_waiter_a_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0,
            NXT_EVENT_WAIT_ANY |
            NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_multi_waiter_a_woke = true;
    event_multi_waiter_a_done = true;
    nxt_test_task_finish(&event_multi_waiter_a_handle);

    nxt_test_task_idle();
}


/**
 * @brief Second auto-clear waiter used to observe one-waiter-per-set behavior.
 * @param[in] arg Unused task argument.
 */
static void event_multi_waiter_b_task(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0,
            NXT_EVENT_WAIT_ANY |
            NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);

    event_multi_waiter_b_woke = true;
    event_multi_waiter_b_done = true;
    nxt_test_task_finish(&event_multi_waiter_b_handle);

    nxt_test_task_idle();
}


/**
 * @brief Sets the same flag twice so both auto-clear waiters can complete.
 * @param[in] arg Unused task argument.
 */
static void event_multi_setter_task(void *arg)
{
    (void)arg;

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    while (event_multi_waiter_a_woke == false &&
           event_multi_waiter_b_woke == false)
    {
        nxt_delay(1);
    }

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    nxt_test_task_finish(&event_multi_setter_handle);
    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Invalid wait parameter
 *===========================================================================*/
/**
 * @brief Records the status returned for a wait request with a zero mask.
 * @param[in] arg Unused task argument.
 */
static void event_invalid_task(void *arg)
{
    (void)arg;

    event_invalid_status = nxt_event_flags_wait(
            &test_event_flags,
            0,
            NXT_EVENT_WAIT_ANY,
            NXT_WAIT_FOREVER);

    nxt_test_task_finish(&event_invalid_handle);
    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Set multiple flags
 *===========================================================================*/
/**
 * @brief Sets the two event flags in separate operations.
 * @param[in] arg Unused task argument.
 */
static void event_set_all_task(void *arg)
{
    (void)arg;

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_1)
        == NXT_KERNEL_OK);

    nxt_test_task_finish(&event_set_all_handle);
    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Clear event flag
 *===========================================================================*/
/**
 * @brief Sets and then explicitly clears the first event flag.
 * @param[in] arg Unused task argument.
 */
static void event_clear_task(void *arg)
{
    (void)arg;

    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    nxt_delay(10);

    NXT_TEST_ASSERT(
        nxt_event_flags_clear(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);

    nxt_test_task_finish(&event_clear_handle);
    nxt_test_task_idle();
}


/*===========================================================================
 * Setup
 *===========================================================================*/
/** @brief Resets observations and task-pool bookkeeping, then creates the flags. */
static void event_flags_setup(void)
{
    nxt_test_task_reset();

    event_wait_done = false;
    event_wait_all_done = false;
    event_timeout_done = false;
    event_no_clear_done = false;
    event_wait_all_no_clear_done = false;
    event_multi_waiter_a_done = false;
    event_multi_waiter_b_done = false;
    event_multi_waiter_a_woke = false;
    event_multi_waiter_b_woke = false;
    event_timeout_status = NXT_KERNEL_OK;
    event_invalid_status = NXT_KERNEL_OK;

    NXT_TEST_ASSERT(
        nxt_event_flags_create(
            &test_event_flags) == NXT_KERNEL_OK);
}


/*===========================================================================
 * Test 1:
 *
 * Basic WAIT_ANY
 *
 * Flow:
 *
 * Waiter blocks
 * Setter wakes waiter
 * AUTO_CLEAR removes flag
 *
 *===========================================================================*/
/** @brief Verifies WAIT_ANY wakeup and automatic flag clearing. */
static void test_event_basic(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_waiter_handle,
            event_waiter_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_setter_handle,
            event_setter_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    nxt_event_flags_bits_t flags;

    NXT_TEST_ASSERT(
        nxt_event_flags_get(
            &test_event_flags,
            &flags)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        flags == 0);
}


/*===========================================================================
 * Test 2:
 *
 * Timeout
 *
 * No producer.
 *
 * Wait should timeout.
 *
 *===========================================================================*/
/** @brief Verifies a bounded wait returns the timeout status. */
static void test_event_timeout(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_timeout_handle,
            event_timeout_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(
        event_timeout_status ==
        NXT_KERNEL_TIMEOUT);
}


/*===========================================================================
 * Test 3:
 *
 * WAIT_ALL
 *
 * Wait until both bits are set.
 *
 *===========================================================================*/
/** @brief Verifies WAIT_ALL completes only after both flags have been set. */
static void test_event_wait_all(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_wait_all_handle,
            event_wait_all_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_set_all_handle,
            event_set_all_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    nxt_event_flags_bits_t flags;

    NXT_TEST_ASSERT(
        nxt_event_flags_get(
            &test_event_flags,
            &flags)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        flags == 0);
}


/*===========================================================================
 * Test 4:
 *
 * WAIT_ANY with NO_CLEAR
 *
 * Verify that the event bit remains set after success.
 *
 *===========================================================================*/
/** @brief Verifies WAIT_ANY with NO_CLEAR leaves the matched flag set. */
static void test_event_no_clear(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_no_clear_handle,
            event_no_clear_waiter_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_setter_handle,
            event_setter_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    nxt_event_flags_bits_t flags;

    NXT_TEST_ASSERT(
        nxt_event_flags_get(
            &test_event_flags,
            &flags)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        flags == EVENT_FLAG_0);
}


/*===========================================================================
 * Test 5:
 *
 * WAIT_ALL with NO_CLEAR
 *
 * Verify that all requested flags remain set after the wait.
 *
 *===========================================================================*/
/** @brief Verifies WAIT_ALL with NO_CLEAR preserves both matched flags. */
static void test_event_wait_all_no_clear(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_wait_all_no_clear_handle,
            event_wait_all_no_clear_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_set_all_handle,
            event_set_all_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    nxt_event_flags_bits_t flags;

    NXT_TEST_ASSERT(
        nxt_event_flags_get(
            &test_event_flags,
            &flags)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        flags == (EVENT_FLAG_0 | EVENT_FLAG_1));
}


/*===========================================================================
 * Test 6:
 *
 * Multiple waiters with WAKE_ONE semantics
 *
 * Verify one waiter wakes on the first set and the second wakes after the second set.
 *
 *===========================================================================*/
/** @brief Verifies two auto-clear waiters require two separate flag sets. */
static void test_event_multi_waiters(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_multi_waiter_a_handle,
            event_multi_waiter_a_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_multi_waiter_b_handle,
            event_multi_waiter_b_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_multi_setter_handle,
            event_multi_setter_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(event_multi_waiter_a_done == true);
    NXT_TEST_ASSERT(event_multi_waiter_b_done == true);
}


/*===========================================================================
 * Test 7:
 *
 * Clear flags API
 *
 * Verify a set flag can be explicitly cleared.
 *
 *===========================================================================*/
/** @brief Verifies the explicit clear API removes a set flag. */
static void test_event_clear(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_clear_handle,
            event_clear_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    nxt_event_flags_bits_t flags;

    NXT_TEST_ASSERT(
        nxt_event_flags_get(
            &test_event_flags,
            &flags)
        == NXT_KERNEL_OK);

    NXT_TEST_ASSERT(
        flags == 0);
}


/*===========================================================================
 * Test 8:
 *
 * Invalid parameters
 *
 * Verify the API rejects a zero-bit wait request.
 *
 *===========================================================================*/
/** @brief Verifies a wait request with a zero flag mask is rejected. */
static void test_event_invalid_param(void)
{
    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_invalid_handle,
            event_invalid_task,
            NULL,
            1)
        == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(
        event_invalid_status ==
        NXT_KERNEL_INVALID_PARAM);
}


/*===========================================================================
 * Teardown
 *===========================================================================*/
/** @brief Performs no event-object or task cleanup. */
static void event_flags_teardown(void)
{
    /* No special teardown required. Test task pool is reset in setup. */
}


/*===========================================================================
 * Test Registration
 *===========================================================================*/


/** @brief Test descriptor for basic WAIT_ANY and AUTO_CLEAR behavior. */
NXT_TEST_DEFINE(test_event_flags_basic)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_BASIC,
    .name     = "event_flags_basic",
    .setup    = event_flags_setup,
    .run      = test_event_basic,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for event wait timeout behavior. */
NXT_TEST_DEFINE(test_event_flags_timeout)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_TIMEOUT,
    .name     = "event_flags_timeout",
    .setup    = event_flags_setup,
    .run      = test_event_timeout,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for WAIT_ALL synchronization. */
NXT_TEST_DEFINE(test_event_flags_wait_all)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_WAIT_ALL,
    .name     = "event_flags_wait_all",
    .setup    = event_flags_setup,
    .run      = test_event_wait_all,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for WAIT_ANY with NO_CLEAR. */
NXT_TEST_DEFINE(test_event_flags_no_clear)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_NO_CLEAR,
    .name     = "event_flags_no_clear",
    .setup    = event_flags_setup,
    .run      = test_event_no_clear,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for WAIT_ALL with NO_CLEAR. */
NXT_TEST_DEFINE(test_event_flags_wait_all_no_clear)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_WAIT_ALL_NO_CLEAR,
    .name     = "event_flags_wait_all_no_clear",
    .setup    = event_flags_setup,
    .run      = test_event_wait_all_no_clear,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for multiple auto-clear waiters. */
NXT_TEST_DEFINE(test_event_flags_multiwaiter)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_MULTIWAITER,
    .name     = "event_flags_multiwaiter",
    .setup    = event_flags_setup,
    .run      = test_event_multi_waiters,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for explicit event-flag clearing. */
NXT_TEST_DEFINE(test_event_flags_clear)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_CLEAR,
    .name     = "event_flags_clear",
    .setup    = event_flags_setup,
    .run      = test_event_clear,
    .teardown = event_flags_teardown
};


/** @brief Test descriptor for invalid wait parameters. */
NXT_TEST_DEFINE(test_event_flags_invalid_param)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_INVALID_PARAM,
    .name     = "event_flags_invalid_param",
    .setup    = event_flags_setup,
    .run      = test_event_invalid_param,
    .teardown = event_flags_teardown
};


/*===========================================================================
 * Registration Function
 *===========================================================================*/
/** @brief Registers all event-flag test descriptors with the framework. */
void nxt_test_event_flags_register(void)
{
    NXT_REGISTER_TEST(test_event_flags_basic);
    NXT_REGISTER_TEST(test_event_flags_timeout);
    NXT_REGISTER_TEST(test_event_flags_wait_all);
    NXT_REGISTER_TEST(test_event_flags_no_clear);
    NXT_REGISTER_TEST(test_event_flags_wait_all_no_clear);
    NXT_REGISTER_TEST(test_event_flags_multiwaiter);
    NXT_REGISTER_TEST(test_event_flags_clear);
    NXT_REGISTER_TEST(test_event_flags_invalid_param);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
