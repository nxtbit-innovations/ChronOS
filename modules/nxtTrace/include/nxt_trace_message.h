/******************************************************************************
 * @file    nxt_trace_message.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 * @brief   Transport-independent NxTrace message protocol definitions.
 *
 * @details
 * Defines the fixed-size message header, message classifications, processing
 * results, and flexible-array container exchanged between a target and host.
 * Payload interpretation is selected by the message type.
 *
 * @note
 * Multi-byte fields use the target's native representation; this header does
 * not specify byte-order conversion or serialization.
 *
 * @warning
 * Validate magic, version, payload length, and available storage before
 * accessing a received payload. The flexible-array container has no storage
 * for payload bytes unless the allocation explicitly includes them.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TRACE_MESSAGE_H
#define NXT_TRACE_MESSAGE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
* Message Configuration
* ============================================================================ */
/** @brief Protocol signature corresponding to the ASCII bytes "NXTM". */
#define NXT_TRACE_MESSAGE_MAGIC          (0x4E58544DU) /* "NXTM" */

/** @brief Current NxTrace message protocol version. */
#define NXT_TRACE_MESSAGE_VERSION        (1U)

/** @brief Maximum payload size supported by the message layer, in bytes. */
#define NXT_TRACE_MESSAGE_MAX_PAYLOAD    (256U)

/** @brief Required message alignment, in bytes. */
#define NXT_TRACE_MESSAGE_ALIGNMENT      (4U)

/* ============================================================================
* Message Flags
* ============================================================================
*/

/** @brief Bit flags describing message direction and response framing. */
typedef enum
{
    NXT_TRACE_MESSAGE_FLAG_NONE = 0U, /**< No special message property. */
    NXT_TRACE_MESSAGE_FLAG_REQUEST = (1U << 0), /**< Response requested. */
    NXT_TRACE_MESSAGE_FLAG_RESPONSE = (1U << 1), /**< Response message. */
    NXT_TRACE_MESSAGE_FLAG_ERROR = (1U << 2), /**< Error-bearing response. */
    NXT_TRACE_MESSAGE_FLAG_EVENT = (1U << 3), /**< Unsolicited notification. */
    NXT_TRACE_MESSAGE_FLAG_MORE = (1U << 4) /**< More response messages follow. */
} nxt_trace_message_flags_t;

/* ============================================================================
* Message Types
* ============================================================================
*/

/** @brief Payload classifications carried by NxTrace messages. */
typedef enum
{
    NXT_TRACE_MESSAGE_NONE = 0U, /**< Invalid or unused message. */

    /* Command messages */
    NXT_TRACE_MESSAGE_COMMAND = 1U, /**< Generic trace command. */
    NXT_TRACE_MESSAGE_COMMAND_RESPONSE = 2U, /**< Generic command response. */

    /* Test framework */
    NXT_TRACE_MESSAGE_TEST_COMMAND = 10U, /**< NxtTest command. */
    NXT_TRACE_MESSAGE_TEST_RESPONSE = 11U, /**< NxtTest response or data. */

    /* Trace events */
    NXT_TRACE_MESSAGE_EVENT = 20U, /**< Generic trace event. */
    NXT_TRACE_MESSAGE_TASK_EVENT = 21U, /**< Task-related event. */
    NXT_TRACE_MESSAGE_ISR_EVENT = 22U, /**< Interrupt-related event. */

    /* Runtime information */
    NXT_TRACE_MESSAGE_TASK_INFO = 30U, /**< Task information payload. */
    NXT_TRACE_MESSAGE_OBJECT_INFO = 31U, /**< Kernel object-header payload. */
    NXT_TRACE_MESSAGE_CPU_STATS = 32U, /**< CPU statistics payload. */
    NXT_TRACE_MESSAGE_MEMORY_INFO = 33U, /**< Memory information payload. */

    /* User-defined messages */
    NXT_TRACE_MESSAGE_USER = 0x8000U /**< Base value for user-defined messages. */

} nxt_trace_message_type_t;

/* ============================================================================
* Message Result Codes
* ============================================================================
*/

/** @brief Result codes produced while validating or processing a message. */
typedef enum
{
    NXT_TRACE_MESSAGE_OK = 0, /**< Operation completed successfully. */
    NXT_TRACE_MESSAGE_ERROR = -1, /**< Generic processing failure. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_TYPE = -2, /**< Unknown message type. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_LENGTH = -3, /**< Invalid message length. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_PAYLOAD = -4, /**< Invalid payload. */
    NXT_TRACE_MESSAGE_ERROR_UNSUPPORTED_VERSION = -5, /**< Unsupported version. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_SEQUENCE = -6, /**< Invalid sequence. */
    NXT_TRACE_MESSAGE_ERROR_BUSY = -7, /**< Target is busy. */
    NXT_TRACE_MESSAGE_ERROR_PERMISSION = -8 /**< Operation is not permitted. */

} nxt_trace_message_result_t;

/* ============================================================================
* Message Header
* ============================================================================
*/

/** @brief Fixed-size header placed before an optional message payload. */
typedef struct
{
    uint32_t magic; /**< NXT_TRACE_MESSAGE_MAGIC. */
    uint16_t version; /**< NXT_TRACE_MESSAGE_VERSION. */
    uint16_t type; /**< Value from nxt_trace_message_type_t. */
    uint32_t flags; /**< Bitwise combination of nxt_trace_message_flags_t. */
    uint32_t sequence; /**< Host-supplied correlation sequence. */
    uint32_t payload_length; /**< Number of payload bytes following the header. */
    uint32_t reserved; /**< Reserved for future use; transmit as zero. */

} nxt_trace_message_header_t;

/* ============================================================================
* Generic Message
* ============================================================================
*/

/**
 * @brief In-memory container for a header followed by variable payload data.
 *
 * @note Allocate sizeof(nxt_trace_message_t) plus the required payload bytes.
 *       This flexible-array type must not be embedded in another structure.
 */
typedef struct
{
    nxt_trace_message_header_t header; /**< Message metadata. */
    uint8_t payload[]; /**< Variable-length payload bytes. */

} nxt_trace_message_t;

#ifdef __cplusplus
}
#endif

#endif /* NXT_TRACE_MESSAGE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
