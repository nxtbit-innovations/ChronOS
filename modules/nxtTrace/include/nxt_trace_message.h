/******************************************************************************

* @file    nxt_trace_message.h
* @author  NxtCore-SRT
*
* @brief   NxTrace message and packet definitions.
*
* This file defines the logical messages exchanged between the NxTrace
* target and host.
*
* IMPORTANT:
* * This file is transport independent.
* * It must not contain RTT-specific structures.
* * It must not contain debugger-specific structures.
* * Messages are carried by a transport such as RTT.
*
* The message header is fixed size. Payload interpretation depends on
* the message type.
*
* Design goals:
* * Transport independent
* * Version extensible
* * Explicit message type
* * Explicit payload length
* * 32-bit aligned
* * Suitable for zero-copy parsing
* * Suitable for debugger communication
* * Forward compatible
*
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
/*  Message protocol magic. */
#define NXT_TRACE_MESSAGE_MAGIC          (0x4E58544DU) /* "NXTM" */

/* Current message protocol version. */
#define NXT_TRACE_MESSAGE_VERSION        (1U)

/* Maximum payload size supported by the message layer. */
#define NXT_TRACE_MESSAGE_MAX_PAYLOAD    (256U)

/* Message alignment. */
#define NXT_TRACE_MESSAGE_ALIGNMENT      (4U)

/* ============================================================================
* Message Flags
* ============================================================================
*/

/* Message flags. */
typedef enum
{
    /* No special properties. */
    NXT_TRACE_MESSAGE_FLAG_NONE = 0U,

    /* Message expects a response. */
    NXT_TRACE_MESSAGE_FLAG_REQUEST = (1U << 0),

    /* Message is a response to a previous request. */
    NXT_TRACE_MESSAGE_FLAG_RESPONSE = (1U << 1),

    /* Message contains an error result. */
    NXT_TRACE_MESSAGE_FLAG_ERROR = (1U << 2),

    /* Message is a notification/event and does not require a response. */
    NXT_TRACE_MESSAGE_FLAG_EVENT = (1U << 3),

    /* More messages belonging to the same logical response follow. */
    NXT_TRACE_MESSAGE_FLAG_MORE = (1U << 4)
} nxt_trace_message_flags_t;

/* ============================================================================
* Message Types
* ============================================================================
*/

/* NxTrace message type. */
typedef enum
{
    /* Invalid / unused message. */
    NXT_TRACE_MESSAGE_NONE = 0U,

    /* Command messages */
    NXT_TRACE_MESSAGE_COMMAND = 1U,
    NXT_TRACE_MESSAGE_COMMAND_RESPONSE = 2U,

    /* Test framework */
    NXT_TRACE_MESSAGE_TEST_COMMAND = 10U,
    NXT_TRACE_MESSAGE_TEST_RESPONSE = 11U,
    NXT_TRACE_MESSAGE_FIRMWARE_TEST_ID = 12U,

    /* Trace events */
    NXT_TRACE_MESSAGE_EVENT = 20U,
    NXT_TRACE_MESSAGE_TASK_EVENT = 21U,
    NXT_TRACE_MESSAGE_ISR_EVENT = 22U,

    /* Runtime information */
    NXT_TRACE_MESSAGE_TASK_INFO = 30U,
    NXT_TRACE_MESSAGE_OBJECT_INFO = 31U,
    NXT_TRACE_MESSAGE_CPU_STATS = 32U,
    NXT_TRACE_MESSAGE_MEMORY_INFO = 33U,

    /* User-defined messages */
    NXT_TRACE_MESSAGE_USER = 0x8000U

} nxt_trace_message_type_t;

/* ============================================================================
* Message Result Codes
* ============================================================================
*/

/* Result of processing a message. */
typedef enum
{
    /* Operation completed successfully. */
    NXT_TRACE_MESSAGE_OK = 0,

    /* Generic failure. */
    NXT_TRACE_MESSAGE_ERROR = -1,

    /* Unknown message type. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_TYPE = -2,

    /* Invalid message length. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_LENGTH = -3,

    /* Invalid payload. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_PAYLOAD = -4,

    /* Message version is not supported. */
    NXT_TRACE_MESSAGE_ERROR_UNSUPPORTED_VERSION = -5,

    /* Message sequence is invalid. */
    NXT_TRACE_MESSAGE_ERROR_INVALID_SEQUENCE = -6,

    /* Target is currently busy. */
    NXT_TRACE_MESSAGE_ERROR_BUSY = -7,

    /* Requested operation is not permitted. */
    NXT_TRACE_MESSAGE_ERROR_PERMISSION = -8

} nxt_trace_message_result_t;

/* ============================================================================
* Message Header
* ============================================================================
*/

/* Generic NxTrace message header. */
typedef struct
{
    /* Protocol magic. */
    uint32_t magic;

    /* Message protocol version. */
    uint16_t version;

    /* Message type. */
    uint16_t type;

    /* Message flags. */
    uint32_t flags;

    /* sequence number. */
    uint32_t sequence;

    /* Payload size in bytes. */
    uint32_t payload_length;

    /* Reserved for future protocol extensions. */
    uint32_t reserved;

} nxt_trace_message_header_t;

/* ============================================================================
* Generic Message
* ============================================================================
*/

/**

* Generic message container.
*
* This structure is useful when constructing a message in memory.
*
* NOTE:
* The payload is represented as a flexible array member. Therefore this
* structure must not be embedded inside another fixed protocol structure.
*/
typedef struct
{
    /* Message header. */
    nxt_trace_message_header_t header;

    /* Variable-length payload. */
    uint8_t payload[];

} nxt_trace_message_t;

#ifdef __cplusplus
}
#endif

#endif /* NXT_TRACE_MESSAGE_H */
