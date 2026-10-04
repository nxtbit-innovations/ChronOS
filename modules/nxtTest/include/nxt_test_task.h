/******************************************************************************
 * @file    nxt_test_task.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Static task-pool helper for NxtTest RTOS test cases.
 *
 * @details
 * The manager owns a fixed array of TCBs and word-addressed stacks. Creation
 * allocates the first free slot and launches a wrapper task that invokes the
 * requested entry function and records completion.
 *
 * @note Task handles contain pool indices and remain meaningful only until the
 *       next manager reset.
 *
 * @warning Task deletion is not implemented. Finished wrapper tasks remain in
 *          infinite delay loops. Resetting the pool only clears bookkeeping;
 *          it does not remove those tasks from the kernel scheduler.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TEST_TASK_H
#define NXT_TEST_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "nxt_api.h"
#include "nxt_tcb.h"

/** @brief Number of statically allocated test-task slots. */
#ifndef NXT_TEST_MAX_TASKS
#define NXT_TEST_MAX_TASKS            (8U)
#endif

/** @brief Stack capacity of each slot, measured in uint32_t words. */
#ifndef NXT_TEST_TASK_STACK_SIZE
#define NXT_TEST_TASK_STACK_SIZE      (256U)
#endif

/** @brief Framework bookkeeping state for a task slot. */
typedef enum
{
    NXT_TEST_TASK_UNUSED = 0, /**< Slot is available for allocation. */
    NXT_TEST_TASK_READY,      /**< Kernel task was created but wrapper has not run. */
    NXT_TEST_TASK_RUNNING,    /**< Wrapper entered the user task function. */
    NXT_TEST_TASK_FINISHED    /**< Completion was reported to the framework. */

} nxt_test_task_state_t;

/** @brief Index-based handle identifying one task-pool slot. */
typedef struct
{
    uint32_t slot; /**< Zero-based index into the internal task pool. */

} nxt_test_task_handle_t;

/**
 * @brief User function executed by a test-task wrapper.
 *
 * @param[in] argument Opaque value supplied to nxt_test_task_create().
 */
typedef void (*nxt_test_task_entry_t)(void *argument);

/** @brief Counters maintained by the test-task manager. */
typedef struct
{
    uint32_t allocated; /**< Successful creations since the last reset. */
    uint32_t active;    /**< Successful creations; currently never decremented. */
    uint32_t finished;  /**< Reserved counter; currently never incremented. */
    uint32_t peak;      /**< Highest observed value of active. */

} nxt_test_task_stats_t;

/**
 * @brief Clear every task slot and all manager statistics.
 *
 * @warning This clears bookkeeping only and must not be used to delete live
 *          kernel tasks.
 */
void
nxt_test_task_init(void);

/**
 * @brief Mark every task slot unused and clear statistics.
 *
 * @warning Existing kernel tasks are not suspended or deleted. Callers must
 *          ensure no task can still access a slot before it is reused.
 */
void
nxt_test_task_reset(void);

/**
 * @brief Keep the calling test task alive in an infinite delay loop.
 *
 * @details Repeatedly delays for 1000 ticks and never returns.
 *
 * @pre Must execute from task context where nxt_delay() is permitted.
 */
void 
nxt_test_task_idle(void);

/**
 * @brief Allocate a slot and create a kernel task around a user entry point.
 *
 * @param[out] handle   Receives the allocated pool index on success.
 * @param[in]  entry    User test-task function invoked by the wrapper.
 * @param[in]  argument Opaque argument forwarded to @p entry.
 * @param[in]  priority Initial kernel-task priority.
 *
 * @retval NXT_KERNEL_OK Task creation succeeded.
 * @retval NXT_KERNEL_NULL_PTR @p handle is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM @p entry is NULL.
 * @retval NXT_KERNEL_NO_RESOURCE Every pool slot is allocated.
 * @return Any other failure status returned by nxt_task_create().
 *
 * @note TCB and stack storage remain owned by the manager.
 */
nxt_kernel_status_t
nxt_test_task_create(
        nxt_test_task_handle_t *handle,
        nxt_test_task_entry_t entry,
        void *argument,
        uint8_t priority);

/**
 * @brief Mark a valid pool slot as finished.
 *
 * @param[in] handle Handle whose completion flag and state are updated.
 *
 * @note NULL and out-of-range handles are ignored. Allocation state and task
 *       statistics are not checked or updated.
 */
void
nxt_test_task_finish(
        nxt_test_task_handle_t *handle);

/**
 * @brief Read the completion flag for a valid pool slot.
 *
 * @param[in] handle Handle to inspect.
 *
 * @retval true  The slot's completion flag is set.
 * @retval false The flag is clear or the handle is NULL/out of range.
 */
bool
nxt_test_task_is_finished(
        const nxt_test_task_handle_t *handle);

/**
 * @brief Block cooperatively until all allocated slots report completion.
 *
 * @details Scans the pool and delays the caller for one tick between scans.
 *
 * @warning There is no timeout. A task that never calls finish and never
 *          returns from its user entry causes this function to wait forever.
 */
void
nxt_test_task_wait_all(void);

/**
 * @brief Obtain the TCB storage associated with a pool index.
 *
 * @param[in] handle Handle to resolve.
 *
 * @return Pointer to the slot's TCB, or NULL for a NULL/out-of-range handle.
 *
 * @note The current implementation does not require the slot to be allocated.
 */
nxt_tcb_t *
nxt_test_task_get_tcb(
        const nxt_test_task_handle_t *handle);

/**
 * @brief Get the live manager-statistics object.
 *
 * @return Read-only borrowed pointer to internal statistics.
 */
const nxt_test_task_stats_t *
nxt_test_task_get_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_TEST_TASK_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
