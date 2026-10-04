/******************************************************************************
 * @file    nxt_stream_buffer.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Static byte-oriented circular stream-buffer interface.
 *
 * @details
 * A stream buffer provides a byte-oriented FIFO communication mechanism
 * between a producer and a consumer.
 *
 * Unlike a message queue, a stream buffer does not preserve message
 * boundaries. Data is stored and retrieved as a continuous byte stream.
 *
 * Caller-provided storage is managed as a circular byte FIFO with explicit
 * occupancy. Transfers are immediate and may be partial; timeout arguments are
 * currently ignored. The implementation allocates no memory and preserves no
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
 * both sides without atomics or memory barriers.
 *
 * @warning
 * External synchronization is required for concurrent task or interrupt use.
 * The repository defines nxt_object_header_t but not the nxt_object_t member
 * type used by nxt_stream_buffer_t, so integration requires a compatible type
 * definition outside this component.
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
 * read_index to one consumer. Both sides also update count, so this layout alone
 * does not make concurrent access data-race safe.
 *
 * @warning Fields are public for static allocation but must not be modified by
 * callers after initialization.
 */
typedef struct
{
    nxt_object_t object; /**< Zeroed placeholder for common object metadata. */

    uint8_t *buffer; /**< Caller-owned backing storage. */

    size_t capacity; /**< Total number of storage bytes. */

    size_t read_index; /**< Index of the next byte to receive. */

    size_t write_index; /**< Index of the next byte to send. */

    size_t count; /**< Number of readable bytes currently stored. */

} nxt_stream_buffer_t;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initialize a stream buffer.
 *
 * @param[out] stream       Stream-buffer object to initialize.
 * @param[in]  storage      Caller-provided writable byte storage.
 * @param[in]  storage_size Nonzero storage capacity in bytes.
 *
 * @retval NXT_STREAM_BUFFER_OK Object was zeroed and initialized empty.
 * @retval NXT_STREAM_BUFFER_INVALID A pointer is NULL or size is zero.
 *
 * @note The complete control block, including object metadata, is cleared. No
 * generic object initialization or registration occurs and storage bytes are
 * not erased.
 * @pre @p storage must remain valid for the entire stream-buffer lifetime.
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
 * @param[in,out] stream Stream buffer to reset.
 *
 * @retval NXT_STREAM_BUFFER_OK Indices and count were reset to zero.
 * @retval NXT_STREAM_BUFFER_INVALID Basic pointer/capacity validation failed.
 * @note Backing storage bytes and object-placeholder bytes are not modified.
 */
nxt_stream_buffer_status_t
nxt_stream_buffer_reset(
    nxt_stream_buffer_t *stream
);


/**
 * @brief Send bytes into a stream buffer.
 *
 * The operation copies up to @p size bytes into the stream buffer.
 *
 * Partial transfers are permitted.
 *
 * @param[in,out] stream  Destination stream buffer.
 * @param[in]     data    Source containing at least @p size readable bytes.
 * @param[in]     size    Requested byte count.
 * @param[in]     timeout Ignored timeout value.
 *
 * @return Number of bytes copied, limited by current free space; 0U for an
 * invalid argument, zero request, or full buffer.
 * @warning @p data must not overlap the backing storage passed to init.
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
 * @param[in,out] stream  Source stream buffer.
 * @param[out]    data    Destination with space for at least @p size bytes.
 * @param[in]     size    Maximum requested byte count.
 * @param[in]     timeout Ignored timeout value.
 *
 * @return Number of bytes copied, limited by current occupancy; 0U for an
 * invalid argument, zero request, or empty buffer.
 * @warning @p data must not overlap the stream's backing storage.
 */
size_t
nxt_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout
);


/**
 * @brief Return the number of bytes currently available.
 *
 * @param[in] stream Stream buffer to query.
 *
 * @return Stored byte count, or 0U when basic validation fails.
 * @warning The function does not validate index or count invariants.
 */
size_t
nxt_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Return the number of free bytes.
 *
 * @param[in] stream Stream buffer to query.
 *
 * @return capacity minus count, or 0U when basic validation fails.
 * @warning A corrupted count greater than capacity causes unsigned underflow.
 */
size_t
nxt_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Return the total capacity.
 *
 * @param[in] stream Stream buffer to query.
 *
 * @return Buffer capacity in bytes, or 0U when basic validation fails.
 */
size_t
nxt_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Check whether the stream buffer is empty.
 *
 * @param[in] stream Stream buffer to query.
 *
 * @retval true Basic validation fails or count is zero.
 * @retval false At least one byte is reported as stored.
 */
bool
nxt_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream
);


/**
 * @brief Check whether the stream buffer is full.
 *
 * @param[in] stream Stream buffer to query.
 *
 * @retval true count equals capacity.
 * @retval false Basic validation fails or free space remains.
 */
bool
nxt_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_STREAM_BUFFER_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
