/******************************************************************************
 * @file    nxt_stream_buffer.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Static circular byte-stream implementation.
 *
 * @details
 * Implements immediate partial send and receive operations over caller-owned
 * storage. Transfers are split into at most two memcpy calls when they cross
 * the physical end of the ring, and explicit occupancy distinguishes full from
 * empty when read_index equals write_index.
 *
 * @note
 * Transfers require NXT_NO_WAIT. This component has no scheduler wait-list or
 * wakeup integration; unsupported blocking requests return zero bytes.
 *
 * @warning
 * Kernel critical sections protect indices, count and storage copies.
 * Keep transfer sizes bounded to meet interrupt-latency requirements.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_stream_buffer.h"
#include "nxt_kernel.h"
#include "nxt_object.h"
#include "nxt_trace.h"

#include <string.h>


/*==============================================================================
 *                          PRIVATE FUNCTIONS
 *============================================================================*/

/**
 * @brief Advance a circular buffer index.
 *
 * @param[in] index    Current index.
 * @param[in] capacity Nonzero buffer capacity.
 *
 * @return Incremented index, wrapped to zero at @p capacity.
 * @note This helper is currently unused by the bulk-transfer implementation.
 */
static size_t
nxt_stream_buffer_advance_index(
    size_t index,
    size_t capacity
)
{
    index++;

    if (index >= capacity)
    {
        index = 0U;
    }

    return index;
}


/**
 * @brief Performs basic stream-buffer pointer and capacity validation.
 *
 * @param[in] stream Stream buffer to inspect.
 *
 * @retval true Object, backing pointer, and nonzero capacity are present.
 * @retval false A required pointer is NULL or capacity is zero.
 * @note Checks backing storage, capacity, occupancy and ring-index bounds.
 * Object identity and registration are checked by the public syscall path.
 */
static bool
nxt_stream_buffer_is_valid(
    const nxt_stream_buffer_t *stream
)
{
    if (stream == NULL)
    {
        return false;
    }

    if (stream->buffer == NULL)
    {
        return false;
    }

    if (stream->capacity == 0U || stream->count > stream->capacity ||
        stream->read_index >= stream->capacity ||
        stream->write_index >= stream->capacity ||
        nxt_object_is_valid(&stream->object, NXT_OBJECT_STREAM_BUFFER) != NXT_KERNEL_OK)
    {
        return false;
    }

    return true;
}


/*==============================================================================
 *                          PUBLIC FUNCTIONS
 *============================================================================*/

/* Clear the control block and attach caller-owned storage as an empty ring. */
nxt_stream_buffer_status_t
__nxt_internal_stream_buffer_init(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if ((stream == NULL) ||
        (storage == NULL) ||
        (storage_size == 0U))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_STREAM_BUFFER_INVALID;
    }

    if (nxt_object_is_registered(&stream->object)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_STREAM_BUFFER_INVALID;
    }
    memset(stream, 0, sizeof(*stream));

    if (nxt_object_init(
            &stream->object,
            NXT_OBJECT_STREAM_BUFFER,
            NXT_PRIV_KERNEL,
            NXT_PERM_NONE,
            NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC) != NXT_KERNEL_OK)
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_STREAM_BUFFER_INVALID;
    }

    stream->buffer = storage;
    stream->capacity = storage_size;
    stream->read_index = 0U;
    stream->write_index = 0U;
    stream->count = 0U;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_STREAM_BUFFER_INIT,
        &stream->object,
        (uint32_t)storage_size,
        0U);

    if (nxt_object_register(&stream->object) != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_STREAM_BUFFER_INVALID;
    }
    nxt_kernel_exit_critical(irq_state);
    return NXT_STREAM_BUFFER_OK;
}


/* Discard logical contents without erasing caller-owned storage bytes. */
nxt_stream_buffer_status_t
__nxt_internal_stream_buffer_reset(
    nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_STREAM_BUFFER_INVALID;
    }

    stream->read_index = 0U;
    stream->write_index = 0U;
    stream->count = 0U;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_STREAM_BUFFER_RESET,
        &stream->object,
        NXT_STREAM_BUFFER_OK,
        0U);

    nxt_kernel_exit_critical(irq_state);
    return NXT_STREAM_BUFFER_OK;
}


