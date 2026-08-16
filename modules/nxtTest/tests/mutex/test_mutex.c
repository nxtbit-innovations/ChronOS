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
 *  - Recursive mutex locking
 *  - Non-blocking try lock busy behavior
 *  - Mutex lock timeout handling
 *  - Multiple waiter FIFO ownership transfer
 *  - Non-owner unlock permission denial
 *  - Invalid mutex object handling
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
#define MUTEX_TEST_TASK_PRIORITY       (3U)
#define MUTEX_TEST_TIMEOUT_TICKS       (500U)
#define MUTEX_TEST_HOLD_TICKS          (100U)
#define MUTEX_TEST_BUSY_HOLD_TICKS     (50U)


/* ============================================================================
 * Test Objects
 * ========================================================================== */
static nxt_mutex_t test_mutex;

static nxt_test_task_handle_t mutex_task_a;
static nxt_test_task_handle_t mutex_task_b;
static nxt_test_task_handle_t mutex_task_c;
static nxt_test_task_handle_t mutex_try_holder;
static nxt_test_task_handle_t mutex_try_waiter;
static nxt_test_task_handle_t mutex_timeout_holder;
static nxt_test_task_handle_t mutex_timeout_waiter;
static nxt_test_task_handle_t mutex_recursive_handle;
static nxt_test_task_handle_t mutex_bad_unlock_handle;


/* ============================================================================
 * Test State
 * ========================================================================== */
static volatile uint32_t shared_counter;
static volatile bool task_a_locked;
static volatile bool task_b_waiting;
static volatile bool task_b_locked;
static volatile bool task_a_done;
static volatile bool task_b_done;

static volatile nxt_kernel_status_t task_a_lock_status;
static volatile nxt_kernel_status_t task_a_unlock_status;
static volatile nxt_kernel_status_t task_b_lock_status;
static volatile nxt_kernel_status_t task_b_unlock_status;

static volatile uint32_t mutex_acquire_order;
static volatile uint32_t mutex_b_order;
static volatile uint32_t mutex_c_order;
static volatile nxt_kernel_status_t mutex_c_lock_status;
static volatile bool mutex_c_locked;

static volatile nxt_kernel_status_t mutex_try_holder_lock_status;
static volatile nxt_kernel_status_t mutex_try_holder_unlock_status;
static volatile nxt_kernel_status_t mutex_try_waiter_status;
static volatile bool mutex_try_holder_locked;

static volatile nxt_kernel_status_t mutex_timeout_holder_lock_status;
static volatile nxt_kernel_status_t mutex_timeout_holder_unlock_status;
static volatile nxt_kernel_status_t mutex_timeout_waiter_status;
static volatile bool mutex_timeout_holder_locked;

static volatile nxt_kernel_status_t mutex_recursive_first_lock_status;
static volatile nxt_kernel_status_t mutex_recursive_second_lock_status;
static volatile nxt_kernel_status_t mutex_recursive_first_unlock_status;
static volatile nxt_kernel_status_t mutex_recursive_second_unlock_status;

static volatile nxt_kernel_status_t mutex_bad_unlock_holder_lock_status;
static volatile nxt_kernel_status_t mutex_bad_unlock_holder_unlock_status;
static volatile nxt_kernel_status_t mutex_bad_unlock_status;
static volatile bool mutex_bad_unlock_holder_locked;


/* ============================================================================
 * Task A
 *
 * Task A acquires the mutex first and holds it for a period of time.
 * ========================================================================== */
static void mutex_task_a_entry(void *argument)
{
    (void)argument;

    task_a_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    if (task_a_lock_status != NXT_KERNEL_OK) {
        task_a_done = true;
        nxt_test_task_finish(&mutex_task_a);
        nxt_test_task_idle();
        return;
    }

    task_a_locked = true;
    shared_counter++;
    nxt_delay(MUTEX_TEST_HOLD_TICKS);

    task_a_unlock_status = nxt_mutex_unlock(&test_mutex);
    task_a_done = true;
    nxt_test_task_finish(&mutex_task_a);
    nxt_test_task_idle();
}


