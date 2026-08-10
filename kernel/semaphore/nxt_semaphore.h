/**
 * ============================================================================
 * @file    nxt_semaphore.h
 * @brief   NxtCore-SRT semaphore API.
 * ============================================================================
 *
 * Semaphores provide task synchronization using a counter.
 *
 * A semaphore with:
 *
 *     max_count = 1
 *
 * behaves as a binary semaphore.
 *
 * A semaphore with:
 *
 *     max_count > 1
 *
 * behaves as a counting semaphore.
 *
 * Semaphore ownership is NOT tracked. A task that gives a semaphore does not
 * need to be the task that previously took it.
 *
 * ============================================================================
 */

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

/* ============================================================================
 * CONFIGURATION
 * ============================================================================
 */

/**
 * Maximum semaphore count.
 *
 * UINT32_MAX is used as the architectural maximum. Applications may use
 * smaller values when creating a semaphore.
 */
#define NXT_SEMAPHORE_MAX_COUNT    UINT32_MAX


/* ============================================================================
 * SEMAPHORE OBJECT
 * ============================================================================
 */

/**
 * @brief NxtCore-SRT semaphore object.
 *
 * The object header MUST be the first member so that a semaphore can be
 * managed through the generic kernel object infrastructure.
 */
typedef struct
{
    /* ------------------------------------------------------------------------
     * Generic kernel object
     * ------------------------------------------------------------------------
     */
    nxt_object_header_t object;

    /* ------------------------------------------------------------------------
     * Semaphore state
     * ------------------------------------------------------------------------
     */

    /**
     * Current number of available tokens.
     */
    uint32_t count;

    /**
     * Maximum number of tokens allowed.
     */
    uint32_t max_count;

    /* ------------------------------------------------------------------------
     * Waiting tasks
     * ------------------------------------------------------------------------
     */

    /**
     * Tasks currently waiting for a semaphore token.
     */
    nxt_list_t wait_list;

} nxt_semaphore_t;


/* ============================================================================
 * INITIALIZATION
 * ============================================================================
 */

/**
 * @brief Initialize a semaphore.
 *
 * @param sem            Semaphore object.
 * @param initial_count  Initial number of available tokens.
 * @param max_count      Maximum number of available tokens.
 * @param privilege      Object privilege.
 * @param permission     Object permission mask.
 * @param flags          Object flags.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_init(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags);


/* ============================================================================
 * SEMAPHORE OPERATIONS
 * ============================================================================
 */

/**
 * @brief Take one semaphore token.
 *
 * If a token is available, the count is decremented immediately.
 *
 * If no token is available:
 *
 *     NXT_NO_WAIT      -> return immediately
 *     NXT_WAIT_FOREVER -> block until available
 *     timeout          -> block until available or timeout expires
 *
 * @param sem       Semaphore object.
 * @param timeout   Timeout in ticks.
 *
 * @return Kernel status.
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
 * @param sem Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_give(
    nxt_semaphore_t *sem);


/* ============================================================================
 * QUERY
 * ============================================================================
 */

/**
 * @brief Get current semaphore count.
 *
 * @param sem      Semaphore object.
 * @param count    Destination for current count.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count);


/**
 * @brief Get semaphore maximum count.
 *
 * @param sem        Semaphore object.
 * @param max_count  Destination for maximum count.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count);


/* ============================================================================
 * RESET
 * ============================================================================
 */

/**
 * @brief Reset semaphore count to zero.
 *
 * Waiting tasks are released with an appropriate failure result.
 *
 * @param sem Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_reset(
    nxt_semaphore_t *sem);


/* ============================================================================
 * DESTROY
 * ============================================================================
 */

/**
 * @brief Destroy a semaphore.
 *
 * @param sem Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_destroy(
    nxt_semaphore_t *sem);


#ifdef __cplusplus
}
#endif

#endif /* NXT_SEMAPHORE_H */