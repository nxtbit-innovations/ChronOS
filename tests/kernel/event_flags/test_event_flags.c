/******************************************************************************
 * @file    test_event_flags.c
 * @author  NxtCore-SRT
 *
 * @brief   Event flags kernel tests.
 *
 * Tests:
 *
 *  1. Basic WAIT_ANY + AUTO_CLEAR
 *  2. Timeout behavior
 *  3. WAIT_ALL synchronization
 *
 ******************************************************************************/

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


/*===========================================================================
 * Test Status
 *===========================================================================*/

static volatile bool event_wait_done;
static volatile bool event_wait_all_done;

static volatile bool event_timeout_done;

static volatile nxt_kernel_status_t event_timeout_status;



/*===========================================================================
 * Task: Wait for single flag
 *===========================================================================*/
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


    nxt_test_task_idle();
}



/*===========================================================================
 * Task: Set single flag
 *===========================================================================*/
static void event_setter_task(void *arg)
{
    (void)arg;


    nxt_delay(10);


    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            EVENT_FLAG_0)
        == NXT_KERNEL_OK);


    nxt_test_task_idle();
}



/*===========================================================================
 * Task: Timeout test
 *===========================================================================*/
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

    nxt_test_task_idle();
}

/*===========================================================================
 * Task: WAIT_ALL
 *===========================================================================*/
static void event_wait_all_task(void *arg)
{
    (void)arg;


    nxt_api_status_t status;


    status =
        nxt_event_flags_wait(
            &test_event_flags,
            EVENT_FLAG_0 | EVENT_FLAG_1,
            NXT_EVENT_WAIT_ALL |
            NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER);


    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);


    event_wait_all_done = true;


    nxt_test_task_idle();
}


/*===========================================================================
 * Task: Set multiple flags
 *===========================================================================*/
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


    nxt_test_task_idle();
}


/*===========================================================================
 * Setup
 *===========================================================================*/
static void event_flags_setup(void)
{

    event_wait_done = false;
    event_wait_all_done = false;
    event_timeout_done = false;
    event_timeout_status =
        NXT_KERNEL_OK;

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

    while(event_wait_done == false) {
        nxt_delay(1);
    }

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

static void test_event_timeout(void)
{

    NXT_TEST_ASSERT(
        nxt_test_task_create(
            &event_timeout_handle,
            event_timeout_task,
            NULL,
            1)
        == NXT_KERNEL_OK);



    while(event_timeout_done == false)
    {
        nxt_delay(1);
    }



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



    while(event_wait_all_done == false)
    {
        nxt_delay(1);
    }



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
 * Teardown
 *===========================================================================*/

static void event_flags_teardown(void)
{

}



/*===========================================================================
 * Test Registration
 *===========================================================================*/


NXT_TEST_DEFINE(test_event_flags_basic)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_BASIC,
    .name     = "event_flags_basic",
    .setup    = event_flags_setup,
    .run      = test_event_basic,
    .teardown = event_flags_teardown
};



NXT_TEST_DEFINE(test_event_flags_timeout)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_TIMEOUT,
    .name     = "event_flags_timeout",
    .setup    = event_flags_setup,
    .run      = test_event_timeout,
    .teardown = event_flags_teardown
};



NXT_TEST_DEFINE(test_event_flags_wait_all)
=
{
    .id       = NXT_TEST_EVENT_FLAGS_WAIT_ALL,
    .name     = "event_flags_wait_all",
    .setup    = event_flags_setup,
    .run      = test_event_wait_all,
    .teardown = event_flags_teardown
};



/*===========================================================================
 * Registration Function
 *===========================================================================*/

void nxt_test_event_flags_register(void)
{
    NXT_REGISTER_TEST(test_event_flags_basic);

    NXT_REGISTER_TEST(test_event_flags_timeout);

    NXT_REGISTER_TEST(test_event_flags_wait_all);
}