/* ============================================================================
 * Task B
 *
 * Task B waits until Task A owns the mutex and then attempts to acquire it.
 * ========================================================================== */
static void mutex_task_b_entry(void *argument)
{
    (void)argument;

    while (task_a_locked == false) {
        nxt_delay(1);
    }

    task_b_waiting = true;
    task_b_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);

    if (task_b_lock_status != NXT_KERNEL_OK) {
        task_b_done = true;
        nxt_test_task_finish(&mutex_task_b);
        nxt_test_task_idle();
        return;
    }

    mutex_acquire_order++;
    mutex_b_order = mutex_acquire_order;
    task_b_locked = true;
    shared_counter++;

    task_b_unlock_status = nxt_mutex_unlock(&test_mutex);
    task_b_done = true;
    nxt_test_task_finish(&mutex_task_b);
    nxt_test_task_idle();
}


/* ============================================================================
 * Task C
 *
 * A second waiter to validate FIFO ownership order.
 * ========================================================================== */
static void mutex_task_c_entry(void *argument)
{
    (void)argument;

    while (task_b_waiting == false) {
        nxt_delay(1);
    }

    mutex_c_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    if (mutex_c_lock_status != NXT_KERNEL_OK) {
        nxt_test_task_finish(&mutex_task_c);
        nxt_test_task_idle();
        return;
    }

    mutex_acquire_order++;
    mutex_c_order = mutex_acquire_order;
    mutex_c_locked = true;
    shared_counter++;

    nxt_mutex_unlock(&test_mutex);
    nxt_test_task_finish(&mutex_task_c);
    nxt_test_task_idle();
}


/* ============================================================================
 * Try lock holder
 *
 * Holds the mutex while a second task performs a non-blocking lock.
 * ========================================================================== */
static void mutex_try_holder_entry(void *argument)
{
    (void)argument;

    mutex_try_holder_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    if (mutex_try_holder_lock_status != NXT_KERNEL_OK) {
        nxt_test_task_finish(&mutex_try_holder);
        nxt_test_task_idle();
        return;
    }

    mutex_try_holder_locked = true;
    nxt_delay(MUTEX_TEST_BUSY_HOLD_TICKS);

    mutex_try_holder_unlock_status = nxt_mutex_unlock(&test_mutex);
    nxt_test_task_finish(&mutex_try_holder);
    nxt_test_task_idle();
}


/* ============================================================================
 * Try lock waiter
 *
 * Attempts a non-blocking lock while the mutex is held.
 * ========================================================================== */
static void mutex_try_waiter_entry(void *argument)
{
    (void)argument;

    while (mutex_try_holder_locked == false) {
        nxt_delay(1);
    }

    mutex_try_waiter_status = nxt_mutex_lock(&test_mutex, NXT_NO_WAIT);
    nxt_test_task_finish(&mutex_try_waiter);
    nxt_test_task_idle();
}


/* ============================================================================
 * Timeout holder
 * ========================================================================== */
static void mutex_timeout_holder_entry(void *argument)
{
    (void)argument;

    mutex_timeout_holder_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    if (mutex_timeout_holder_lock_status != NXT_KERNEL_OK) {
        nxt_test_task_finish(&mutex_timeout_holder);
        nxt_test_task_idle();
        return;
    }

    mutex_timeout_holder_locked = true;
    nxt_delay(100);

    mutex_timeout_holder_unlock_status = nxt_mutex_unlock(&test_mutex);
    nxt_test_task_finish(&mutex_timeout_holder);
    nxt_test_task_idle();
}


/* ============================================================================
 * Timeout waiter
 * ========================================================================== */
