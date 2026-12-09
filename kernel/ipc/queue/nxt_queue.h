/******************************************************************************
 * @file    nxt_queue.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Static fixed-capacity FIFO queue interface.
 *
 * @details
 * Public task services are declared in nxt_api.h; include that header to call
 * this component through the validated user API.
 *
 * Defines a registered kernel queue backed by caller-provided storage. Every
 * item has the size selected at creation and is copied into or out of a circular
 * FIFO buffer. No dynamic memory is allocated by this component.
 *
 * Send and receive currently operate immediately: the timeout must be
 * NXT_NO_WAIT, full and empty operations return an error, and the embedded wait
 * lists are reserved for future blocking support. Optional statistics track
 * successful transfers, peak occupancy, and full-queue send attempts.
 *
 * @note
 * The queue object and its storage buffer remain owned by the caller and must
 * remain valid until the queue is destroyed and no caller can access it.
 *
 * @warning
 * Data operations and destruction use a kernel critical section. Callers
 * serialize creation and access to the returned statistics pointer. Item
 * copies contribute to the interrupt-masked duration.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/

#ifndef NXT_QUEUE_H
#define NXT_QUEUE_H

/** @brief Maximum supported work for one direct ISR service call. */
#define NXT_QUEUE_ISR_MAX_ITEM_BYTES 64U

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel_status.h"
#include "nxt_object.h"
#include "nxt_list.h"

/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/**
 * @brief Enables per-queue runtime statistics when nonzero.
 *
 * @note This value changes the public layout of nxt_queue_t and must therefore
 * be consistent for every translation unit that uses the queue API.
 */
#ifndef NXT_QUEUE_ENABLE_STATS
#define NXT_QUEUE_ENABLE_STATS    (1U)
#endif

/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Runtime counters accumulated by a queue.
 *
 * @note nxt_queue_reset() does not clear these counters.
 */
typedef struct
{
    uint32_t send_count;     /**< Number of successful send operations. */
    uint32_t receive_count;  /**< Number of successful receive operations. */
    uint32_t peak_used;      /**< Highest observed number of queued items. */
    uint32_t overflow_count; /**< Send attempts rejected because the queue was full. */
} nxt_queue_stats_t;

/**
 * @brief Control block for a caller-owned fixed-capacity queue.
 *
 * @warning Applications must not modify fields after successful creation.
 */
typedef struct
{
    /*----------------------------------------------------------------------
     * Common kernel object
     *--------------------------------------------------------------------*/

    nxt_object_header_t obj_header; /**< Registered NXT_OBJECT_QUEUE metadata. */

    /*----------------------------------------------------------------------
     * Queue Storage
     *--------------------------------------------------------------------*/

    uint8_t *buffer;     /**< Caller-owned storage for all item slots. */
    uint32_t item_size;  /**< Size of each item slot in bytes. */
    uint32_t item_count; /**< Total number of item slots. */

    /*----------------------------------------------------------------------
     * Circular Buffer
     *--------------------------------------------------------------------*/

    uint32_t head; /**< Index of the next item to receive or peek. */
    uint32_t tail; /**< Index of the next slot to receive a sent item. */
    uint32_t used; /**< Current number of queued items. */

#if NXT_QUEUE_ENABLE_STATS

    /*----------------------------------------------------------------------
     * Statistics
     *--------------------------------------------------------------------*/

    nxt_queue_stats_t stats; /**< Counters initialized during queue creation. */

#endif

    /*----------------------------------------------------------------------
     * Waiting Tasks
     *--------------------------------------------------------------------*/

    nxt_list_t send_wait_list;    /**< Reserved sender wait list; currently unused. */
    nxt_list_t receive_wait_list; /**< Reserved receiver wait list; currently unused. */

}
nxt_queue_t;

/*==============================================================================
 *                       PRIVATE COMPONENT IMPLEMENTATION
 *============================================================================*/

/**
 * @note These privileged backends are for validated kernel callers. Public
 *       task code includes nxt_api.h for service declarations and wrappers.
 */

/** @brief Initialize and register a queue over caller-owned storage. */
nxt_kernel_status_t __nxt_internal_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count
);

/** @brief Unregisters and invalidates a queue object. */
nxt_kernel_status_t __nxt_internal_queue_destroy(
    nxt_queue_t *queue
);

/** @brief Copies one fixed-size item to the FIFO tail. */
nxt_kernel_status_t __nxt_internal_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout
);

/** @brief Removes the FIFO head and copies it to caller storage. */
nxt_kernel_status_t __nxt_internal_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout
);

/** @brief Copies the FIFO head without removing it. */
nxt_kernel_status_t __nxt_internal_queue_peek(
    const nxt_queue_t *queue,
    void *item
);

/** @brief Makes the queue empty by resetting its ring indices. */
nxt_kernel_status_t __nxt_internal_queue_reset(
    nxt_queue_t *queue
);

/** @brief Get current queue item count. */
uint32_t __nxt_internal_queue_get_count(
    const nxt_queue_t *queue
);

/** @brief Get number of free queue entries. */
uint32_t __nxt_internal_queue_get_free(
    const nxt_queue_t *queue
);

/** @brief Check whether queue is empty. */
bool __nxt_internal_queue_is_empty(
    const nxt_queue_t *queue
);

/** @brief Check whether queue is full. */
bool __nxt_internal_queue_is_full(
    const nxt_queue_t *queue
);

/** @brief Get queue runtime statistics. */
const nxt_queue_stats_t * __nxt_internal_queue_get_stats(
    const nxt_queue_t *queue
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_QUEUE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
