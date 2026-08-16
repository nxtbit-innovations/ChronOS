/******************************************************************************
 * @file    test_timer.c
 * @author  NxtCore-SRT
 *
 * @brief   Software timer kernel tests.
 *
 * Tests:
 *  - One-shot timer expiration
 *  - Periodic timer restart and stop
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_api.h"
#include "nxt_kernel.h"

#define TIMER_TEST_STACK_SIZE         256

static nxt_timer_t test_timer;
static nxt_timer_t periodic_timer;

static volatile uint32_t timer_basic_count;
static volatile uint32_t timer_periodic_count;

static nxt_tcb_t timer_task_dummy;
static uint32_t timer_task_stack[TIMER_TEST_STACK_SIZE];

static void timer_basic_callback(void *arg)
{
    (void)arg;
    timer_basic_count++;
}

static void timer_periodic_callback(void *arg)
{
    (void)arg;
    timer_periodic_count++;
}

static void timer_test_basic(void)
{
    nxt_api_status_t status;
    nxt_timer_state_t state;
    uint32_t remaining;

    timer_basic_count = 0;

    status = nxt_timer_create(
                &test_timer,
                NXT_TIMER_ONE_SHOT,
                5,
                timer_basic_callback,
                NULL);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_timer_start(&test_timer);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_timer_get_state(&test_timer, &state);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(state == NXT_TIMER_RUNNING);

    status = nxt_timer_get_remaining(&test_timer, &remaining);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(remaining > 0);

    while (timer_basic_count == 0)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(timer_basic_count == 1);

    status = nxt_timer_get_state(&test_timer, &state);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(state == NXT_TIMER_STOPPED);
}

static void timer_test_periodic(void)
{
    nxt_api_status_t status;
    nxt_timer_state_t state;

    timer_periodic_count = 0;

    status = nxt_timer_create(
                &periodic_timer,
                NXT_TIMER_PERIODIC,
                5,
                timer_periodic_callback,
                NULL);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_timer_start(&periodic_timer);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_timer_get_state(&periodic_timer, &state);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(state == NXT_TIMER_RUNNING);

    while (timer_periodic_count < 3)
    {
        nxt_delay(1);
    }

    NXT_TEST_ASSERT(timer_periodic_count >= 3);

    status = nxt_timer_stop(&periodic_timer);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_timer_get_state(&periodic_timer, &state);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(state == NXT_TIMER_STOPPED);
}

static void timer_test_teardown(void)
{
}

static const nxt_test_t test_timer_basic =
{
    .id       = NXT_TEST_TIMER_BASIC,
    .name     = "timer_basic",
    .setup    = NULL,
    .run      = timer_test_basic,
    .teardown = timer_test_teardown
};

static const nxt_test_t test_timer_periodic =
{
    .id       = NXT_TEST_TIMER_PERIODIC,
    .name     = "timer_periodic",
    .setup    = NULL,
    .run      = timer_test_periodic,
    .teardown = timer_test_teardown
};

void nxt_test_timer_register(void)
{
    nxt_test_register(&test_timer_basic);
    nxt_test_register(&test_timer_periodic);
}
