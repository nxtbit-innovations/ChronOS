/******************************************************************************
 * @file    nxt_test_task.h
 * @author  NxtCore-SRT
 * @brief   Test task manager.
 *
 * Provides a pool of reusable static tasks for RTOS kernel testing.
 *
 * Features
 * --------
 *  - Static task allocation
 *  - Static stack management
 *  - Automatic task slot allocation
 *  - Task pool reset
 *  - Task statistics
 *  - Future task lifecycle management
 *
 * Notes
 * -----
 *  - No dynamic memory allocation.
 *  - All stacks are allocated statically.
 *  - Intended for internal test framework use only.
 *
 ******************************************************************************/

#ifndef NXT_TEST_TASK_H
#define NXT_TEST_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

/*=============================================================================
 * Includes
 *===========================================================================*/

#include <stdint.h>
#include <stdbool.h>

#include "nxt_api.h"
#include "nxt_tcb.h"

/*=============================================================================
 * Configuration
 *===========================================================================*/

/**
 * @brief Maximum number of simultaneously active test tasks.
 */
#ifndef NXT_TEST_MAX_TASKS
#define NXT_TEST_MAX_TASKS            (8U)
#endif

/**
 * @brief Stack size for every test task.
 *
 * Unit: uint32_t words.
 */
#ifndef NXT_TEST_TASK_STACK_SIZE
#define NXT_TEST_TASK_STACK_SIZE      (256U)
#endif

/*=============================================================================
 * Test Task State
 *===========================================================================*/

/**
 * @brief Runtime state of a test task.
 */
typedef enum
{
    NXT_TEST_TASK_UNUSED = 0,
    NXT_TEST_TASK_READY,
    NXT_TEST_TASK_RUNNING,
    NXT_TEST_TASK_FINISHED

} nxt_test_task_state_t;

/*=============================================================================
 * Test Task Handle
 *===========================================================================*/

/**
 * @brief Opaque test task handle.
 *
 * Applications should never access internal TCB or stack memory directly.
 */
typedef struct
{
    uint32_t slot;

} nxt_test_task_handle_t;

/**
 * @brief Task entry function type.
 */
typedef void (*nxt_test_task_entry_t)(void *argument);

/*=============================================================================
 * Test Task Statistics
 *===========================================================================*/

/**
 * @brief Test task manager statistics.
 */
typedef struct
{
    uint32_t allocated;

    uint32_t active;

    uint32_t finished;

    uint32_t peak;

} nxt_test_task_stats_t;

/*=============================================================================
 * API
 *===========================================================================*/

/**
 * @brief Initialize the test task manager.
 *
 * Clears the internal task pool.
 */
void
nxt_test_task_init(void);

/**
 * @brief Reset the entire task pool.
 *
 * Releases every allocated test task.
 * Normally called before every test case.
 */
void
nxt_test_task_reset(void);

/**
 * @brief Keep a test task alive.
 *
 * Test task entry functions must not return.
 * Until task deletion is supported, completed tasks
 * stay blocked here.
 */
void 
nxt_test_task_idle(void);

/**
 * @brief Create a new test task.
 *
 * The task manager automatically assigns an unused
 * stack and TCB from the internal pool.
 *
 * @param[out] handle
 *      Returned task handle.
 *
 * @param[in] entry
 *      Task entry function.
 *
 * @param[in] argument
 *      User argument.
 *
 * @param[in] priority
 *      Initial task priority.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_test_task_create(
        nxt_test_task_handle_t *handle,
        nxt_test_task_entry_t entry,
        void *argument,
        uint8_t priority);

/**
 * @brief Mark a task as completed.
 *
 * Normally called internally by the framework.
 *
 * @param[in] handle
 *      Test task handle.
 */
void
nxt_test_task_finish(
        nxt_test_task_handle_t *handle);

/**
 * @brief Check whether a task has completed.
 *
 * @param[in] handle
 *      Test task handle.
 *
 * @retval true
 *      Task completed.
 *
 * @retval false
 *      Task still running.
 */
bool
nxt_test_task_is_finished(
        const nxt_test_task_handle_t *handle);

/**
 * @brief Wait until every allocated test task has completed.
 *
 * Internally performs cooperative waiting.
 */
void
nxt_test_task_wait_all(void);

/**
 * @brief Obtain the underlying TCB.
 *
 * Intended only for tests that require direct interaction
 * with kernel task APIs.
 *
 * @param[in] handle
 *      Test task handle.
 *
 * @return Pointer to TCB or NULL.
 */
nxt_tcb_t *
nxt_test_task_get_tcb(
        const nxt_test_task_handle_t *handle);

/**
 * @brief Obtain current task manager statistics.
 *
 * @return Statistics structure.
 */
const nxt_test_task_stats_t *
nxt_test_task_get_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_TEST_TASK_H */
