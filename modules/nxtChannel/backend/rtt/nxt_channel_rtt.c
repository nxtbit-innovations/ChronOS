/******************************************************************************
 * @file    nxt_channel_rtt.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Shared-memory RTT backend for NxtChannel.
 *
 * @details
 * This file implements fixed target-to-host event and response ring buffers,
 * a host-to-target command mailbox, and a target-to-host structured response.
 * The host accesses the control block and buffers directly through a debugger.
 *
 * RTT (Real Time Transfer) provides a debugger communication channel through
 * target RAM. The debugger/host accesses the RTT control block directly
 * through the debug interface.
 *
 * Architecture:
 *
 *                 TARGET                         HOST / DEBUGGER
 *                 ------                         ----------------
 *
 *             Event Producer
 *                   |
 *                   v
 *          +-------------------+
 *          |   Event Buffer    |
 *          |                   |
 *          | write -----> read |
 *          +-------------------+
 *                   |
 *                   +-----------------------> Host
 *
 *
 *          +-------------------+
 *          | Response Buffer   |
 *          |                   |
 *          | write -----> read |
 *          +-------------------+
 *                   |
 *                   +-----------------------> Host
 *
 *
 * Host commands:
 *
 *          Host
 *           |
 *           v
 *      command structure
 *           |
 *           v
 *         Target
 *
 *
 * The target owns:
 *
 *      - buffer write index
 *      - buffer memory
 *      - response/status fields
 *
 * The host owns:
 *
 *      - buffer read index
 *      - command fields
 *
 *
 * Important:
 *
 *      There is intentionally NO target-side read() operation.
 *
 *      RTT buffers are target-produced / host-consumed streams. The debugger
 *      reads the shared memory directly and advances the read index.
 *
 *
 * Concurrency model:
 *
 *      - Single producer / single consumer
 *      - Lock-free host/target index ownership
 *      - Non-blocking, whole-write drop policy
 *      - No dynamic allocation
 *      - Debugger discoverable
 *
 * @note A DMB publishes payload and response fields before their corresponding
 *       write index or completion status. The host must follow the reciprocal
 *       ordering rules when updating shared fields.
 *
 * @warning Target writes are not protected against multiple producers. Tasks
 *          and ISRs must not write the same RTT buffer concurrently.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_channel.h"
#include "nxt_channel_rtt.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>


/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */

/*
 * Event buffer size.
 *
 * This buffer is intended for high-frequency NxTrace events.
 */
#ifndef NXT_CHANNEL_RTT_EVENT_BUFFER_SIZE
/** @brief Storage capacity of the target-to-host event ring. */
#define NXT_CHANNEL_RTT_EVENT_BUFFER_SIZE       (24U * 256U)
#endif


/*
 * Response buffer size.
 *
 * This buffer is used for command responses and other host-directed
 * protocol messages.
 */
#ifndef NXT_CHANNEL_RTT_RESPONSE_BUFFER_SIZE
/** @brief Storage capacity of the target-to-host response ring. */
#define NXT_CHANNEL_RTT_RESPONSE_BUFFER_SIZE    (2U * 1024U)
#endif


/*
 * RTT protocol identification string.
 */
#ifndef NXT_CHANNEL_RTT_ID
/** @brief Identification string placed in the shared control block. */
#define NXT_CHANNEL_RTT_ID                      "NxTrace RTT"
#endif


/*
 * RTT protocol version.
 *
 * 0x00010000 = version 1.0
 */
#ifndef NXT_CHANNEL_RTT_VERSION
/** @brief Shared-memory protocol version encoded as major/minor fields. */
#define NXT_CHANNEL_RTT_VERSION                 0x00010000U
#endif


/*
 * Number of RTT buffers.
 *
 * Buffer 0:
 *      Event / trace data
 *
 * Buffer 1:
 *      Command response data
 */
#ifndef NXT_CHANNEL_RTT_BUFFER_COUNT
/** @brief Number of descriptors initialized by this backend. */
#define NXT_CHANNEL_RTT_BUFFER_COUNT             2U
#endif


