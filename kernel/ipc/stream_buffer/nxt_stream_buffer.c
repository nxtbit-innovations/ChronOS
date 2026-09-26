/**
 * ============================================================================
 * @file    nxt_stream_buffer.c
 * @author  NxtCore-SRT
 * @brief   NxtCore stream buffer implementation.
 *
 * @details
 * Implements a byte-oriented circular FIFO for NxtCore-SRT.
 *
 * Design:
 *  - Static caller-provided storage
 *  - No dynamic allocation
 *  - Single-producer / single-consumer
 *  - Partial send and receive
 *  - Explicit byte count
 *  - Circular index wrapping
 *
 * Blocking integration:
 *
 * The current implementation keeps the data-path independent from the
 * scheduler. NxtCore task blocking/wakeup should be integrated through the
 * common wait infrastructure rather than implemented locally in this module.
 *
 * ============================================================================
 */

#include "nxt_stream_buffer.h"

#include <string.h>


/* ============================================================================
 * Private helpers
 * ============================================================================
 */

/**
 * @brief Advance a circular buffer index.
 *
 * @param index     Current index.
 * @param capacity  Buffer capacity.
 *
 * @return Advanced index.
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
 * @brief Validate a stream buffer object.
 *
 * @param stream Stream buffer object.
 *
 * @return true if valid.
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

    if (stream->capacity == 0U)
    {
        return false;
    }

    return true;
}


/* ============================================================================
 * Initialization
 * ============================================================================
 */

nxt_stream_buffer_status_t
nxt_stream_buffer_init(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
)
{
    if ((stream == NULL) ||
        (storage == NULL) ||
        (storage_size == 0U))
    {
        return NXT_STREAM_BUFFER_INVALID;
    }

    /*
     * Initialize the common NxtCore object header.
     *
     * The exact object-header initialization should be connected to the
     * project's common object initialization routine once that API is fixed.
     *
     * For now, clear the object header before assigning stream state.
     */
    memset(stream, 0, sizeof(*stream));

    stream->buffer = storage;
    stream->capacity = storage_size;
    stream->read_index = 0U;
    stream->write_index = 0U;
    stream->count = 0U;

    return NXT_STREAM_BUFFER_OK;
}


/* ============================================================================
 * Reset
 * ============================================================================
 */

nxt_stream_buffer_status_t
nxt_stream_buffer_reset(
    nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return NXT_STREAM_BUFFER_INVALID;
    }

    stream->read_index = 0U;
    stream->write_index = 0U;
    stream->count = 0U;

    return NXT_STREAM_BUFFER_OK;
}


/* ============================================================================
 * Send
 * ============================================================================
 */

size_t
nxt_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout
)
{
    const uint8_t *source;
    size_t bytes_to_write;
    size_t first_part;
    size_t second_part;

    /*
     * V1 data-path implementation.
     *
     * timeout is intentionally unused until the stream buffer is connected
     * to the NxtCore wait/scheduler infrastructure.
     */
    (void)timeout;

    if (!nxt_stream_buffer_is_valid(stream))
    {
        return 0U;
    }

    if ((data == NULL) || (size == 0U))
    {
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

    return bytes_to_write;
}


/* ============================================================================
 * Receive
 * ============================================================================
 */

size_t
nxt_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout
)
{
    uint8_t *destination;
    size_t bytes_to_read;
    size_t first_part;
    size_t second_part;

    /*
     * V1 data-path implementation.
     *
     * timeout is intentionally unused until the stream buffer is connected
     * to the NxtCore wait/scheduler infrastructure.
     */
    (void)timeout;

    if (!nxt_stream_buffer_is_valid(stream))
    {
        return 0U;
    }

    if ((data == NULL) || (size == 0U))
    {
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

    return bytes_to_read;
}


/* ============================================================================
 * State / Capacity
 * ============================================================================
 */

size_t
nxt_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return 0U;
    }

    return stream->count;
}


size_t
nxt_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return 0U;
    }

    return stream->capacity - stream->count;
}


size_t
nxt_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return 0U;
    }

    return stream->capacity;
}


bool
nxt_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return true;
    }

    return (stream->count == 0U);
}


bool
nxt_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream
)
{
    if (!nxt_stream_buffer_is_valid(stream))
    {
        return false;
    }

    return (stream->count == stream->capacity);
}
