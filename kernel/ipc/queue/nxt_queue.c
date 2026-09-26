/******************************************************************************
 * @file    nxt_queue.c
 * @author  NxtCore-SRT
 * @brief   Fixed-size FIFO queue implementation.
 *
 * Features:
 *  - Static memory allocation
 *  - Circular buffer implementation
 *  - FIFO message ordering
 *  - Runtime statistics
 *  - Object validation
 *  - Wait-list support preparation
 *
 ******************************************************************************/

#include "nxt_queue.h"
#include "nxt_kernel.h"

#include <string.h>

/*==============================================================================
 * Internal Helpers
 *============================================================================*/

/**
 * @brief Advance circular buffer index.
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
 * @brief Validate queue object.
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
 * Create
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_create(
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

    /* Initialize kernel object */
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


    /* Initialize queue storage */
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

    /* Initialize waiting lists. */
    nxt_list_init(&queue->send_wait_list);
    nxt_list_init(&queue->receive_wait_list);

    status = nxt_object_register(&queue->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    return NXT_KERNEL_OK;
}


/*==============================================================================
 * Destroy
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_destroy(
        nxt_queue_t *queue)
{

    nxt_kernel_status_t status;

    status = nxt_queue_validate(queue);

    if(status != NXT_KERNEL_OK) {
        return status;
    }

    /* Mark object as deleted. */
    return nxt_object_destroy(&queue->obj_header);
}


/*==============================================================================
 * Send
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_send(
        nxt_queue_t *queue,
        const void *item,
        uint32_t timeout)
{

    (void)timeout;

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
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
        return NXT_KERNEL_QUEUE_FULL;
    }

    /* Copy item into queue storage. */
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

    return NXT_KERNEL_OK;
}


/*==============================================================================
 * Receive
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_receive(
        nxt_queue_t *queue,
        void *item,
        uint32_t timeout)
{

    (void)timeout;

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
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
        return NXT_KERNEL_QUEUE_EMPTY;
    }

    /* Copy item from queue. */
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

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Peek
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_peek(
        const nxt_queue_t *queue,
        void *item)
{

    if(item == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        return status;
    }

    if(queue->used == 0) {
        return NXT_KERNEL_QUEUE_EMPTY;
    }

    memcpy(
        item,
        &queue->buffer[
            queue->head * queue->item_size],
        queue->item_size);

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Reset
 *============================================================================*/
nxt_kernel_status_t
nxt_queue_reset(
        nxt_queue_t *queue)
{

    nxt_kernel_status_t status;

    status = nxt_queue_validate(queue);
    if(status != NXT_KERNEL_OK) {
        return status;
    }

    queue->head = 0;
    queue->tail = 0;
    queue->used = 0;

    return NXT_KERNEL_OK;
}

/*==============================================================================
 * Information APIs
 *============================================================================*/
uint32_t
nxt_queue_get_count(
        const nxt_queue_t *queue)
{
    if(queue == NULL) {
        return 0;
    }

    return queue->used;
}

uint32_t
nxt_queue_get_free(
        const nxt_queue_t *queue)
{
    if(queue == NULL) {
        return 0;
    }


    return queue->item_count -
           queue->used;
}


bool
nxt_queue_is_empty(
        const nxt_queue_t *queue)
{
    return (queue == NULL) ||
           (queue->used == 0);
}


bool
nxt_queue_is_full(
        const nxt_queue_t *queue)
{
    return (queue != NULL) &&
           (queue->used >= queue->item_count);
}


#if NXT_QUEUE_ENABLE_STATS

const nxt_queue_stats_t *
nxt_queue_get_stats(
        const nxt_queue_t *queue)
{

    if(queue == NULL) {
        return NULL;
    }

    return &queue->stats;
}

#endif