/*
 * ============================================================================
 * RTT Buffer Indices
 * ============================================================================
 *
 * These indices are implementation details.
 *
 * Users of NxChannel RTT should not need to know these values.
 */
/** @brief Internal event-buffer descriptor index. */
#define NXT_CHANNEL_RTT_BUFFER_EVENT            0U
/** @brief Internal response-buffer descriptor index. */
#define NXT_CHANNEL_RTT_BUFFER_RESPONSE         1U


/*
 * ============================================================================
 * RTT Buffer Names
 * ============================================================================
 */

#ifndef NXT_CHANNEL_RTT_EVENT_NAME
/** @brief Debugger-visible event-buffer name. */
#define NXT_CHANNEL_RTT_EVENT_NAME              "NxTrace"
#endif


#ifndef NXT_CHANNEL_RTT_RESPONSE_NAME
/** @brief Debugger-visible response-buffer name. */
#define NXT_CHANNEL_RTT_RESPONSE_NAME           "NxResponse"
#endif


/*
 * ============================================================================
 * RTT Memory
 * ============================================================================
 *
 * These objects must remain in RAM while the target is running.
 *
 * The linker script should place the RTT section in a debugger-accessible
 * RAM region and should KEEP() the section so it is not removed by the
 * linker garbage collector.
 *
 * Example:
 *
 *      .nxt_trace :
 *      {
 *          KEEP(*(.nxt_trace))
 *      } >RAM
 *
 * ============================================================================
 */


/*
 * Event data storage.
 */
/* Statically allocated event-ring payload storage. */
static uint8_t
nxt_channel_rtt_event_memory[
    NXT_CHANNEL_RTT_EVENT_BUFFER_SIZE
] __attribute__((aligned(4)));


/*
 * Response data storage.
 */
/* Statically allocated response-ring payload storage. */
static uint8_t
nxt_channel_rtt_response_memory[
    NXT_CHANNEL_RTT_RESPONSE_BUFFER_SIZE
] __attribute__((aligned(4)));


/*
 * RTT buffer descriptors.
 */
/* Descriptors shared with the host for all active rings. */
static nxt_channel_rtt_buffer_t
nxt_channel_rtt_buffers[
    NXT_CHANNEL_RTT_BUFFER_COUNT
] __attribute__((aligned(4)));


/*
 * RTT control block.
 *
 * This is the main debugger discovery point.
 */
/**
 * @brief Root RTT control block scanned or inspected by the debugger.
 *
 * @warning This object has alignment but no dedicated linker-section attribute
 *          in the current implementation.
 */
static nxt_channel_rtt_control_t
nxt_channel_rtt_control
__attribute__((aligned(4)));


/*
 * ============================================================================
 * Memory Barrier
 * ============================================================================
 *
 * The producer must make sure that payload data is visible before publishing
 * the write index.
 *
 * Likewise, control/status information must be visible before the host sees
 * the corresponding state.
 *
 * Cortex-M:
 *
 *      DMB SY
 *
 * provides the required memory ordering.
 *
 * ============================================================================
 */
/**
 * @brief Order shared-memory accesses across the host/target boundary.
 *
 * @details Executes a Cortex-M system-scope data memory barrier.
 */
static inline void
nxt_channel_rtt_memory_barrier(void)
{
    __asm volatile
    (
        "dmb sy"
        :
        :
        : "memory"
    );
}


/*
 * ============================================================================
 * Internal Buffer Validation
 * ============================================================================
 */
/**
 * @brief Validate a ring descriptor before arithmetic or copying.
 *
 * @param[in] buffer Descriptor to validate.
 *
 * @retval true  Storage is present and the ring has at least two bytes.
 * @retval false The descriptor cannot represent a usable ring.
 */