/* Copy as many requested bytes as current free capacity permits. */
size_t
__nxt_internal_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    const uint8_t *source;
    size_t bytes_to_write;
    size_t first_part;
    size_t second_part;

    /* Blocking integration is absent, so every timeout value behaves alike. */
    if (timeout != NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    if ((data == NULL) || (size == 0U))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    /*
     * Determine how much data can be written immediately.
     *
     * Partial writes are valid stream-buffer behavior.
     */
    bytes_to_write = stream->capacity - stream->count;

    if (size < bytes_to_write)
    {
        bytes_to_write = size;
    }

    if (bytes_to_write == 0U)
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    source = (const uint8_t *)data;

    /*
     * The write can cross the end of the circular storage.
     *
     * Example:
     *
     *      [A][B][C][D][E][F][ ][ ]
     *                      ^
     *                    write
     *
     * A new write may continue at index zero.
     */

    first_part = stream->capacity - stream->write_index;

    if (first_part > bytes_to_write)
    {
        first_part = bytes_to_write;
    }

    memcpy(
        &stream->buffer[stream->write_index],
        source,
        first_part
    );

    second_part = bytes_to_write - first_part;

    if (second_part > 0U)
    {
        memcpy(
            &stream->buffer[0U],
            &source[first_part],
            second_part
        );
    }

    /*
     * Advance write index.
     *
     * Because the operation may wrap, calculate directly instead of
     * advancing byte-by-byte.
     */
    stream->write_index =
        (stream->write_index + bytes_to_write) %
        stream->capacity;

    stream->count += bytes_to_write;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_STREAM_BUFFER_SEND,
        &stream->object,
        (uint32_t)bytes_to_write,
        (uint32_t)stream->count);

    nxt_kernel_exit_critical(irq_state);
    return bytes_to_write;
}


/* Copy as many requested bytes as current occupancy permits. */
size_t
__nxt_internal_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    uint8_t *destination;
    size_t bytes_to_read;
    size_t first_part;
    size_t second_part;

    /* Blocking integration is absent, so every timeout value behaves alike. */
    if (timeout != NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    if ((data == NULL) || (size == 0U))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    /*
     * Determine how many bytes can be read immediately.
     *
     * Partial reads are valid.
     */
    bytes_to_read = stream->count;

    if (size < bytes_to_read)
    {
        bytes_to_read = size;
    }

    if (bytes_to_read == 0U)
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    destination = (uint8_t *)data;

    /*
     * Handle wrap-around.
     */
    first_part = stream->capacity - stream->read_index;

    if (first_part > bytes_to_read)
    {
        first_part = bytes_to_read;
    }

    memcpy(
        destination,
        &stream->buffer[stream->read_index],
        first_part
    );

    second_part = bytes_to_read - first_part;

    if (second_part > 0U)
    {
        memcpy(
            &destination[first_part],
            &stream->buffer[0U],
            second_part
        );
    }

    /*
     * Advance read index.
     */
    stream->read_index =
        (stream->read_index + bytes_to_read) %
        stream->capacity;

    stream->count -= bytes_to_read;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_STREAM_BUFFER_RECEIVE,
        &stream->object,
        (uint32_t)bytes_to_read,
        (uint32_t)stream->count);

    nxt_kernel_exit_critical(irq_state);
    return bytes_to_read;
}


/* Return occupancy, mapping every basic validation failure to zero. */
size_t
__nxt_internal_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    size_t snapshot = stream->count;
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}


/* Return remaining capacity, mapping validation failure to zero. */
size_t
__nxt_internal_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    size_t snapshot = stream->capacity - stream->count;
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}


/* Return configured capacity, mapping validation failure to zero. */
size_t
__nxt_internal_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return 0U;
    }

    size_t snapshot = stream->capacity;
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}


/* Treat every invalid object as empty. */
bool
__nxt_internal_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return true;
    }

    bool snapshot = (stream->count == 0U);
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}


/* Treat every invalid object as not full. */
bool
__nxt_internal_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    if (!nxt_stream_buffer_is_valid(stream))
    {
        nxt_kernel_exit_critical(irq_state);
        return false;
    }

    bool snapshot = (stream->count == stream->capacity);
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