static void mutex_timeout_waiter_entry(void *argument)
{
    (void)argument;

    while (mutex_timeout_holder_locked == false) {
        nxt_delay(1);
    }

    mutex_timeout_waiter_status = nxt_mutex_lock(&test_mutex, 50);
    nxt_test_task_finish(&mutex_timeout_waiter);
    nxt_test_task_idle();
}


/* ============================================================================
 * Recursive lock/unlock task
 * ========================================================================== */
static void mutex_recursive_entry(void *argument)
{
    (void)argument;

    mutex_recursive_first_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    mutex_recursive_second_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);

    if (mutex_recursive_first_lock_status == NXT_KERNEL_OK &&
        mutex_recursive_second_lock_status == NXT_KERNEL_OK) {
        mutex_recursive_first_unlock_status = nxt_mutex_unlock(&test_mutex);
        mutex_recursive_second_unlock_status = nxt_mutex_unlock(&test_mutex);
    }

    nxt_test_task_finish(&mutex_recursive_handle);
    nxt_test_task_idle();
}


/* ============================================================================
 * Non-owner unlock holder task
 * ========================================================================== */
static void mutex_bad_unlock_holder_entry(void *argument)
{
    (void)argument;

    mutex_bad_unlock_holder_locked = false;

    mutex_bad_unlock_holder_lock_status = nxt_mutex_lock(&test_mutex, NXT_WAIT_FOREVER);
    if (mutex_bad_unlock_holder_lock_status != NXT_KERNEL_OK) {
        nxt_test_task_finish(&mutex_bad_unlock_handle);
        nxt_test_task_idle();
        return;
    }

    mutex_bad_unlock_holder_locked = true;
    nxt_delay(50);

    mutex_bad_unlock_holder_unlock_status = nxt_mutex_unlock(&test_mutex);
    nxt_test_task_finish(&mutex_bad_unlock_handle);
    nxt_test_task_idle();
}


/* ============================================================================
 * Non-owner unlock attempt task
 * ========================================================================== */
static void mutex_bad_unlock_entry(void *argument)
{
    (void)argument;

    while (mutex_bad_unlock_holder_locked == false) {
        nxt_delay(1);
    }

    mutex_bad_unlock_status = nxt_mutex_unlock(&test_mutex);
    nxt_test_task_finish(&mutex_bad_unlock_handle);
    nxt_test_task_idle();
}


/* ============================================================================
 * Setup
 * ========================================================================== */