static bool
nxt_channel_rtt_buffer_valid(
    const nxt_channel_rtt_buffer_t *buffer)
{
    if (buffer == NULL) {
        return false;
    }

    if (buffer->buffer == NULL) {
        return false;
    }

    if (buffer->size < 2U) {
        return false;
    }

    return true;
}


/*
 * ============================================================================
 * Calculate Used Space
 * ============================================================================
 *
 * Circular buffer uses one byte as an empty/full discriminator.
 *
 * Therefore:
 *
 *      usable capacity = size - 1
 *
 * ============================================================================
 */
/**
 * @brief Calculate the number of bytes currently published to the host.
 *
 * @param[in] buffer Ring descriptor to inspect.
 *
 * @return Occupied bytes, or 0U for an invalid descriptor.
 *
 * @note The volatile producer and consumer indices are sampled once each;
 *       the host may advance the consumer between those reads.
 */
static uint32_t
nxt_channel_rtt_buffer_used(
    const nxt_channel_rtt_buffer_t *buffer)
{
    uint32_t write;
    uint32_t read;

    if (!nxt_channel_rtt_buffer_valid(buffer)) {
        return 0U;
    }

    /*
     * Capture indexes once.
     *
     * The host may modify read asynchronously.
     */
    write = buffer->write;
    read  = buffer->read;

    if (write >= read) {
        return write - read;
    }

    return buffer->size - (read - write);
}


/*
 * ============================================================================
 * Calculate Free Space
 * ============================================================================
 */
/**
 * @brief Calculate writable capacity while reserving the empty/full marker.
 *
 * @param[in] buffer Ring descriptor to inspect.
 *
 * @return Available bytes, or 0U for an invalid descriptor.
 */
static uint32_t
nxt_channel_rtt_buffer_free(
    const nxt_channel_rtt_buffer_t *buffer)
{
    uint32_t used;

    if (!nxt_channel_rtt_buffer_valid(buffer)) {
        return 0U;
    }

    used = nxt_channel_rtt_buffer_used(buffer);

    /*
     * One byte is always reserved so that:
     *
     *      write == read
     *
     * means EMPTY rather than FULL.
     */
    return (buffer->size - 1U) - used;
}


/*
 * ============================================================================
 * Internal Buffer Write
 * ============================================================================
 *
 * This is the only function that actually performs the circular-buffer
 * operation.
 *
 * Public APIs select the appropriate logical channel:
 *
 *      nxt_channel_rtt_write()
 *          -> Event buffer
 *
 *      nxt_channel_rtt_write_response()
 *          -> Response buffer
 *
 * The buffer index therefore remains an implementation detail.
 *
 * ============================================================================
 */
/**
 * @brief Copy one complete record into a target-produced RTT ring.
 *
 * @param[in,out] buffer Destination ring descriptor.
 * @param[in]     data   Source bytes.
 * @param[in]     length Number of bytes in the record.
 *
 * @return @p length when the complete record is published; otherwise 0U.
 *
 * @details
 * Partial writes are never performed. If the record exceeds current free
 * space, the entire request is rejected and @ref nxt_channel_rtt_buffer_t::dropped
 * is incremented by @p length. A memory barrier precedes publication of the
 * updated producer index.
 *
 * @warning This routine assumes a single target-side producer.
 */
