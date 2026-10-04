/******************************************************************************
 * @file    nxt_mutex.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Internal recursive mutex synchronization interface.
 *
 * @details
 * A mutex tracks its owning task, recursive acquisition count, and FIFO wait
 * list. A contended lock can return BUSY immediately, block indefinitely, or
 * block with a timeout. Final unlock transfers ownership directly to the first
 * waiter before that task becomes READY.
 *
 * @note
 * Priority-inheritance configuration currently adds storage only; this module
 * does not boost or restore task priorities.
 *
 * @warning
 * These are privileged internal APIs and must not be called from interrupt
 * context. Blocking requires a current task and may trigger context switches.
 * No mutex deletion/unregistration API is provided by this component.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_MUTEX_H
#define NXT_MUTEX_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ==========================================================================*/
#include <stdint.h>
#include <stdbool.h>

#include "nxt_object.h"
#include "nxt_list.h"
#include "nxt_task.h"


/* ============================================================================
 * Mutex State
 * ==========================================================================*/
/** @brief Observable mutex lock state. */
typedef enum
{
    NXT_MUTEX_UNLOCKED = 0, /**< No task owns the mutex. */
    NXT_MUTEX_LOCKED /**< owner is valid and lock_count is nonzero. */

} nxt_mutex_state_t;


/* ============================================================================
 * Mutex Object
 * ==========================================================================*/
/** @brief Recursive mutex object and its FIFO waiter queue. */
typedef struct
{
    /*
     *---------------------------------------------------------
     * Kernel object header
     *--------------------------------------------------------- */
    nxt_object_header_t obj_header; /**< Kernel validation and registry metadata. */

    /*---------------------------------------------------------
     * Mutex state
     *--------------------------------------------------------- */
    nxt_mutex_state_t state; /**< Current locked/unlocked state. */

    /*---------------------------------------------------------
     * Current owner
     *---------------------------------------------------------
     * NULL when unlocked.
     */
    nxt_tcb_t *owner; /**< Owning task, or NULL while unlocked. */

    /*---------------------------------------------------------
     * Recursive lock count
     *---------------------------------------------------------
     * 0 = unlocked
     * 1 = locked once
     * >1 = recursive lock
     */
    uint32_t lock_count; /**< Recursive depth held by owner. */

    /*---------------------------------------------------------
     * Waiting task list
     *---------------------------------------------------------
     * Tasks blocked waiting for this mutex.
     */
    nxt_list_t wait_list; /**< FIFO list of blocked TCB wait_node members. */

#if (NXT_CONFIG_MUTEX_PRIORITY_INHERITANCE == 1)
    /*---------------------------------------------------------
     * Priority inheritance
     *--------------------------------------------------------- */
    /* Owner priority before inheritance */
    uint32_t owner_original_priority; /**< Reserved pre-inheritance priority. */

#endif

} nxt_mutex_t;


/* ============================================================================
 * Internal Kernel API
 * ==========================================================================*/

/**
 * @brief Initializes and registers an unlocked mutex object.
 *
 * @param[out] mutex Caller-owned mutex storage to initialize.
 *
 * @retval NXT_KERNEL_OK Mutex initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR @p mutex is NULL.
 * @return An object initialization or registration error.
 *
 * @post owner is NULL, state is UNLOCKED, recursion is zero, and the waiter
 *       list is empty.
 */
nxt_kernel_status_t __nxt_internal_mutex_init(nxt_mutex_t *mutex);


/**
 * @brief Acquires a mutex recursively or waits for direct ownership transfer.
 *
 * @param[in,out] mutex Initialized mutex to acquire.
 * @param[in] timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or relative timeout ticks.
 *
 * @retval NXT_KERNEL_OK Mutex acquired, including recursive acquisition or a
 *                       successful wakeup after blocking.
 * @retval NXT_KERNEL_BAD_OBJECT Local magic/type validation failed.
 * @retval NXT_KERNEL_INVALID_CONTEXT No current task exists.
 * @retval NXT_KERNEL_BUSY Another task owns the mutex and timeout is NO_WAIT.
 * @retval NXT_KERNEL_TIMEOUT A finite wait expired.
 *
 * @details
 * Uncontended acquisition assigns the current task and depth one. Acquisition
 * by the owner increments the recursion depth. A contending task is appended
 * to the FIFO wait list, optionally registered with the timeout manager, and
 * blocked until unlock or timeout changes its wait_result.
 *
 * @warning Recursive depth overflow is not checked.
 */
nxt_kernel_status_t __nxt_internal_mutex_lock( nxt_mutex_t *mutex, uint32_t timeout);


/**
 * @brief Releases one recursion level or transfers ownership to a waiter.
 *
 * @param[in,out] mutex Initialized mutex owned by the current task.
 *
 * @retval NXT_KERNEL_OK Recursion decremented, mutex released, or ownership
 *                       transferred to the first waiter.
 * @retval NXT_KERNEL_BAD_OBJECT Local magic/type validation failed.
 * @retval NXT_KERNEL_INVALID_CONTEXT No current task exists.
 * @retval NXT_KERNEL_PERMISSION_DENIED Current task is not the owner.
 *
 * @note A final unlock with waiters removes the first waiter's timeout, assigns
 *       that task as owner with depth one, marks it READY, and reschedules.
 * @warning Timeout removal is unconditional. For an indefinite waiter whose
 *          timeout was never inserted, this can corrupt the timeout list in
 *          the current implementation.
 */
nxt_kernel_status_t __nxt_internal_mutex_unlock(nxt_mutex_t *mutex);


#ifdef __cplusplus
}
#endif

#endif /* NXT_MUTEX_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
