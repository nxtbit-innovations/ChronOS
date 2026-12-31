/******************************************************************************
 * @file    nxt_stream_buffer.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Static byte-oriented circular stream-buffer interface.
 *
 * @details
 * Public task services are declared in nxt_api.h; include that header to call
 * this component through the validated user API.
 *
 * A stream buffer provides a byte-oriented FIFO communication mechanism
 * between a producer and a consumer.
 *
 * Unlike a message queue, a stream buffer does not preserve message
 * boundaries. Data is stored and retrieved as a continuous byte stream.
 *
 * Caller-provided storage is managed as a circular byte FIFO with explicit
 * occupancy. Transfers are immediate and may be partial; timeout arguments are
 * required to be NXT_NO_WAIT. The implementation allocates no memory and preserves no
 * message boundaries.
 *
 * For example:
 *
 *      send("ABC", 3);
 *      send("DEF", 3);
 *
 * results in the stream:
 *
 *      A B C D E F
 *
 * A consumer may receive any number of currently available bytes.
 *
 * @note
 * The intended model is one producer and one consumer, but count is modified by
 * both sides under the same kernel critical section.
 *
 * @warning
 * Public operations require Thread mode with interrupts enabled. Backends
 * protect metadata and transfers with critical sections. The header is registered
 * for identity and access validation; bound transfer size for interrupt latency.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_STREAM_BUFFER_H
#define NXT_STREAM_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nxt_object.h"

/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/**
 * @brief Stream buffer feature enable.
 *
 * This macro may be overridden by the build configuration.
 * @note The declarations and implementation are not conditionally guarded by
 * this value in the current component.
 */
#ifndef NXT_CONFIG_STREAM_BUFFER
#define NXT_CONFIG_STREAM_BUFFER 1
#endif

/** @brief Requests an immediate, non-blocking transfer. */
#ifndef NXT_NO_WAIT
#define NXT_NO_WAIT       (0U)
#endif

/** @brief Reserved sentinel for an indefinite wait. */
#ifndef NXT_WAIT_FOREVER
#define NXT_WAIT_FOREVER  (UINT32_MAX)
#endif

/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/**
 * @brief Stream buffer status.
 *
 * @note Only OK and INVALID are returned by current status-returning APIs. The
 * remaining values are reserved for future blocking and state reporting.
 */
typedef enum
{
    NXT_STREAM_BUFFER_OK = 0, /**< Initialization or reset succeeded. */
    NXT_STREAM_BUFFER_ERROR, /**< Reserved generic error. */
    NXT_STREAM_BUFFER_INVALID, /**< Invalid object or initialization argument. */
    NXT_STREAM_BUFFER_FULL, /**< Reserved full-buffer result. */
    NXT_STREAM_BUFFER_EMPTY, /**< Reserved empty-buffer result. */
    NXT_STREAM_BUFFER_TIMEOUT, /**< Reserved timeout result. */
    NXT_STREAM_BUFFER_RESET /**< Reserved reset/wakeup result. */

} nxt_stream_buffer_status_t;


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Stream buffer object.
 *
 * The stream buffer is a circular byte FIFO.
 *
 * The intended ownership model assigns write_index to one producer and
 * read_index to one consumer. Shared count updates are serialized by the backend.
 *
 * @warning Fields are public for static allocation but must not be modified by
 * callers after initialization.
 */
typedef struct
{
    nxt_object_header_t object; /**< Registered stream identity and access metadata. */

    uint8_t *buffer; /**< Caller-owned backing storage. */

    size_t capacity; /**< Total number of storage bytes. */

    size_t read_index; /**< Index of the next byte to receive. */

    size_t write_index; /**< Index of the next byte to send. */

    size_t count; /**< Number of readable bytes currently stored. */

} nxt_stream_buffer_t;


/*==============================================================================
 *                       PRIVATE COMPONENT IMPLEMENTATION
 *============================================================================*/

/**
 * @note These privileged backends are for validated kernel callers. Public
 *       task code includes nxt_api.h for service declarations and wrappers.
 */

/** @brief Initialize and register an empty byte stream. */
nxt_stream_buffer_status_t __nxt_internal_stream_buffer_init(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
);

/** @brief Reset a stream buffer. */
nxt_stream_buffer_status_t __nxt_internal_stream_buffer_reset(
    nxt_stream_buffer_t *stream
);

/** @brief Send bytes into a stream buffer. */
size_t __nxt_internal_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout
);

/** @brief Receive bytes from a stream buffer. */
size_t __nxt_internal_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout
);

/** @brief Return the number of bytes currently available. */
size_t __nxt_internal_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream
);

/** @brief Return the number of free bytes. */
size_t __nxt_internal_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream
);

/** @brief Return the total capacity. */
size_t __nxt_internal_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream
);

/** @brief Check whether the stream buffer is empty. */
bool __nxt_internal_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream
);

/** @brief Check whether the stream buffer is full. */
bool __nxt_internal_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_STREAM_BUFFER_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