static uint32_t
nxt_channel_rtt_buffer_write(
    nxt_channel_rtt_buffer_t *buffer,
    const uint8_t *data,
    uint32_t length)
{
    uint32_t write;
    uint32_t free;
    uint32_t first;


    /*
     * Validate arguments.
     */
    if (!nxt_channel_rtt_buffer_valid(buffer)) {
        return 0U;
    }

    if (data == NULL) {
        return 0U;
    }

    if (length == 0U) {
        return 0U;
    }


    /*
     * Check available space.
     *
     * This implementation uses DROP mode.
     *
     * We never overwrite unread data and never block the producer.
     */
    free = nxt_channel_rtt_buffer_free(buffer);

    if (length > free) {

        /*
         * Count dropped bytes.
         */
        buffer->dropped += length;

        return 0U;
    }


    /*
     * Capture current producer position.
     */
    write = buffer->write;


    /*
     * Determine how many bytes can be written before reaching the end
     * of the physical buffer.
     */
    first = buffer->size - write;


    /*
     * Message fits without wrapping.
     */
    if (first >= length) {

        memcpy(
            &buffer->buffer[write],
            data,
            length
        );

        write += length;

        if (write >= buffer->size) {
            write = 0U;
        }
    }


    /*
     * Message crosses the end of the circular buffer.
     */
    else {

        memcpy(
            &buffer->buffer[write],
            data,
            first
        );

        memcpy(
            &buffer->buffer[0],
            &data[first],
            length - first
        );

        write = length - first;
    }


    /*
     * Important ordering rule:
     *
     *      DATA
     *       |
     *       v
     *      DMB
     *       |
     *       v
     *      WRITE INDEX
     *
     * The host must never observe the new write index before the payload
     * has become visible.
     */
    nxt_channel_rtt_memory_barrier();


    /*
     * Publish producer index.
     */
    buffer->write = write;


    return length;
}


/*
 * ============================================================================
 * Event Buffer Write
 * ============================================================================
 *
 * This is the primary write operation exposed through NxChannel.
 *
 * Used by:
 *
 *      - NxTrace
 *      - Event logging
 *      - Runtime instrumentation
 *
 * The event buffer is target-produced and host-consumed.
 *
 * ============================================================================
 */
/**
 * @brief Route an NxtChannel write to the event or response ring.
 *
 * @param[in] id     TRACE selects the event ring; CONTROL selects the response
 *                   ring. Other IDs are rejected.
 * @param[in] data   Source bytes.
 * @param[in] length Number of bytes requested.
 *
 * @return Number of bytes published, or 0U when disabled or rejected.
 */
static uint32_t
nxt_channel_rtt_write(
    nxt_channel_id_t id,
    const uint8_t *data,
    uint32_t length)
{

    if (nxt_channel_rtt_control.status.enabled == 0U) {
        return 0U;
    }

    switch (id)
    {
        case NXT_CHANNEL_ID_TRACE:
            return nxt_channel_rtt_buffer_write(
                &nxt_channel_rtt_buffers[
                    NXT_CHANNEL_RTT_BUFFER_EVENT
                ],
                data,
                length
            );
        case NXT_CHANNEL_ID_CONTROL:
            return nxt_channel_rtt_buffer_write(
                &nxt_channel_rtt_buffers[
                    NXT_CHANNEL_RTT_BUFFER_RESPONSE
                ],
                data,
                length
            );
        default:
            return 0U;
    }
}


/**
 * @brief Copy one newly sequenced host command from the shared mailbox.
 *
 * @param[in]  id     Must be NXT_CHANNEL_ID_CONTROL.
 * @param[out] data   Destination for one nxt_channel_rtt_command_t.
 * @param[in]  length Destination capacity in bytes.
 *
 * @return sizeof(nxt_channel_rtt_command_t) when a new command is copied;
 *         otherwise 0U.
 *
 * @note The last consumed sequence is function-static and is not reset by
 *       backend deinitialization or reinitialization.
 */
uint32_t nxt_channel_rtt_read(
    nxt_channel_id_t id, 
    uint8_t *data,
    uint32_t length)
{
    nxt_channel_rtt_command_t command;
    static uint32_t nxt_channel_rtt_last_sequence = 0;

    if ((data == NULL) ||
        (length < sizeof(command)) ||
        (id != NXT_CHANNEL_ID_CONTROL)) {
        return 0U;
    }

    /* Ensure command fields are visible before consuming them. */
    nxt_channel_rtt_memory_barrier();

    /*
     * Check whether the host has submitted a new command.
     */
    if (nxt_channel_rtt_control.command.sequence ==
        nxt_channel_rtt_last_sequence) {
        return 0U;
    }


    /* Copy the command from the shared control block. */
    memcpy(&command, (const void *)&nxt_channel_rtt_control.command, sizeof(command));

    /* Remember that this sequence has been consumed. */
    nxt_channel_rtt_last_sequence = command.sequence;

    /* Return command to the upper layer. */
    memcpy(data, &command, sizeof(command));

    return sizeof(command);
}

