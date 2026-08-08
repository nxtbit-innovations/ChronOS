/******************************************************************************
 * @file    test_mutex.c
 * @author  NxtCore-SRT
 *
 * @brief   Mutex kernel tests.
 *
 * Tests:
 *  - Basic mutex lock/unlock
 *  - Mutex blocking behavior
 *  - Mutex ownership hand-off
 *  - Protected shared resource access
 *
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_kernel_status.h"
#include "nxt_api.h"
#include "nxt_mutex.h"
#include "nxt_test_task.h"


/* ============================================================================
 * Configuration
 * ========================================================================== */
/* Task priority used by the mutex test tasks. */
#define MUTEX_TEST_TASK_PRIORITY       (3U)

/* Maximum time allowed for the test to complete. */
#define MUTEX_TEST_TIMEOUT_TICKS       (500U)

/* ime that Task A holds the mutex. */
#define MUTEX_TEST_HOLD_TICKS          (100U)

/* ============================================================================
 * Test Objects
 * ========================================================================== */
/* Mutex under test. */
static nxt_mutex_t test_mutex;

/* Test task handles. */
static nxt_test_task_handle_t mutex_task_a;
static nxt_test_task_handle_t mutex_task_b;

/* ============================================================================
 * Test State
 * ========================================================================== */

/* Shared resource protected by the mutex. */
static volatile uint32_t shared_counter;

/* Set when Task A successfully acquires the mutex. */
static volatile bool task_a_locked;

/* Set when Task B is about to attempt the mutex. */
static volatile bool task_b_waiting;

/* Set when Task B successfully acquires the mutex. */
static volatile bool task_b_locked;

/* Set when Task A completes. */
static volatile bool task_a_done;

/* Set when Task B completes. */
static volatile bool task_b_done;


/* Status returned by Task A mutex lock. */
static volatile nxt_kernel_status_t task_a_lock_status;

/* Status returned by Task A mutex unlock. */
static volatile nxt_kernel_status_t task_a_unlock_status;

/* Status returned by Task B mutex lock. */
static volatile nxt_kernel_status_t task_b_lock_status;

/* Status returned by Task B mutex unlock. */
static volatile nxt_kernel_status_t task_b_unlock_status;


/* ============================================================================
 * Task A
 *
 * Task A acquires the mutex first and holds it for a period of time.
 *
 * Expected:
 *
 *     Task A
 *       |
 *       +-- lock mutex
 *       |
 *       +-- mark mutex owned
 *       |
 *       +-- access shared resource
 *       |
 *       +-- delay while holding mutex
 *       |
 *       +-- unlock mutex
 *       |
 *       +-- finish
 *
 * Task B should attempt to acquire the mutex while Task A owns it.
 * ========================================================================== */

static void mutex_task_a_entry(void *argument)
{
    (void)argument;

    /* Acquire the mutex. */
    task_a_lock_status = nxt_mutex_lock(
        &test_mutex,
        NXT_WAIT_FOREVER);

    /* If the lock failed, record completion and stop the task.
     * The main test function will report the failure.
     */
    if (task_a_lock_status != NXT_KERNEL_OK) {
        task_a_done = true;
        nxt_test_task_finish(
            &mutex_task_a);

        nxt_test_task_idle();
        return;
    }

    /* Task A now owns the mutex. */
    task_a_locked = true;

    /* Access the protected resource. */
    shared_counter++;

    /* Keep the mutex locked. */
    nxt_delay(MUTEX_TEST_HOLD_TICKS);

    /* Release the mutex.
     * A blocked Task B should become ready after this operation.
     */
    task_a_unlock_status = nxt_mutex_unlock(
        &test_mutex);

    /* Mark Task A as completed. */
    task_a_done = true;

    /* Notify the test task manager. */
    nxt_test_task_finish(&mutex_task_a);

    /* Test tasks must not return. */
    nxt_test_task_idle();
}


