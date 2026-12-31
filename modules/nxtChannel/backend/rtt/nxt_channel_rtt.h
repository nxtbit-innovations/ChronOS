/******************************************************************************
 * @file    nxt_channel_rtt.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Shared-memory RTT protocol types for the NxtChannel backend.
 *
 * @details
 * The RTT backend exposes a debugger-discoverable control block in target RAM.
 * The target produces trace and response streams while the host advances each
 * buffer's read index. Host commands travel through a separate shared command
 * structure and target results are published through the response structure.
 *
 * No dynamic allocation is used. Ring buffers reserve one byte to distinguish
 * full from empty and use drop-on-full behavior in the current implementation.
 *
 * @note This header uses nxt_channel_t but does not include nxt_channel.h.
 *       Include the generic channel header before this file.
 *
 * @warning The backend is designed for one target-side producer per buffer.
 *          Calls from multiple tasks or interrupt contexts must be serialized
 *          externally to prevent producer-index and drop-counter races.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_CHANNEL_RTT_H
#define NXT_CHANNEL_RTT_H

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif


/*==============================================================================
 *                          EXTERNAL VARIABLES
 *============================================================================*/

/**
 * @brief RTT physical channel instance used by the generic router.
 *
 * @warning The backend owns this object. Access operations through the generic
 *          NxtChannel API rather than modifying the operation table directly.
 */
extern nxt_channel_t nxt_channel_rtt;


/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/** @brief Maximum descriptor count supported by the RTT protocol layout. */
#define NXT_CHANNEL_RTT_MAX_BUFFER       4U

/** @brief Bytes reserved for each name, including its null terminator. */
#define NXT_CHANNEL_RTT_NAME_SIZE        16U

/**
 * @brief RTT shared-memory protocol version encoded as 0xMMMMmmmm.
 *
 * The upper 16 bits contain the major version and the lower 16 bits contain
 * the minor version.
 */
#define NXT_CHANNEL_RTT_VERSION           0x00010000U

/** @brief Descriptor index for target-to-host event data. */
#define NXT_CHANNEL_RTT_BUFFER_EVENT      0U

/** @brief Descriptor index for target-to-host response data. */
#define NXT_CHANNEL_RTT_BUFFER_RESPONSE   1U


/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/**
 * @brief Full-buffer policy recorded in an RTT buffer descriptor.
 */
typedef enum
{
    /** Producer waits or stops when capacity is exhausted. */
    NXT_CHANNEL_RTT_BLOCKING = 0U,

    /** Entire writes that do not fit are discarded without blocking. */
    NXT_CHANNEL_RTT_DROP = 1U

} nxt_channel_rtt_mode_t;


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Single-producer, single-consumer circular-buffer descriptor.
 *
 * @details
 * The target owns @ref buffer, @ref size, @ref write, @ref mode, and
 * @ref dropped. The host/debugger owns @ref read. The target publishes payload
 * bytes before advancing @ref write through a memory barrier.
 */
typedef struct
{
    char name[NXT_CHANNEL_RTT_NAME_SIZE]; /**< Debugger-visible buffer name. */
    uint8_t *buffer;                      /**< Start of shared payload storage. */
    uint32_t size;                        /**< Physical capacity in bytes. */
    volatile uint32_t write;              /**< Target-owned producer index. */
    volatile uint32_t read;               /**< Host-owned consumer index. */
    uint32_t mode;                        /**< One of nxt_channel_rtt_mode_t. */
    volatile uint32_t dropped;            /**< Bytes rejected by full writes. */

} nxt_channel_rtt_buffer_t;


/**
 * @brief Host-to-target command mailbox.
 *
 * @details
 * The host writes all fields and increments @ref sequence for each command.
 * The target detects and copies a command when the sequence changes.
 */
typedef struct
{
    volatile uint32_t id;       /**< Command identifier. */
    volatile uint32_t sequence; /**< Host-controlled command generation. */
    volatile uint32_t param0;   /**< First command-specific parameter. */
    volatile uint32_t param1;   /**< Second command-specific parameter. */

} nxt_channel_rtt_command_t;


