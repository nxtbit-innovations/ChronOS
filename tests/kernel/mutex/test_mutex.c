/******************************************************************************
 * @file    test_mutex.c
 * @author  NxtCore-SRT
 *
 * @brief   Mutex kernel tests.
 *
 * Tests:
 *  - Basic mutex lock/unlock
 *  - Multiple task access protection
 *  - Blocking behavior
 *
 ******************************************************************************/

#include "nxt_test.h"

#include "nxt_api.h"
#include "nxt_mutex.h"
#include "nxt_task.h"


/* ============================================================================
 * Configuration
 * ========================================================================== */
#define MUTEX_TEST_STACK_SIZE     256


/* ============================================================================
 * Test Objects
 * ========================================================================== */
static nxt_mutex_t test_mutex;

static nxt_tcb_t mutex_task_a;
static nxt_tcb_t mutex_task_b;

static uint32_t mutex_stack_a[MUTEX_TEST_STACK_SIZE];
static uint32_t mutex_stack_b[MUTEX_TEST_STACK_SIZE];

/* ============================================================================
 * Test State
 * ========================================================================== */
static volatile uint32_t shared_counter;

static volatile bool task_a_done;
static volatile bool task_b_done;

/* ============================================================================
 * Task A
 *
 * Takes mutex first and holds it for some time.
 *
 * Task B should block here.
 *
 * ========================================================================== */
static void mutex_task_a_entry(void *arg)
{
    nxt_api_status_t status;
    (void)arg;

    status = nxt_mutex_lock(
                &test_mutex,
                NXT_WAIT_FOREVER);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);


    /* Critical section */
    shared_counter++;


    /*
     * Keep mutex locked
     * to force Task B blocking
     */

    nxt_delay(100);


    status = nxt_mutex_unlock(
                &test_mutex);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);

    task_a_done = true;

    while(1)
    {
        nxt_delay(1000);
    }
}


/* ============================================================================
 * Task B
 *
 * Starts after Task A owns mutex.
 *
 * Expected:
 *  - lock blocks
 *  - wakes after unlock
 *
 * ========================================================================== */
static void mutex_task_b_entry(void *arg)
{
    nxt_api_status_t status;

    (void)arg;

    /* Ensure Task A owns mutex first */
    nxt_delay(10);

    status = nxt_mutex_lock(
                &test_mutex,
                NXT_WAIT_FOREVER);


    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);


    /* Critical section */
    shared_counter++;

    status = nxt_mutex_unlock(
                &test_mutex);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);

    task_b_done = true;

    while(1)
    {
        nxt_delay(1000);
    }
}


/* ============================================================================
 * Setup
 * ========================================================================== */
static void mutex_test_setup(void)
{
    nxt_api_status_t status;


    shared_counter = 0;
    task_a_done = false;
    task_b_done = false;

    status = nxt_mutex_create(
                &test_mutex);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);

}


/* ============================================================================
 * Test
 * ========================================================================== */
static void mutex_test_basic(void)
{
    /* Create owner task */
    nxt_api_status_t status;

    status = nxt_task_create(
                &mutex_task_a,
                mutex_task_a_entry,
                NULL,
                mutex_stack_a,
                MUTEX_TEST_STACK_SIZE,
                3);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);


    /* Create waiting task */
    status = nxt_task_create(
                &mutex_task_b,
                mutex_task_b_entry,
                NULL,
                mutex_stack_b,
                MUTEX_TEST_STACK_SIZE,
                3);

    NXT_TEST_ASSERT(
            status == NXT_KERNEL_OK);


    /* Wait until both tasks complete */

    while((task_a_done == false) ||
          (task_b_done == false))
    {
        nxt_delay(10);
    }


    /*
     * Both tasks incremented
     * protected counter.
     */
    NXT_TEST_ASSERT(
            shared_counter == 2);

}


/* ============================================================================
 * Teardown
 * ========================================================================== */

static void mutex_test_teardown(void)
{

}



/* ============================================================================
 * Test Registration
 * ========================================================================== */


static const nxt_test_t test_mutex_basic =
{
    .id = NXT_TEST_MUTEX_BASIC,
    .name = "mutex_basic",
    .setup = mutex_test_setup,
    .run = mutex_test_basic,
    .teardown = mutex_test_teardown

};


/* Called from test initialization */

void nxt_test_mutex_register(void)
{
    nxt_test_register(
            &test_mutex_basic);
}