/* ============================================================================
 * Task B
 *
 * Task B waits until Task A owns the mutex and then attempts to acquire it.
 *
 * Expected:
 *
 *     Task B
 *       |
 *       +-- wait for Task A
 *       |
 *       +-- attempt lock
 *       |
 *       +-- BLOCK
 *       |
 *       +-- Task A unlocks
 *       |
 *       +-- wake up
 *       |
 *       +-- acquire mutex
 *       |
 *       +-- access shared resource
 *       |
 *       +-- unlock mutex
 *       |
 *       +-- finish
 * ========================================================================== */

static void mutex_task_b_entry(void *argument)
{
    (void)argument;

    /* Wait until Task A has definitely acquired the mutex. */
    while (task_a_locked == false)
    {
        nxt_delay(1);
    }

    /* Inform the test that Task B is about to attempt the lock. */
    task_b_waiting = true;

    /* Attempt to acquire the mutex. Task A still owns it, so Task B should block here. */
    task_b_lock_status = nxt_mutex_lock(
        &test_mutex,
        NXT_WAIT_FOREVER);

    /* Task B should only reach this point after Task A releases the mutex. */
    if (task_b_lock_status != NXT_KERNEL_OK)
    {
        task_b_done = true;

        nxt_test_task_finish(
            &mutex_task_b);

        nxt_test_task_idle();

        return;
    }

    /* Task B successfully acquired the mutex. */
    task_b_locked = true;

    /* Access the protected resource. */
    shared_counter++;

    /* Release the mutex. */
    task_b_unlock_status = nxt_mutex_unlock(
        &test_mutex);

    /* Mark Task B as completed. */
    task_b_done = true;

    /* Notify the test task manager. */
    nxt_test_task_finish(
        &mutex_task_b);

    /* Keep the test task alive until the task pool is reset. */
    nxt_test_task_idle();
}


/* ============================================================================
 * Setup
 * ========================================================================== */
