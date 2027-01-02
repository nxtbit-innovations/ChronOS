/******************************************************************************
 * @file    nxt_queue.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Static fixed-capacity FIFO queue implementation.
 *
 * @details
 * Implements caller-backed message storage with circular head and tail
 * indices. Queue creation registers an NXT_OBJECT_QUEUE kernel object and
 * initializes sender and receiver wait lists for future blocking support.
 * Send and receive require NXT_NO_WAIT and immediately report full or empty
 * conditions; unsupported blocking requests leave the queue unchanged.
 *
 * Successful operations copy exactly item_size bytes with memcpy. Optional
 * statistics count successful transfers, rejected sends, and peak occupancy.
 *
 * @note
 * Resetting or destroying a queue does not erase its backing storage. Reset
 * also preserves statistics.
 *
 * @warning
 * Data operations hold a kernel critical section across the item copy. Keep
 * item sizes within the application interrupt-latency budget.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/

#include "nxt_queue.h"
#include "nxt_kernel.h"
#include "nxt_trace_internal.h"

#include <string.h>

/*==============================================================================
 *                          PRIVATE FUNCTIONS
 *============================================================================*/

/**
 * @brief Advances a circular-buffer index with wraparound.
 *
 * @param[in] index Current index.
 * @param[in] size  Nonzero ring capacity.
 *
 * @return Next index in the range zero through size minus one.
 */
static uint32_t
nxt_queue_next_index(
        uint32_t index,
        uint32_t size)
{
    index++;

    if(index >= size) {
        index = 0;
    }

    return index;
}


/**
 * @brief Validates a queue pointer and its common object metadata.
 *
 * @param[in] queue Queue object to validate.
 *
 * @retval NXT_KERNEL_OK Queue has valid NXT_OBJECT_QUEUE metadata.
 * @retval NXT_KERNEL_NULL_PTR @p queue is NULL.
 * @return An object validation error for malformed, destroyed, or wrong-type
 * metadata.
 */
static nxt_kernel_status_t
nxt_queue_validate(
        const nxt_queue_t *queue)
{
    if(queue == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    return nxt_object_is_valid(
                &queue->obj_header,
                NXT_OBJECT_QUEUE);
}


/*==============================================================================
 *                          PUBLIC FUNCTIONS
 *============================================================================*/

/* Initialize caller-owned storage, ring state, statistics, and registry data. */
nxt_kernel_status_t
__nxt_internal_queue_create(
        nxt_queue_t *queue,
        void *buffer,
        uint32_t item_size,
        uint32_t item_count)
{

    if(queue == NULL ||
       buffer == NULL ||
       item_size == 0 ||
       item_count == 0) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* Initialize common metadata before publishing the queue to the registry. */
    nxt_kernel_status_t status;

    status = nxt_object_init(
                    &queue->obj_header,
                    NXT_OBJECT_QUEUE,
            NXT_PRIV_KERNEL,
            NXT_PERM_NONE,
            NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC );

    if(status != NXT_KERNEL_OK) {
        return status;
    }


    /* The caller retains ownership of this buffer for the queue lifetime. */
    queue->buffer     = (uint8_t *)buffer;
    queue->item_size  = item_size;
    queue->item_count = item_count;

    /* Initialize ring indexes */
    queue->head = 0;
    queue->tail = 0;
    queue->used = 0;

#if NXT_QUEUE_ENABLE_STATS
    memset(&queue->stats, 0, sizeof(queue->stats));
#endif

    /* Reserved for blocking send/receive support; currently never populated. */
    nxt_list_init(&queue->send_wait_list);
    nxt_list_init(&queue->receive_wait_list);

    status = nxt_object_register(&queue->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_QUEUE_CREATE,
        &queue->obj_header,
        item_size,
        item_count);

    return NXT_KERNEL_OK;
}


/* Unregister and invalidate metadata without releasing caller-owned storage. */
nxt_kernel_status_t
__nxt_internal_queue_destroy(
        nxt_queue_t *queue)
{

    nxt_kernel_status_t status;

    uint32_t irq_state = nxt_kernel_enter_critical();
    status = nxt_queue_validate(queue);

    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    nxt_object_header_t trace_object = queue->obj_header;
    status = nxt_object_destroy(&queue->obj_header);
    if (status == NXT_KERNEL_OK) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_QUEUE_DESTROY,
            &trace_object,
            status,
            queue->used);
    }
    nxt_kernel_exit_critical(irq_state);
    return status;
}