/**
 * @brief Publish a structured result for the current host command.
 *
 * @param[in] channel_id Must be NXT_CHANNEL_ID_CONTROL.
 * @param[in] result     Result value stored in the signed response field.
 * @param[in] data0      First result-specific value.
 * @param[in] data1      Second result-specific value.
 *
 * @retval NXT_CHANNEL_STATUS_OK Response fields were published.
 * @retval NXT_CHANNEL_STATUS_ERROR A non-control channel was supplied.
 */
static nxt_channel_status_t
nxt_channel_rtt_response(
    nxt_channel_id_t channel_id,
    uint32_t result,
    uint32_t data0,
    uint32_t data1)
{
    if (channel_id != NXT_CHANNEL_ID_CONTROL)
    {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    /* Associate the response with the command that was executed. */
    nxt_channel_rtt_control.response.sequence =
        nxt_channel_rtt_control.command.sequence;

    nxt_channel_rtt_control.response.result = result;
    nxt_channel_rtt_control.response.data0  =  data0;
    nxt_channel_rtt_control.response.data1  = data1;

    nxt_channel_rtt_memory_barrier();

    /* Finally publish completion. */
    nxt_channel_rtt_control.response.status =
        NXT_CHANNEL_RTT_CMD_DONE;

    return NXT_CHANNEL_STATUS_OK;
}

/*
 * ============================================================================
 * RTT Channel Initialization
 * ============================================================================
 *
 * This function initializes:
 *
 *      1. Event memory
 *      2. Response memory
 *      3. Buffer descriptors
 *      4. Control block
 *      5. Command state
 *      6. Response state
 *      7. Runtime status
 *
 * After this function returns, the debugger can discover the RTT control
 * block and inspect the channel.
 *
 * ============================================================================
 */
/**
 * @brief Reset all RTT storage and publish a fresh control block.
 *
 * @details Both rings are configured for whole-write drop behavior. The
 * backend is enabled before the final memory barrier, so writes are accepted
 * immediately after successful initialization.
 *
 * @retval NXT_CHANNEL_STATUS_OK Initialization always completes successfully.
 */
static nxt_channel_status_t
nxt_channel_rtt_init(void)
{
    nxt_channel_rtt_buffer_t *event_buffer;
    nxt_channel_rtt_buffer_t *response_buffer;


    /*
     * Clear data buffers.
     *
     * This is not strictly required for correctness because write/read
     * indexes determine valid data. It does, however, make debugger
     * inspection much easier.
     */
    memset(
        nxt_channel_rtt_event_memory,
        0,
        sizeof(nxt_channel_rtt_event_memory)
    );

    memset(
        nxt_channel_rtt_response_memory,
        0,
        sizeof(nxt_channel_rtt_response_memory)
    );


    /*
     * Clear buffer descriptors.
     */
    memset(
        nxt_channel_rtt_buffers,
        0,
        sizeof(nxt_channel_rtt_buffers)
    );


    /*
     * Clear control block.
     */
    memset(
        &nxt_channel_rtt_control,
        0,
        sizeof(nxt_channel_rtt_control)
    );


    /*
     * ------------------------------------------------------------------------
     * Event Buffer
     * ------------------------------------------------------------------------
     */
    event_buffer =
        &nxt_channel_rtt_buffers[
            NXT_CHANNEL_RTT_BUFFER_EVENT
        ];

    memcpy(
        event_buffer->name,
        NXT_CHANNEL_RTT_EVENT_NAME,
        sizeof(NXT_CHANNEL_RTT_EVENT_NAME)
    );

    event_buffer->buffer =
        nxt_channel_rtt_event_memory;

    event_buffer->size =
        NXT_CHANNEL_RTT_EVENT_BUFFER_SIZE;

    event_buffer->write =
        0U;

    event_buffer->read =
        0U;

    event_buffer->mode =
        NXT_CHANNEL_RTT_DROP;

    event_buffer->dropped =
        0U;


    /*
     * ------------------------------------------------------------------------
     * Response Buffer
     * ------------------------------------------------------------------------
     */
    response_buffer =
        &nxt_channel_rtt_buffers[
            NXT_CHANNEL_RTT_BUFFER_RESPONSE
        ];

    memcpy(
        response_buffer->name,
        NXT_CHANNEL_RTT_RESPONSE_NAME,
        sizeof(NXT_CHANNEL_RTT_RESPONSE_NAME)
    );

    response_buffer->buffer =
        nxt_channel_rtt_response_memory;

    response_buffer->size =
        NXT_CHANNEL_RTT_RESPONSE_BUFFER_SIZE;

    response_buffer->write =
        0U;

    response_buffer->read =
        0U;

    response_buffer->mode =
        NXT_CHANNEL_RTT_DROP;

    response_buffer->dropped =
        0U;


    /*
     * ------------------------------------------------------------------------
     * Control Block
     * ------------------------------------------------------------------------
     */

    memcpy(
        nxt_channel_rtt_control.id,
        NXT_CHANNEL_RTT_ID,
        sizeof(NXT_CHANNEL_RTT_ID)
    );


    /*
     * Protocol version.
     */
    nxt_channel_rtt_control.version =
        NXT_CHANNEL_RTT_VERSION;


    /*
     * Control block size.
     *
     * Allows the host to determine which fields are available when the
     * protocol is extended in future versions.
     */
    nxt_channel_rtt_control.size =
        sizeof(nxt_channel_rtt_control_t);


    /*
     * Number of buffers exposed by this channel.
     */
    nxt_channel_rtt_control.buffer_count =
        NXT_CHANNEL_RTT_BUFFER_COUNT;


    /*
     * Pointer to buffer descriptors.
     */
    nxt_channel_rtt_control.buffers =
        &nxt_channel_rtt_buffers[0];


    /*
     * ------------------------------------------------------------------------
     * Command State
     * ------------------------------------------------------------------------
     *
     * Host owns these fields.
     *
     * Target only reads them.
     */
    nxt_channel_rtt_control.command.id =
        0U;

    nxt_channel_rtt_control.command.sequence =
        0U;

    nxt_channel_rtt_control.command.param0 =
        0U;

    nxt_channel_rtt_control.command.param1 =
        0U;


    /*
     * ------------------------------------------------------------------------
     * Response State
     * ------------------------------------------------------------------------
     */
    nxt_channel_rtt_control.response.status =
        NXT_CHANNEL_RTT_CMD_IDLE;

    nxt_channel_rtt_control.response.sequence =
        0U;

    nxt_channel_rtt_control.response.result =
        NXT_CHANNEL_RTT_OK;

    nxt_channel_rtt_control.response.data0 =
        0U;

    nxt_channel_rtt_control.response.data1 =
        0U;


    /*
     * ------------------------------------------------------------------------
     * Runtime Status
     * ------------------------------------------------------------------------
     *
     * Enable target writes as part of initialization.
     */
    nxt_channel_rtt_control.status.enabled =
        1U;

    nxt_channel_rtt_control.status.lost_events =
        0U;

    nxt_channel_rtt_control.status.cpu_load =
        0U;


    /*
     * Make the complete control block visible to the debugger only after
     * initialization has finished.
     */
    nxt_channel_rtt_memory_barrier();


    return NXT_CHANNEL_STATUS_OK;
}


/*
 * ============================================================================
 * RTT Channel Deinitialization
 * ============================================================================
 *
 * There is normally no hardware to deinitialize for RTT.
 *
 * We simply disable the channel and reset its runtime state.
 *
 * ============================================================================
 */
/**
 * @brief Disable target writes without erasing shared RTT state.
 *
 * @retval NXT_CHANNEL_STATUS_OK The disabled state was published.
 */
static nxt_channel_status_t
nxt_channel_rtt_deinit(void)
{
    /*
     * Stop accepting event data.
     */
    nxt_channel_rtt_control.status.enabled = 0U;


    /*
     * Publish the disabled state.
     */
    nxt_channel_rtt_memory_barrier();


    return NXT_CHANNEL_STATUS_OK;
}


/*
 * ============================================================================
 * RTT Flush
 * ============================================================================
 *
 * RTT does not require a physical flush operation.
 *
 * The debugger reads the shared RAM asynchronously.
 *
 * Therefore:
 *
 *      flush()
 *
 * only acts as a memory-ordering point.
 *
 * ============================================================================
 */
/**
 * @brief Publish all preceding writes through a memory-ordering point.
 *
 * @param[in] id Logical channel ID; ignored by this backend.
 *
 * @retval NXT_CHANNEL_STATUS_OK The barrier completed.
 */
static nxt_channel_status_t
nxt_channel_rtt_flush(nxt_channel_id_t id)
{
    (void)id;
    nxt_channel_rtt_memory_barrier();

    return NXT_CHANNEL_STATUS_OK;
}


/*
 * ============================================================================
 * RTT Channel Operations
 * ============================================================================
 *
 * Important:
 *
 * Target-side read() consumes the command mailbox, not the event/response
 * rings. The host consumes those rings directly and advances their read
 * indices through the shared-memory interface.
 *
 * ============================================================================
 */
/**
 * @brief Operation table and advertised metadata for the RTT backend.
 *
 * @note The current capability bitmap advertises write/flush/streaming,
 *       non-blocking, and debugger use. It does not advertise READ even though
 *       the command-mailbox read callback is installed.
 */
static const nxt_channel_ops_t
nxt_channel_rtt_ops =
{
    .init =
        nxt_channel_rtt_init,

    .deinit =
        nxt_channel_rtt_deinit,

    .write =
        nxt_channel_rtt_write,

    .read =
        nxt_channel_rtt_read,

    .flush =
        nxt_channel_rtt_flush,

    .rx_available =
        NULL,

    .response =
        nxt_channel_rtt_response,

    .capabilities =
          NXT_CHANNEL_CAP_WRITE
        | NXT_CHANNEL_CAP_FLUSH
        | NXT_CHANNEL_CAP_STREAMING
        | NXT_CHANNEL_CAP_NON_BLOCKING
        | NXT_CHANNEL_CAP_DEBUGGER,

    .type =
        NXT_CHANNEL_TYPE_RTT,

    .name =
        "RTT"
};


/*
 * ============================================================================
 * Global RTT Channel Instance
 * ============================================================================
 *
 * This is the channel object used by NxCore modules.
 *
 * The generic routing table maps logical IDs to this object.
 *
 * ============================================================================
 */
nxt_channel_t
nxt_channel_rtt =
{
    .ops =
        &nxt_channel_rtt_ops,
    .context = NULL
};


/*
 * ============================================================================
 * RTT Response Write API
 * ============================================================================
 *
 * The generic NxChannel interface only exposes the normal event stream.
 *
 * Protocol-specific modules such as NxTrace can explicitly request the
 * response stream through this function.
 *
 * ============================================================================
 */


/*
 * ============================================================================
 * RTT Control Block Access
 * ============================================================================
 *
 * Normally the host discovers the control block by scanning the target RAM.
 *
 * This accessor is useful for:
 *
 *      - debugger integration
 *      - unit tests
 *      - diagnostics
 *      - host-side symbol discovery
 *
 * ============================================================================
 */
/**
 * @brief Get the backend-owned RTT control block.
 *
 * @return Read-only pointer to the live shared control block.
 *
 * @note This externally visible function is not declared in the current RTT
 *       public header.
 */
const nxt_channel_rtt_control_t *
nxt_channel_rtt_get_control(void)
{
    return &nxt_channel_rtt_control;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