static void mutex_test_setup(void)
{
    nxt_kernel_status_t status;

    /* Reset test state. */
    shared_counter = 0U;

    task_a_locked = false;
    task_b_waiting = false;
    task_b_locked = false;

    task_a_done = false;
    task_b_done = false;

    /* Reset worker task status. */
    task_a_lock_status = NXT_KERNEL_ERR;
    task_a_unlock_status = NXT_KERNEL_ERR;

    task_b_lock_status = NXT_KERNEL_ERR;
    task_b_unlock_status = NXT_KERNEL_ERR;

    /*
     * Initialize the test task manager.
     *
     * This guarantees that the task pool starts clean for this test.
     */
    nxt_test_task_reset();

    /*
     * Create the mutex.
     */
    status = nxt_mutex_create(
        &test_mutex);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test
 *
 * Verifies:
 *
 *  1. Task A successfully acquires the mutex.
 *  2. Task B attempts to acquire the mutex.
 *  3. Task B remains blocked while Task A owns the mutex.
 *  4. Task A releases the mutex.
 *  5. Task B wakes and acquires the mutex.
 *  6. Task B releases the mutex.
 *  7. Both tasks access the protected resource.
 * ========================================================================== */

static void mutex_test_blocking(void)
{
    nxt_kernel_status_t status;
    uint32_t timeout;


    /* ------------------------------------------------------------------------
     * Create Task A.
     * ---------------------------------------------------------------------- */

    status = nxt_test_task_create(
        &mutex_task_a,
        mutex_task_a_entry,
        NULL,
        MUTEX_TEST_TASK_PRIORITY);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Create Task B.
     * ---------------------------------------------------------------------- */

    status = nxt_test_task_create(
        &mutex_task_b,
        mutex_task_b_entry,
        NULL,
        MUTEX_TEST_TASK_PRIORITY);

    NXT_TEST_ASSERT(
        status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Wait for Task A to acquire the mutex.
     * ---------------------------------------------------------------------- */

    timeout = MUTEX_TEST_TIMEOUT_TICKS;

    while ((task_a_locked == false) &&
           (timeout > 0U))
    {
        nxt_delay(1);

        timeout--;
    }

    /*
     * Task A must have acquired the mutex.
     */
    NXT_TEST_ASSERT(
        task_a_locked == true);

    NXT_TEST_ASSERT(
        task_a_lock_status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Wait for Task B to attempt the mutex.
     * ---------------------------------------------------------------------- */

    timeout = MUTEX_TEST_TIMEOUT_TICKS;

    while ((task_b_waiting == false) &&
           (timeout > 0U))
    {
        nxt_delay(1);

        timeout--;
    }

    /*
     * Task B must have reached the mutex lock operation.
     */
    NXT_TEST_ASSERT(
        task_b_waiting == true);


    /* ------------------------------------------------------------------------
     * Verify Task B is blocked.
     * ---------------------------------------------------------------------- */

    /*
     * Give Task B enough time to execute the lock operation.
     *
     * Task A is still holding the mutex.
     */
    nxt_delay(10);

    /*
     * Task B must not have acquired the mutex yet.
     */
    NXT_TEST_ASSERT(
        task_b_locked == false);

    /*
     * Task A must still be active because it is holding the mutex.
     */
    NXT_TEST_ASSERT(
        task_a_done == false);


    /* ------------------------------------------------------------------------
     * Wait for Task A to release the mutex.
     * ---------------------------------------------------------------------- */

    timeout = MUTEX_TEST_TIMEOUT_TICKS;

    while ((task_a_done == false) &&
           (timeout > 0U))
    {
        nxt_delay(1);

        timeout--;
    }

    /*
     * Task A must have completed.
     */
    NXT_TEST_ASSERT(
        task_a_done == true);

    /*
     * Task A must have successfully unlocked the mutex.
     */
    NXT_TEST_ASSERT(
        task_a_unlock_status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Wait for Task B to acquire the mutex.
     * ---------------------------------------------------------------------- */

    timeout = MUTEX_TEST_TIMEOUT_TICKS;

    while ((task_b_locked == false) &&
           (timeout > 0U))
    {
        nxt_delay(1);

        timeout--;
    }

    /*
     * Task B must eventually acquire the mutex.
     */
    NXT_TEST_ASSERT(
        task_b_locked == true);

    NXT_TEST_ASSERT(
        task_b_lock_status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Wait for Task B to complete.
     * ---------------------------------------------------------------------- */

    timeout = MUTEX_TEST_TIMEOUT_TICKS;

    while ((task_b_done == false) &&
           (timeout > 0U))
    {
        nxt_delay(1);

        timeout--;
    }

    /*
     * Task B must have completed.
     */
    NXT_TEST_ASSERT(
        task_b_done == true);

    /*
     * Task B must have successfully unlocked the mutex.
     */
    NXT_TEST_ASSERT(
        task_b_unlock_status == NXT_KERNEL_OK);


    /* ------------------------------------------------------------------------
     * Verify protected resource.
     * ---------------------------------------------------------------------- */

    /*
     * Task A increments once.
     * Task B increments once.
     */
    NXT_TEST_ASSERT(
        shared_counter == 2U);
}


/* ============================================================================
 * Teardown
 * ========================================================================== */

static void mutex_test_teardown(void)
{
    /*
     * Test tasks are managed by nxt_test_task.
     *
     * The task pool is reset so that the next test starts with a clean
     * collection of TCBs and stacks.
     */
    nxt_test_task_reset();

    /*
     * Mutex deletion can be added here when the kernel provides
     * a mutex delete API.
     */
}


/* ============================================================================
 * Test Registration
 * ========================================================================== */

NXT_TEST_DEFINE(test_mutex_blocking)
=
{
    .id = NXT_TEST_MUTEX_BASIC,
    .name = "mutex_blocking",
    .setup = mutex_test_setup,
    .run = mutex_test_blocking,
    .teardown = mutex_test_teardown
};


/* ============================================================================
 * Test Initialization
 * ========================================================================== */

/**
 * @brief Register mutex tests with NxTest.
 */
void nxt_test_mutex_register(void)
{
    NXT_REGISTER_TEST(test_mutex_blocking);
}