/* Copy one item into the tail slot or fail immediately when full. */
nxt_kernel_status_t
__nxt_internal_queue_send(
        nxt_queue_t *queue,
        const void *item,
        uint32_t timeout)
{

    if (timeout != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    uint32_t irq_state = nxt_kernel_enter_critical();
    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }


    /*
     * Queue full
     *
     * Future:
     *   - Block task
     *   - Add to send wait list
     *   - Scheduler switch
     */
    if(queue->used >= queue->item_count) {
#if NXT_QUEUE_ENABLE_STATS
        queue->stats.overflow_count++;
#endif
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_QUEUE_SEND,
            &queue->obj_header,
            NXT_KERNEL_QUEUE_FULL,
            queue->used);
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_QUEUE_FULL;
    }

    /* Copy before publishing the new occupancy to a serialized observer. */
    memcpy(
        &queue->buffer[queue->tail * queue->item_size],
        item,
        queue->item_size);

    /* Move write pointer. */
    queue->tail =
        nxt_queue_next_index(
                queue->tail,
                queue->item_count);

    queue->used++;

#if NXT_QUEUE_ENABLE_STATS
    queue->stats.send_count++;
    if(queue->used >
       queue->stats.peak_used) {
        queue->stats.peak_used = queue->used;
    }

#endif

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_QUEUE_SEND,
        &queue->obj_header,
        NXT_KERNEL_OK,
        queue->used);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}


/* Copy and consume the head item or fail immediately when empty. */
nxt_kernel_status_t
__nxt_internal_queue_receive(
        nxt_queue_t *queue,
        void *item,
        uint32_t timeout)
{

    if (timeout != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    uint32_t irq_state = nxt_kernel_enter_critical();
    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    /*
     * Queue empty.
     *
     * Future:
     *   - Block task
     *   - Add to receive wait list
     */
    if(queue->used == 0) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_QUEUE_RECEIVE,
            &queue->obj_header,
            NXT_KERNEL_QUEUE_EMPTY,
            queue->used);
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_QUEUE_EMPTY;
    }

    /* Copy before releasing the slot by decrementing occupancy. */
    memcpy(
        item,
        &queue->buffer[
            queue->head * queue->item_size],
        queue->item_size);

    /* Move read pointer. */
    queue->head =
        nxt_queue_next_index(
                queue->head,
                queue->item_count);

    queue->used--;

#if NXT_QUEUE_ENABLE_STATS
    queue->stats.receive_count++;
#endif

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_QUEUE_RECEIVE,
        &queue->obj_header,
        NXT_KERNEL_OK,
        queue->used);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* Copy the head item without changing indices, occupancy, or statistics. */
nxt_kernel_status_t
__nxt_internal_queue_peek(
        const nxt_queue_t *queue,
        void *item)
{

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    uint32_t irq_state = nxt_kernel_enter_critical();
    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    if(queue->used == 0) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_QUEUE_PEEK,
            &queue->obj_header,
            NXT_KERNEL_QUEUE_EMPTY,
            queue->used);
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_QUEUE_EMPTY;
    }

    memcpy(
        item,
        &queue->buffer[
            queue->head * queue->item_size],
        queue->item_size);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_QUEUE_PEEK,
        &queue->obj_header,
        NXT_KERNEL_OK,
        queue->used);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* Discard logical contents while preserving storage bytes and statistics. */
nxt_kernel_status_t
__nxt_internal_queue_reset(
        nxt_queue_t *queue)
{

    nxt_kernel_status_t status;

    uint32_t irq_state = nxt_kernel_enter_critical();
    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    queue->head = 0;
    queue->tail = 0;
    queue->used = 0;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_QUEUE_RESET,
        &queue->obj_header,
        NXT_KERNEL_OK,
        queue->used);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 *                         INFORMATION FUNCTIONS
 *============================================================================*/

/* Return occupancy directly; object metadata is intentionally not validated. */
uint32_t
__nxt_internal_queue_get_count(
        const nxt_queue_t *queue)
{
    if(queue == NULL) {
        return 0;
    }

    return queue->used;
}

/* Return remaining capacity directly; object metadata is not validated. */
uint32_t
__nxt_internal_queue_get_free(
        const nxt_queue_t *queue)
{
    if(queue == NULL) {
        return 0;
    }


    return queue->item_count -
           queue->used;
}


/* Treat NULL as empty and otherwise test the unsynchronized used count. */
bool
__nxt_internal_queue_is_empty(
        const nxt_queue_t *queue)
{
    return (queue == NULL) ||
           (queue->used == 0);
}


/* Treat NULL as not full and otherwise compare occupancy with capacity. */
bool
__nxt_internal_queue_is_full(
        const nxt_queue_t *queue)
{
    return (queue != NULL) &&
           (queue->used >= queue->item_count);
}


#if NXT_QUEUE_ENABLE_STATS

/* Return queue-owned statistics directly without object validation. */
const nxt_queue_stats_t *
__nxt_internal_queue_get_stats(
        const nxt_queue_t *queue)
{

    if(queue == NULL) {
        return NULL;
    }

    return &queue->stats;
}

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
