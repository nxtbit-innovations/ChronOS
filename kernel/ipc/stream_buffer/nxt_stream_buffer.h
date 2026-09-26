/**
 * ============================================================================
 * @file    nxt_stream_buffer.h
 * @author  NxtCore-SRT
 * @brief   NxtCore stream buffer interface.
 *
 * @details
 * A stream buffer provides a byte-oriented FIFO communication mechanism
 * between a producer and a consumer.
 *
 * Unlike a message queue, a stream buffer does not preserve message
 * boundaries. Data is stored and retrieved as a continuous byte stream.
 *
 * Design:
 *  - Static storage supplied by the caller
 *  - No dynamic memory allocation
 *  - Circular/ring-buffer storage
 *  - Single-producer / single-consumer model
 *  - Partial send and receive supported
 *  - Non-blocking operations supported
 *  - Timeout fields reserved for kernel blocking integration
 *
 * Typical applications:
 *  - UART RX/TX
 *  - Serial protocols
 *  - Logging
 *  - DMA data streams
 *  - Producer/consumer byte streams
 *
 * Important:
 *  This object does not define message boundaries.
 *
 *  For example:
 *
 *      send("ABC", 3);
 *      send("DEF", 3);
 *
 *  results in the stream:
 *
 *      A B C D E F
 *
 *  A consumer may receive any number of currently available bytes.
 *
 * ============================================================================
 */

#ifndef NXT_STREAM_BUFFER_H
#define NXT_STREAM_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nxt_object.h"

/* ============================================================================
 * Configuration
 * ============================================================================
 */

/**
 * @brief Stream buffer feature enable.
 *
 * This macro may be overridden by the build configuration.
 */
#ifndef NXT_CONFIG_STREAM_BUFFER
#define NXT_CONFIG_STREAM_BUFFER 1
#endif

/* ============================================================================
 * Timeout definitions
 * ============================================================================
 *
 * Keep these compatible with the timeout conventions already used by NxtCore.
 */

#ifndef NXT_NO_WAIT
#define NXT_NO_WAIT       (0U)
#endif

#ifndef NXT_WAIT_FOREVER
#define NXT_WAIT_FOREVER  (UINT32_MAX)
#endif

/* ============================================================================
 * Types
 * ============================================================================
 */

/**
 * @brief Stream buffer status.
 *
 * The project-wide NxtCore status type should eventually be used here if
 * the common status header is already available.
 */
typedef enum
{
    NXT_STREAM_BUFFER_OK = 0,
    NXT_STREAM_BUFFER_ERROR,
    NXT_STREAM_BUFFER_INVALID,
    NXT_STREAM_BUFFER_FULL,
    NXT_STREAM_BUFFER_EMPTY,
    NXT_STREAM_BUFFER_TIMEOUT,
    NXT_STREAM_BUFFER_RESET

} nxt_stream_buffer_status_t;


/**
 * @brief Stream buffer object.
 *
 * The stream buffer is a circular byte FIFO.
 *
 * Ownership model:
 *
 *  - Producer owns write_index.
 *  - Consumer owns read_index.
 *
 * The V1 implementation assumes one producer and one consumer.
 */
typedef struct
{
    /**
     * @brief Common NxtCore kernel object header.
     */
    nxt_object_t object;

    /**
     * @brief Backing storage supplied by the caller.
     */
    uint8_t *buffer;

    /**
     * @brief Total capacity of the backing storage.
     */
    size_t capacity;

    /**
     * @brief Read position.
     */
    size_t read_index;

    /**
     * @brief Write position.
     */
    size_t write_index;

    /**
     * @brief Number of bytes currently stored.
     *
     * This is maintained explicitly so that the full and empty states
     * are unambiguous.
     */
    size_t count;

} nxt_stream_buffer_t;


/* ============================================================================
 * Initialization
 * ============================================================================
 */

/**
 * @brief Initialize a stream buffer.
 *
 * @param stream         Stream buffer object.
 * @param storage        Caller-provided byte storage.
 * @param storage_size   Size of the storage in bytes.
 *
 * @return
 *      NXT_STREAM_BUFFER_OK       Initialization successful.
 *      NXT_STREAM_BUFFER_INVALID  Invalid argument.
 */
nxt_stream_buffer_status_t
nxt_stream_buffer_init(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
);


/**
 * @brief Reset a stream buffer.
 *
 * All buffered data is discarded.
 *
 * @param stream Stream buffer object.
 *
 * @return
 *      NXT_STREAM_BUFFER_OK
 *      NXT_STREAM_BUFFER_INVALID
 */
nxt_stream_buffer_status_t
nxt_stream_buffer_reset(
    nxt_stream_buffer_t *stream
);


/* ============================================================================
 * Send / Receive
 * ============================================================================
 */

/**
 * @brief Send bytes into a stream buffer.
 *
 * The operation copies up to @p size bytes into the stream buffer.
 *
 * Partial transfers are permitted.
 *
 * For the initial non-blocking implementation:
 *
 *      timeout == NXT_NO_WAIT
 *
 * performs an immediate transfer.
 *
 * Blocking timeout handling will be integrated with the NxtCore wait
 * infrastructure.
 *
 * @param stream   Stream buffer object.
 * @param data     Source byte buffer.
 * @param size     Number of bytes requested.
 * @param timeout  Maximum wait time.
 *
 * @return
 *      Number of bytes actually written.
 */
size_t
nxt_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout
);


/**
 * @brief Receive bytes from a stream buffer.
 *
 * The operation copies up to @p size bytes from the stream buffer.
 *
 * Partial transfers are permitted.
 *
 * @param stream   Stream buffer object.
 * @param data     Destination byte buffer.
 * @param size     Maximum number of bytes requested.
 * @param timeout  Maximum wait time.
 *
 * @return
 *      Number of bytes actually read.
 */
size_t
nxt_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout
);


/* ============================================================================
 * State / Capacity
 * ============================================================================
 */

/**
 * @brief Return the number of bytes currently available.
 *
 * @param stream Stream buffer object.
 *
 * @return Number of readable bytes.
 */
size_t
nxt_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Return the number of free bytes.
 *
 * @param stream Stream buffer object.
 *
 * @return Number of writable bytes.
 */
size_t
nxt_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Return the total capacity.
 *
 * @param stream Stream buffer object.
 *
 * @return Buffer capacity in bytes.
 */
size_t
nxt_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Check whether the stream buffer is empty.
 *
 * @param stream Stream buffer object.
 *
 * @return true if empty, otherwise false.
 */
bool
nxt_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Check whether the stream buffer is full.
 *
 * @param stream Stream buffer object.
 *
 * @return true if full, otherwise false.
 */
bool
nxt_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_STREAM_BUFFER_H */
