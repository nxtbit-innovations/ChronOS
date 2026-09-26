/******************************************************************************
 * @file    nxt_queue.h
 * @author  NxtCore-SRT
 * @brief   Static fixed-size FIFO queue.
 *
 * A queue provides thread-safe communication between tasks using a fixed-size
 * circular buffer. Each queue element has the same size and is copied into the
 * queue when sent and copied out when received.
 *
 * Features
 * --------
 * - Static allocation only
 * - Fixed-size message storage
 * - FIFO ordering
 * - Blocking send/receive (future)
 * - Timeout support (future)
 * - ISR support (future)
 * - Runtime statistics
 * - Wait lists for sender/receiver tasks
 *
 ******************************************************************************/

#ifndef NXT_QUEUE_H
#define NXT_QUEUE_H

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 * Includes
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel_status.h"
#include "nxt_object.h"
#include "nxt_list.h"

/*==============================================================================
 * Configuration
 *============================================================================*/

/**
 * @brief Enable runtime statistics collection.
 */
#ifndef NXT_QUEUE_ENABLE_STATS
#define NXT_QUEUE_ENABLE_STATS    (1U)
#endif

/*==============================================================================
 * Queue Statistics
 *============================================================================*/

/**
 * @brief Queue runtime statistics.
 */
typedef struct
{
    /* Number of successful send operations. */
    uint32_t send_count;

    /* Number of successful receive operations. */
    uint32_t receive_count;

    /* Maximum number of queue entries ever used. */
    uint32_t peak_used;

    /* Number of send attempts while queue was full. */
    uint32_t overflow_count;
} nxt_queue_stats_t;

/*==============================================================================
 * Queue Object
 *============================================================================*/

/**
 * @brief Queue control block.
 */
typedef struct
{
    /*----------------------------------------------------------------------
     * Common kernel object
     *--------------------------------------------------------------------*/

    /**
     * Common kernel object header.
     */
    nxt_object_header_t obj_header;

    /*----------------------------------------------------------------------
     * Queue Storage
     *--------------------------------------------------------------------*/

    /**
     * Queue storage buffer.
     */
    uint8_t *buffer;

    /**
     * Size of one queue item in bytes.
     */
    uint32_t item_size;

    /**
     * Maximum number of items.
     */
    uint32_t item_count;

    /*----------------------------------------------------------------------
     * Circular Buffer
     *--------------------------------------------------------------------*/

    /**
     * Read index.
     */
    uint32_t head;

    /**
     * Write index.
     */
    uint32_t tail;

    /**
     * Current number of queued items.
     */
    uint32_t used;

#if NXT_QUEUE_ENABLE_STATS

    /*----------------------------------------------------------------------
     * Statistics
     *--------------------------------------------------------------------*/

    /**
     * Queue runtime statistics.
     */
    nxt_queue_stats_t stats;

#endif

    /*----------------------------------------------------------------------
     * Waiting Tasks
     *--------------------------------------------------------------------*/

    /**
     * Tasks waiting to send.
     */
    nxt_list_t send_wait_list;

    /**
     * Tasks waiting to receive.
     */
    nxt_list_t receive_wait_list;

}
nxt_queue_t;

/*==============================================================================
 * Queue API
 *============================================================================*/

/**
 * @brief Create a queue.
 *
 * Initializes a queue using user supplied static memory.
 *
 * @param queue       Queue object.
 * @param buffer      Queue storage buffer.
 * @param item_size   Size of one queue item.
 * @param item_count  Number of queue items.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count);

/**
 * @brief Destroy a queue.
 *
 * @param queue Queue object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_destroy(
    nxt_queue_t *queue);

/**
 * @brief Send an item to the queue.
 *
 * Copies one item into the queue.
 *
 * @param queue    Queue object.
 * @param item     Item to send.
 * @param timeout  Timeout in ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout);

/**
 * @brief Receive an item from the queue.
 *
 * Copies one item from the queue.
 *
 * @param queue    Queue object.
 * @param item     Output buffer.
 * @param timeout  Timeout in ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout);

/**
 * @brief Read the next queue item without removing it.
 *
 * @param queue Queue object.
 * @param item  Output buffer.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_peek(
    const nxt_queue_t *queue,
    void *item);

/**
 * @brief Remove all items from the queue.
 *
 * @param queue Queue object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t
nxt_queue_reset(
    nxt_queue_t *queue);

/*==============================================================================
 * Information API
 *============================================================================*/

/**
 * @brief Get current queue item count.
 *
 * @param queue Queue object.
 *
 * @return Number of queued items.
 */
uint32_t
nxt_queue_get_count(
    const nxt_queue_t *queue);

/**
 * @brief Get number of free queue entries.
 *
 * @param queue Queue object.
 *
 * @return Available queue entries.
 */
uint32_t
nxt_queue_get_free(
    const nxt_queue_t *queue);

/**
 * @brief Check whether queue is empty.
 *
 * @param queue Queue object.
 *
 * @retval true Queue empty.
 * @retval false Queue contains data.
 */
bool
nxt_queue_is_empty(
    const nxt_queue_t *queue);

/**
 * @brief Check whether queue is full.
 *
 * @param queue Queue object.
 *
 * @retval true Queue full.
 * @retval false Queue has free space.
 */
bool
nxt_queue_is_full(
    const nxt_queue_t *queue);

#if NXT_QUEUE_ENABLE_STATS

/**
 * @brief Get queue runtime statistics.
 *
 * @param queue Queue object.
 *
 * @return Statistics structure.
 */
const nxt_queue_stats_t *
nxt_queue_get_stats(
    const nxt_queue_t *queue);

#endif

#ifdef __cplusplus
}
#endif

#endif /* NXT_QUEUE_H */