/*==============================================================================
 *                         COMMAND ENUMERATIONS
 *============================================================================*/

/**
 * @brief State of the host-command response shared with the debugger.
 */
typedef enum
{
    NXT_CHANNEL_RTT_CMD_IDLE = 0U, /**< No command has been reported. */
    NXT_CHANNEL_RTT_CMD_RECEIVED,  /**< Target observed a new host command. */
    NXT_CHANNEL_RTT_CMD_BUSY,      /**< Command execution is in progress. */
    NXT_CHANNEL_RTT_CMD_DONE,      /**< Command result has been published. */
    NXT_CHANNEL_RTT_CMD_ERROR      /**< Command execution failed. */

} nxt_channel_rtt_command_status_t;


/**
 * @brief Standard result codes for RTT commands.
 */
typedef enum
{
    NXT_CHANNEL_RTT_OK = 0,                  /**< Command succeeded. */
    NXT_CHANNEL_RTT_ERR = -1,                /**< Unspecified command failure. */
    NXT_CHANNEL_RTT_ERR_INVALID_COMMAND = -2, /**< Command ID is unsupported. */
    NXT_CHANNEL_RTT_ERR_BUSY = -3,           /**< Target is processing another command. */
    NXT_CHANNEL_RTT_ERR_PARAMETER = -4,      /**< Command parameter is invalid. */
    NXT_CHANNEL_RTT_ERR_PERMISSION = -5      /**< Command is not permitted. */

} nxt_channel_rtt_result_t;


/**
 * @brief Target-to-host structured command result.
 *
 * @details
 * The target writes the sequence, result, and data fields, executes a memory
 * barrier, and publishes completion by setting @ref status last.
 */
typedef struct
{
    volatile uint32_t status;   /**< One of nxt_channel_rtt_command_status_t. */
    volatile uint32_t sequence; /**< Sequence of the associated host command. */
    volatile int32_t result;    /**< Command result code. */
    volatile uint32_t data0;    /**< First result-specific value. */
    volatile uint32_t data1;    /**< Second result-specific value. */

} nxt_channel_rtt_response_t;


/**
 * @brief Runtime telemetry read directly by the host.
 */
typedef struct
{
    volatile uint32_t enabled;     /**< Nonzero permits backend writes. */
    volatile uint32_t lost_events; /**< Trace losses reported by higher layers. */
    volatile uint32_t cpu_load;    /**< Implementation-defined CPU-load value. */
    uint32_t reserved;             /**< Reserved for a future protocol version. */

} nxt_channel_rtt_status_t;


/**
 * @brief Debugger-discoverable root of the RTT shared-memory protocol.
 *
 * @details
 * The control block describes its own version and size, embeds command,
 * response, and status mailboxes, and points to the active buffer descriptors.
 * Pointer fields contain target addresses and must be interpreted using the
 * target's address space and ABI.
 */
typedef struct
{
    char id[NXT_CHANNEL_RTT_NAME_SIZE]; /**< Protocol identification string. */
    volatile uint32_t version;          /**< Encoded RTT protocol version. */
    volatile uint32_t size;             /**< Size of this structure in bytes. */
    volatile nxt_channel_rtt_command_t command; /**< Host-to-target mailbox. */
    volatile nxt_channel_rtt_response_t response; /**< Target result mailbox. */
    volatile nxt_channel_rtt_status_t status; /**< Target runtime telemetry. */
    volatile uint32_t buffer_count;     /**< Number of valid descriptors. */
    volatile nxt_channel_rtt_buffer_t *buffers; /**< Descriptor array address. */
    volatile uint32_t reserved[8];      /**< Reserved protocol extension words. */

} nxt_channel_rtt_control_t;


/*==============================================================================
 *                         C++ COMPATIBILITY
 *============================================================================*/

#ifdef __cplusplus
}
#endif

#endif /* NXT_CHANNEL_RTT_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
