/******************************************************************************
 * @file    test_event_flags.c
 * @author  NxtCore-SRT
 *
 * @brief   Event flags kernel tests.
 *
 * Tests:
 *  - Basic event flag wait and set semantics
 *  - Event flag timeout behavior
 *  - WAIT_ALL synchronization behavior
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_tcb.h"
#include "nxt_event_flags.h"

#define EVENT_FLAGS_TEST_STACK_SIZE   256

static nxt_event_flags_t test_event_flags;

static nxt_tcb_t event_waiter_tcb;
static nxt_tcb_t event_waiter_all_tcb;
static nxt_tcb_t event_timeout_tcb;
static nxt_tcb_t event_setter_tcb;
static nxt_tcb_t event_setter_all_tcb;

static uint32_t event_waiter_stack[EVENT_FLAGS_TEST_STACK_SIZE];
static uint32_t event_waiter_all_stack[EVENT_FLAGS_TEST_STACK_SIZE];
static uint32_t event_timeout_stack[EVENT_FLAGS_TEST_STACK_SIZE];
static uint32_t event_setter_stack[EVENT_FLAGS_TEST_STACK_SIZE];
static uint32_t event_setter_all_stack[EVENT_FLAGS_TEST_STACK_SIZE];

static volatile bool event_waiter_done;
static volatile bool event_wait_all_done;
static volatile bool event_timeout_done;
static volatile nxt_kernel_status_t event_timeout_status;

static void event_waiter_entry(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
                &test_event_flags,
                (1U << 0),
                NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
                NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    event_waiter_done = true;

    while (1)
    {
        nxt_delay(1000);
    }
}

static void event_setter_entry(void *arg)
{
    (void)arg;

    nxt_delay(10);
    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            (1U << 0)) == NXT_KERNEL_OK);

    while (1)
    {
        nxt_delay(1000);
    }
}

static void event_wait_all_entry(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
                &test_event_flags,
                (1U << 0) | (1U << 1),
                NXT_EVENT_WAIT_ALL | NXT_EVENT_AUTO_CLEAR,
                NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    event_wait_all_done = true;

    while (1)
    {
        nxt_delay(1000);
    }
}

static void event_setter_all_entry(void *arg)
{
    (void)arg;

    nxt_delay(10);
    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            (1U << 0)) == NXT_KERNEL_OK);

    nxt_delay(10);
    NXT_TEST_ASSERT(
        nxt_event_flags_set(
            &test_event_flags,
            (1U << 1)) == NXT_KERNEL_OK);

    while (1)
    {
        nxt_delay(1000);
    }
}

static void event_timeout_entry(void *arg)
{
    (void)arg;

    nxt_api_status_t status;

    status = nxt_event_flags_wait(
                &test_event_flags,
                (1U << 0),
                NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
                20);

    event_timeout_status = status;
    event_timeout_done = true;

    while (1)
    {
        nxt_delay(1000);
    }
}

static void event_flags_test_setup(void)
{
    nxt_api_status_t status;

    event_waiter_done = false;
    event_wait_all_done = false;
    event_timeout_done = false;
    event_timeout_status = NXT_KERNEL_OK;

    status = nxt_event_flags_create(&test_event_flags);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
}

static void event_flags_test_basic(void)
{
    nxt_api_status_t status;
    nxt_event_flags_bits_t flags;

    status = nxt_task_create(
                &event_waiter_tcb,
                event_waiter_entry,
                NULL,
                event_waiter_stack,
                EVENT_FLAGS_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_task_create(
                &event_setter_tcb,
                event_setter_entry,
                NULL,
                event_setter_stack,
                EVENT_FLAGS_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (event_waiter_done == false)
    {
        nxt_delay(1);
    }

    status = nxt_event_flags_get(&test_event_flags, &flags);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(flags == 0);
}

static void event_flags_test_timeout(void)
{
    nxt_api_status_t status;

    status = nxt_task_create(
                &event_timeout_tcb,
                event_timeout_entry,
                NULL,
                event_timeout_stack,
                EVENT_FLAGS_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (event_timeout_done == false)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(event_timeout_status == NXT_KERNEL_TIMEOUT);
}

static void event_flags_test_wait_all(void)
{
    nxt_api_status_t status;
    nxt_event_flags_bits_t flags;

    status = nxt_task_create(
                &event_waiter_all_tcb,
                event_wait_all_entry,
                NULL,
                event_waiter_all_stack,
                EVENT_FLAGS_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_task_create(
                &event_setter_all_tcb,
                event_setter_all_entry,
                NULL,
                event_setter_all_stack,
                EVENT_FLAGS_TEST_STACK_SIZE,
                1);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    while (event_wait_all_done == false)
    {
        nxt_delay(1);
    }

    status = nxt_event_flags_get(&test_event_flags, &flags);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(flags == 0);
}

static void event_flags_test_teardown(void)
{
}

static const nxt_test_t test_event_flags_basic =
{
    .id       = NXT_TEST_EVENT_FLAGS_BASIC,
    .name     = "event_flags_basic",
    .setup    = event_flags_test_setup,
    .run      = event_flags_test_basic,
    .teardown = event_flags_test_teardown
};

static const nxt_test_t test_event_flags_timeout =
{
    .id       = NXT_TEST_EVENT_FLAGS_TIMEOUT,
    .name     = "event_flags_timeout",
    .setup    = event_flags_test_setup,
    .run      = event_flags_test_timeout,
    .teardown = event_flags_test_teardown
};

static const nxt_test_t test_event_flags_wait_all =
{
    .id       = NXT_TEST_EVENT_FLAGS_WAIT_ALL,
    .name     = "event_flags_wait_all",
    .setup    = event_flags_test_setup,
    .run      = event_flags_test_wait_all,
    .teardown = event_flags_test_teardown
};

void nxt_test_event_flags_register(void)
{
    nxt_test_register(&test_event_flags_basic);
    nxt_test_register(&test_event_flags_timeout);
    nxt_test_register(&test_event_flags_wait_all);
}
