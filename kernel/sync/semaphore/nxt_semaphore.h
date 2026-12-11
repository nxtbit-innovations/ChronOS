/******************************************************************************
 * @file    nxt_semaphore.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Internal counting and binary semaphore interface.
 *
 * @details
 * Public task services are declared in nxt_api.h; include that header to call
 * this component through the validated user API.
 *
 * Semaphores provide ownerless token counting. A maximum count of one forms a
 * binary semaphore; larger limits form counting semaphores. Taking an available
 * token decrements the count, while giving directly selects the oldest waiter
 * or increments the count when no waiter exists.
 *
 * Semaphore ownership is NOT tracked. A task that gives a semaphore does not
 * need to be the task that previously took it.
 *
 * @note
 * Public initialization registers the semaphore through validated SVC dispatch.
 *
 * @note
 * A blocking take requires task context with interrupts enabled. Finite waits
 * are managed by the kernel timeout list.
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
 *                       PRIVATE COMPONENT IMPLEMENTATION
 *============================================================================*/

/**
 * @note These privileged backends are for validated kernel callers. Public
 *       task code includes nxt_api.h for service declarations and wrappers.
 */

/** @brief Initialize semaphore metadata; dispatch completes registration. */
nxt_kernel_status_t __nxt_internal_semaphore_init(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
);

/** @brief Take one semaphore token. */
nxt_kernel_status_t __nxt_internal_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout
);

/** @brief Give one semaphore token. */
nxt_kernel_status_t __nxt_internal_semaphore_give(
    nxt_semaphore_t *sem
);

/** @brief Get current semaphore count. */
nxt_kernel_status_t __nxt_internal_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
);

/** @brief Get semaphore maximum count. */
nxt_kernel_status_t __nxt_internal_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count
);

/** @brief Reset semaphore count to zero. */
nxt_kernel_status_t __nxt_internal_semaphore_reset(
    nxt_semaphore_t *sem
);

/** @brief Destroys an unused semaphore object. */
nxt_kernel_status_t __nxt_internal_semaphore_destroy(
    nxt_semaphore_t *sem
);

/** @brief Return the number of tasks currently waiting. */
uint32_t __nxt_internal_semaphore_get_waiter_count(
    const nxt_semaphore_t *semaphore
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_SEMAPHORE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
