/******************************************************************************
 * @file    nxt_semaphore.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Internal counting and binary semaphore interface.
 *
 * @details
 * Semaphores provide ownerless token counting. A maximum count of one forms a
 * binary semaphore; larger limits form counting semaphores. Taking an available
 * token decrements the count, while giving directly selects the oldest waiter
 * or increments the count when no waiter exists.
 *
 * Semaphore ownership is NOT tracked. A task that gives a semaphore does not
 * need to be the task that previously took it.
 *
 * @note
 * nxt_semaphore_init() initializes object metadata but does not register the
 * semaphore in the global object registry.
 *
 * @warning
 * Blocking and timeout integration is incomplete. Finite timeouts are not
 * armed, woken tasks are not inserted into a READY queue, and no operation is
 * internally synchronized. Callers must not rely on production blocking or ISR
 * behavior and must serialize access.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SEMAPHORE_H
#define NXT_SEMAPHORE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "nxt_object.h"
#include "nxt_list.h"
#include "nxt_kernel_status.h"

/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/**
 * @brief Largest representable semaphore count.
 *
 * UINT32_MAX is used as the architectural maximum. Applications may use
 * smaller values when creating a semaphore.
 */
#define NXT_SEMAPHORE_MAX_COUNT    UINT32_MAX


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief NxtCore-SRT semaphore object.
 *
 * The object header is the first member so the semaphore can participate in
 * generic kernel object operations.
 * @warning Applications must not modify fields while the semaphore is in use.
 */
typedef struct
{
    /* ------------------------------------------------------------------------
     * Generic kernel object
     * ------------------------------------------------------------------------
     */
    nxt_object_header_t object; /**< NXT_OBJECT_SEMAPHORE metadata. */

    /* ------------------------------------------------------------------------
     * Semaphore state
     * ------------------------------------------------------------------------
     */

    uint32_t count;     /**< Current number of available tokens. */
    uint32_t max_count; /**< Upper bound accepted by give operations. */

    /* ------------------------------------------------------------------------
     * Waiting tasks
     * ------------------------------------------------------------------------
     */

    nxt_list_t wait_list; /**< FIFO of TCB wait_node members. */

} nxt_semaphore_t;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initializes semaphore metadata, counter state, and waiter list.
 *
 * @param[out] sem           Caller-owned semaphore object.
 * @param[in]  initial_count Initial number of available tokens.
 * @param[in]  max_count     Nonzero maximum number of tokens.
 * @param[in]  privilege     Privilege metadata stored in the object header.
 * @param[in]  permission    Permission mask stored in the object header.
 * @param[in]  flags         Object flags stored in the object header.
 *
 * @retval NXT_KERNEL_OK Semaphore initialized successfully.
 * @retval NXT_KERNEL_NULL_PTR @p sem is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM @p max_count is zero or
 * @p initial_count exceeds it.
 * @return An error returned by nxt_object_init().
 *
 * @note This function does not call nxt_object_register(). Reinitializing a
 * live semaphore also does not process its existing waiters.
 */
nxt_kernel_status_t nxt_semaphore_init(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags);


/**
 * @brief Take one semaphore token.
 *
 * If a token is available, the count is decremented immediately.
 *
 * @param[in,out] sem     Semaphore to take.
 * @param[in]     timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or a tick count.
 *
 * @retval NXT_KERNEL_OK A token was consumed immediately, or the stored waiter
 * result was changed to success before execution resumed.
 * @retval NXT_KERNEL_TIMEOUT No token was available for NXT_NO_WAIT, or the
 * current incomplete blocking path returned its initially stored result.
 * @retval NXT_KERNEL_ERR No current scheduler task exists.
 * @return An object-validation error for an invalid semaphore.
 *
 * @warning Finite timeout setup is commented out. The blocking path appends the
 * current task to wait_list and marks it BLOCKED, but does not remove it from
 * the scheduler READY queue before requesting scheduling.
 */
nxt_kernel_status_t nxt_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout);


/**
 * @brief Give one semaphore token.
 *
 * If a task is waiting, one waiting task is released.
 *
 * Otherwise the semaphore count is incremented, unless it is already at
 * max_count.
 *
 * @param[in,out] sem Semaphore to give.
 *
 * @retval NXT_KERNEL_OK One waiter was removed or count was incremented.
 * @retval NXT_KERNEL_ERR No waiter exists and count is already max_count.
 * @return An object-validation error for an invalid semaphore.
 *
 * @note Waking a waiter transfers the token directly and does not increment
 * count.
 * @warning The current wake helper does not cancel timeouts, insert the waiter
 * into a scheduler READY queue, request scheduling, or reset wait_state to IDLE.
 */
nxt_kernel_status_t nxt_semaphore_give(
    nxt_semaphore_t *sem);


/**
 * @brief Get current semaphore count.
 *
 * @param[in]  sem   Semaphore to query.
 * @param[out] count Destination for the current token count.
 *
 * @retval NXT_KERNEL_OK Count was written.
 * @retval NXT_KERNEL_NULL_PTR @p count or @p sem is NULL.
 * @return An object-validation error for an invalid semaphore.
 */
nxt_kernel_status_t nxt_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count);


/**
 * @brief Get semaphore maximum count.
 *
 * @param[in]  sem       Semaphore to query.
 * @param[out] max_count Destination for the configured maximum count.
 *
 * @retval NXT_KERNEL_OK Maximum count was written.
 * @retval NXT_KERNEL_NULL_PTR @p max_count or @p sem is NULL.
 * @return An object-validation error for an invalid semaphore.
 */
nxt_kernel_status_t nxt_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count);


/**
 * @brief Reset semaphore count to zero.
 *
 * @param[in,out] sem Semaphore to reset.
 *
 * @retval NXT_KERNEL_OK Count was set to zero.
 * @return NXT_KERNEL_NULL_PTR or another object-validation error.
 *
 * @warning Existing waiters and their wait results are left unchanged.
 */
nxt_kernel_status_t nxt_semaphore_reset(
    nxt_semaphore_t *sem);


/**
 * @brief Destroys an unused semaphore object.
 *
 * @param[in,out] sem Semaphore to destroy.
 *
 * @retval NXT_KERNEL_OK Object was unregistered and invalidated.
 * @retval NXT_KERNEL_BUSY One or more tasks remain in wait_list.
 * @return NXT_KERNEL_NULL_PTR or another object-validation/destruction error.
 *
 * @pre The semaphore object header must have been registered separately because
 * nxt_semaphore_init() does not register it.
 * @warning No storage is released and no waiter is cancelled.
 */
nxt_kernel_status_t nxt_semaphore_destroy(
    nxt_semaphore_t *sem);


#ifdef __cplusplus
}
#endif

#endif /* NXT_SEMAPHORE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