static void mutex_test_setup(void)
{
    nxt_kernel_status_t status;

    shared_counter = 0U;
    task_a_locked = false;
    task_b_waiting = false;
    task_b_locked = false;
    task_a_done = false;
    task_b_done = false;

    mutex_acquire_order = 0U;
    mutex_b_order = 0U;
    mutex_c_order = 0U;
    mutex_c_locked = false;

    mutex_try_holder_locked = false;
    mutex_timeout_holder_locked = false;
    mutex_bad_unlock_holder_locked = false;

    task_a_lock_status = NXT_KERNEL_ERR;
    task_a_unlock_status = NXT_KERNEL_ERR;
    task_b_lock_status = NXT_KERNEL_ERR;
    task_b_unlock_status = NXT_KERNEL_ERR;
    mutex_c_lock_status = NXT_KERNEL_ERR;
    mutex_try_holder_lock_status = NXT_KERNEL_ERR;
    mutex_try_holder_unlock_status = NXT_KERNEL_ERR;
    mutex_try_waiter_status = NXT_KERNEL_ERR;
    mutex_timeout_holder_lock_status = NXT_KERNEL_ERR;
    mutex_timeout_holder_unlock_status = NXT_KERNEL_ERR;
    mutex_timeout_waiter_status = NXT_KERNEL_ERR;
    mutex_recursive_first_lock_status = NXT_KERNEL_ERR;
    mutex_recursive_second_lock_status = NXT_KERNEL_ERR;
    mutex_recursive_first_unlock_status = NXT_KERNEL_ERR;
    mutex_recursive_second_unlock_status = NXT_KERNEL_ERR;
    mutex_bad_unlock_status = NXT_KERNEL_ERR;

    nxt_test_task_reset();

    status = nxt_mutex_create(&test_mutex);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test 1: Basic blocking mutex behavior
 * ========================================================================== */
static void mutex_test_blocking(void)
{
    nxt_kernel_status_t status;
    uint32_t timeout;

    status = nxt_test_task_create(&mutex_task_a, mutex_task_a_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_task_b, mutex_task_b_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    timeout = MUTEX_TEST_TIMEOUT_TICKS;
    while ((task_a_locked == false) && (timeout > 0U)) {
        nxt_delay(1);
        timeout--;
    }
    NXT_TEST_ASSERT(task_a_locked == true);
    NXT_TEST_ASSERT(task_a_lock_status == NXT_KERNEL_OK);

    timeout = MUTEX_TEST_TIMEOUT_TICKS;
    while ((task_b_waiting == false) && (timeout > 0U)) {
        nxt_delay(1);
        timeout--;
    }
    NXT_TEST_ASSERT(task_b_waiting == true);

    nxt_delay(10);
    NXT_TEST_ASSERT(task_b_locked == false);
    NXT_TEST_ASSERT(task_a_done == false);

    timeout = MUTEX_TEST_TIMEOUT_TICKS;
    while ((task_a_done == false) && (timeout > 0U)) {
        nxt_delay(1);
        timeout--;
    }
    NXT_TEST_ASSERT(task_a_done == true);
    NXT_TEST_ASSERT(task_a_unlock_status == NXT_KERNEL_OK);

    timeout = MUTEX_TEST_TIMEOUT_TICKS;
    while ((task_b_done == false) && (timeout > 0U)) {
        nxt_delay(1);
        timeout--;
    }
    NXT_TEST_ASSERT(task_b_done == true);
    NXT_TEST_ASSERT(task_b_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(task_b_unlock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(shared_counter == 2U);
}


/* ============================================================================
 * Test 2: Recursive mutex lock/unlock
 * ========================================================================== */
static void mutex_test_recursive(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&mutex_recursive_handle, mutex_recursive_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(mutex_recursive_first_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_recursive_second_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_recursive_first_unlock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_recursive_second_unlock_status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test 3: Non-blocking try-lock busy
 * ========================================================================== */
static void mutex_test_try_lock_busy(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&mutex_try_holder, mutex_try_holder_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_try_waiter, mutex_try_waiter_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(mutex_try_holder_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_try_waiter_status == NXT_KERNEL_BUSY);
    NXT_TEST_ASSERT(mutex_try_holder_unlock_status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test 4: Mutex timeout wait
 * ========================================================================== */
static void mutex_test_timeout(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&mutex_timeout_holder, mutex_timeout_holder_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_timeout_waiter, mutex_timeout_waiter_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(mutex_timeout_holder_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_timeout_waiter_status == NXT_KERNEL_TIMEOUT);
    NXT_TEST_ASSERT(mutex_timeout_holder_unlock_status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test 5: FIFO order for multiple waiters
 * ========================================================================== */
static void mutex_test_fifo_waiters(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&mutex_task_a, mutex_task_a_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_task_b, mutex_task_b_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_task_c, mutex_task_c_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(task_a_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(task_b_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_c_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_b_order == 1U);
    NXT_TEST_ASSERT(mutex_c_order == 2U);
    NXT_TEST_ASSERT(shared_counter == 3U);
}


/* ============================================================================
 * Test 6: Non-owner unlock permission denial
 * ========================================================================== */
static void mutex_test_non_owner_unlock(void)
{
    nxt_kernel_status_t status;

    status = nxt_test_task_create(&mutex_bad_unlock_handle, mutex_bad_unlock_holder_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    status = nxt_test_task_create(&mutex_bad_unlock_handle, mutex_bad_unlock_entry, NULL, MUTEX_TEST_TASK_PRIORITY);
    NXT_TEST_ASSERT(status == NXT_KERNEL_OK);

    nxt_test_task_wait_all();

    NXT_TEST_ASSERT(mutex_bad_unlock_holder_lock_status == NXT_KERNEL_OK);
    NXT_TEST_ASSERT(mutex_bad_unlock_status == NXT_KERNEL_PERMISSION_DENIED);
    NXT_TEST_ASSERT(mutex_bad_unlock_holder_lock_status == NXT_KERNEL_OK);
}


/* ============================================================================
 * Test 7: Invalid mutex object handling
 * ========================================================================== */
static void mutex_test_invalid_object(void)
{
    nxt_api_status_t status;

    status = nxt_mutex_lock(NULL, NXT_WAIT_FOREVER);
    NXT_TEST_ASSERT(status == NXT_KERNEL_BAD_OBJECT);

    status = nxt_mutex_create(NULL);
    NXT_TEST_ASSERT(status == NXT_KERNEL_NULL_PTR);
}


/* ============================================================================
 * Teardown
 * ========================================================================== */
static void mutex_test_teardown(void)
{
    nxt_test_task_reset();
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

NXT_TEST_DEFINE(test_mutex_recursive)
=
{
    .id = NXT_TEST_MUTEX_RECURSIVE,
    .name = "mutex_recursive",
    .setup = mutex_test_setup,
    .run = mutex_test_recursive,
    .teardown = mutex_test_teardown
};

NXT_TEST_DEFINE(test_mutex_try_lock_busy)
=
{
    .id = NXT_TEST_MUTEX_TRY_LOCK,
    .name = "mutex_try_lock_busy",
    .setup = mutex_test_setup,
    .run = mutex_test_try_lock_busy,
    .teardown = mutex_test_teardown
};

NXT_TEST_DEFINE(test_mutex_timeout)
=
{
    .id = NXT_TEST_MUTEX_TIMEOUT,
    .name = "mutex_timeout",
    .setup = mutex_test_setup,
    .run = mutex_test_timeout,
    .teardown = mutex_test_teardown
};

NXT_TEST_DEFINE(test_mutex_fifo_waiters)
=
{
    .id = NXT_TEST_MUTEX_FIFO_WAITERS,
    .name = "mutex_fifo_waiters",
    .setup = mutex_test_setup,
    .run = mutex_test_fifo_waiters,
    .teardown = mutex_test_teardown
};

NXT_TEST_DEFINE(test_mutex_non_owner_unlock)
=
{
    .id = NXT_TEST_MUTEX_NON_OWNER_UNLOCK,
    .name = "mutex_non_owner_unlock",
    .setup = mutex_test_setup,
    .run = mutex_test_non_owner_unlock,
    .teardown = mutex_test_teardown
};

NXT_TEST_DEFINE(test_mutex_invalid_object)
=
{
    .id = NXT_TEST_MUTEX_INVALID_OBJECT,
    .name = "mutex_invalid_object",
    .setup = mutex_test_setup,
    .run = mutex_test_invalid_object,
    .teardown = mutex_test_teardown
};


/* ============================================================================
 * Test Initialization
 * ========================================================================== */
void nxt_test_mutex_register(void)
{
    NXT_REGISTER_TEST(test_mutex_blocking);
    NXT_REGISTER_TEST(test_mutex_recursive);
    NXT_REGISTER_TEST(test_mutex_try_lock_busy);
    NXT_REGISTER_TEST(test_mutex_timeout);
    NXT_REGISTER_TEST(test_mutex_fifo_waiters);
    NXT_REGISTER_TEST(test_mutex_non_owner_unlock);
    NXT_REGISTER_TEST(test_mutex_invalid_object);
}
