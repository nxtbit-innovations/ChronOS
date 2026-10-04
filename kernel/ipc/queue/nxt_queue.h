/******************************************************************************
 * @file    nxt_queue.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Static fixed-capacity FIFO queue interface.
 *
 * @details
 * Defines a registered kernel queue backed by caller-provided storage. Every
 * item has the size selected at creation and is copied into or out of a circular
 * FIFO buffer. No dynamic memory is allocated by this component.
 *
 * Send and receive currently operate immediately: the timeout argument is
 * ignored, full and empty operations return an error, and the embedded wait
 * lists are reserved for future blocking support. Optional statistics track
 * successful transfers, peak occupancy, and full-queue send attempts.
 *
 * @note
 * The queue object and its storage buffer remain owned by the caller and must
 * remain valid until the queue is destroyed and no caller can access it.
 *
 * @warning
 * Queue operations contain no critical section or locking. Callers must
 * serialize all access, including information and statistics queries; the API
 * is not safe for concurrent task or interrupt use without external protection.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/

#ifndef NXT_QUEUE_H
#define NXT_QUEUE_H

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
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initializes and registers a statically backed queue.
 *
 * @param[out] queue      Queue control block to initialize.
 * @param[in]  buffer     Storage for at least @p item_size multiplied by
 *                        @p item_count bytes.
 * @param[in]  item_size  Nonzero size of each item in bytes.
 * @param[in]  item_count Nonzero number of item slots.
 *
 * @retval NXT_KERNEL_OK Queue metadata, ring state, wait lists, and optional
 * statistics were initialized and the object was registered.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL, or either size
 * is zero.
 * @return An object initialization or registration error.
 *
 * @pre The object registry must be initialized. The multiplication of
 * @p item_size and @p item_count must be representable and @p buffer must have
 * that many writable bytes.
 * @warning Recreating an already registered queue can corrupt the object
 * registry. This function provides no synchronization.
 */
nxt_kernel_status_t
nxt_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count);

/**
 * @brief Unregisters and invalidates a queue object.
 *
 * @param[in,out] queue Queue to destroy.
 *
 * @retval NXT_KERNEL_OK Queue metadata was unregistered and invalidated.
 * @return NXT_KERNEL_NULL_PTR or an object-validation/destruction error.
 *
 * @note The control block, backing buffer, buffered bytes, counters, and wait
 * lists are not erased or released.
 * @warning The caller must ensure no task or interrupt can still access the
 * queue. The function does not process tasks in the reserved wait lists.
 */
nxt_kernel_status_t
nxt_queue_destroy(
    nxt_queue_t *queue);

/**
 * @brief Copies one fixed-size item to the FIFO tail.
 *
 * @param[in,out] queue   Destination queue.
 * @param[in]     item    Readable source of queue->item_size bytes.
 * @param[in]     timeout Currently ignored timeout value.
 *
 * @retval NXT_KERNEL_OK Item copied and queue state updated.
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_FULL No slot is available; overflow_count is
 * incremented when statistics are enabled.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @note This operation never blocks, including for nonzero or
 * NXT_WAIT_FOREVER timeout values.
 * @warning @p item must not overlap the destination slot. Concurrent queue
 * access requires external synchronization.
 */
nxt_kernel_status_t
nxt_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout);

/**
 * @brief Removes the FIFO head and copies it to caller storage.
 *
 * @param[in,out] queue   Source queue.
 * @param[out]    item    Writable destination of queue->item_size bytes.
 * @param[in]     timeout Currently ignored timeout value.
 *
 * @retval NXT_KERNEL_OK Item copied and removed from the queue.
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_EMPTY No item is available.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @note This operation never blocks, including for nonzero or
 * NXT_WAIT_FOREVER timeout values.
 * @warning @p item must not overlap the source slot. Concurrent queue access
 * requires external synchronization.
 */
nxt_kernel_status_t
nxt_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout);

/**
 * @brief Copies the FIFO head without removing it.
 *
 * @param[in]  queue Source queue.
 * @param[out] item  Writable destination of queue->item_size bytes.
 *
 * @retval NXT_KERNEL_OK Head item copied; queue state and statistics unchanged.
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_EMPTY No item is available.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @warning @p item must not overlap the source slot. Concurrent queue access
 * requires external synchronization.
 */
nxt_kernel_status_t
nxt_queue_peek(
    const nxt_queue_t *queue,
    void *item);

/**
 * @brief Makes the queue empty by resetting its ring indices.
 *
 * @param[in,out] queue Queue to reset.
 *
 * @retval NXT_KERNEL_OK Head, tail, and used count were reset to zero.
 * @return NXT_KERNEL_NULL_PTR or an object-validation error.
 *
 * @note Buffered bytes, optional statistics, and reserved wait lists are not
 * cleared or otherwise processed.
 */
nxt_kernel_status_t
nxt_queue_reset(
    nxt_queue_t *queue);

/*==============================================================================
 *                         INFORMATION API
 *============================================================================*/

/**
 * @brief Get current queue item count.
 *
 * @param[in] queue Queue object, or NULL.
 *
 * @return Current used count, or 0U when @p queue is NULL.
 * @warning This query does not validate object metadata or synchronize access.
 */
uint32_t
nxt_queue_get_count(
    const nxt_queue_t *queue);

/**
 * @brief Get number of free queue entries.
 *
 * @param[in] queue Queue object, or NULL.
 *
 * @return item_count minus used, or 0U when @p queue is NULL.
 * @warning This query does not validate object metadata or synchronize access.
 */
uint32_t
nxt_queue_get_free(
    const nxt_queue_t *queue);

/**
 * @brief Check whether queue is empty.
 *
 * @param[in] queue Queue object, or NULL.
 *
 * @retval true @p queue is NULL or contains no item.
 * @retval false Queue contains at least one item.
 * @warning This query does not validate object metadata or synchronize access.
 */
bool
nxt_queue_is_empty(
    const nxt_queue_t *queue);

/**
 * @brief Check whether queue is full.
 *
 * @param[in] queue Queue object, or NULL.
 *
 * @retval true Queue used count is at least its capacity.
 * @retval false @p queue is NULL or the queue has free space.
 * @warning This query does not validate object metadata or synchronize access.
 */
bool
nxt_queue_is_full(
    const nxt_queue_t *queue);

#if NXT_QUEUE_ENABLE_STATS

/**
 * @brief Get queue runtime statistics.
 *
 * @param[in] queue Queue object, or NULL.
 *
 * @return Pointer to the queue-owned statistics, or NULL when @p queue is NULL.
 *
 * @warning The returned pointer becomes invalid when the queue control block
 * storage is released. This query does not validate or synchronize the queue.
 */
const nxt_queue_stats_t *
nxt_queue_get_stats(
    const nxt_queue_t *queue);

#endif

#ifdef __cplusplus
}
#endif

#endif /* NXT_QUEUE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
