/**
 * ============================================================================
 * @file    nxt_trace.c
 *
 * @brief   NxtCore-SRT Runtime Trace Core Implementation
 * ============================================================================
 *
 * This file implements the NxTrace core engine.
 *
 * Responsibilities:
 *
 *      - Trace initialization
 *      - Trace state control
 *      - Trace event creation
 *      - Timestamp generation
 *      - Trace event transmission
 *
 * NxtTrace does NOT know about the underlying transport.
 *
 * Transport is provided by NxChannel:
 *
 *      NxtTrace
 *          |
 *          v
 *      NxChannel
 *          |
 *          +---- RTT
 *          +---- ITM
 *          +---- UART
 *          +---- USB
 *          +---- ...
 *
 * The trace core therefore contains no RTT/ITM/UART-specific code.
 *
 * ============================================================================
 */

#include "nxt_trace.h"

#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_port.h"
#include "nxt_channel.h"
#include "nxt_trace_command.h"

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>


/*
 * ============================================================================
 * Trace State
 * ============================================================================
 */

static volatile nxt_trace_state_t
trace_state = NXT_TRACE_DISABLED;


/*
 * ============================================================================
 * Internal Functions
 * ============================================================================
 */

static uint32_t
nxt_trace_get_timestamp(void);


/*
 * ============================================================================
 * Initialize Trace
 * ============================================================================
 *
 * Initializes the trace subsystem and the configured trace channel.
 *
 * Trace remains disabled after initialization.
 *
 * ============================================================================
 */

void
nxt_trace_init(void)
{
    nxt_channel_status_t status;


    /*
     * Trace starts disabled.
     */
    trace_state = NXT_TRACE_DISABLED;


    /*
     * Initialize the selected communication channel.
     */
    status = nxt_channel_init(NXT_CHANNEL_ID_CONTROL);


    /*
     * Channel initialization failed.
     *
     * Keep tracing disabled.
     */
    if (status != NXT_CHANNEL_STATUS_OK) {
        trace_state = NXT_TRACE_DISABLED;
        return;
    }


    /*
     * Channel initialized successfully.
     *
     * Trace remains disabled until nxt_trace_enable()
     * is explicitly called.
     */
}


/*
 * ============================================================================
 * Enable Trace
 * ============================================================================
 */

void
nxt_trace_enable(void)
{
    trace_state = NXT_TRACE_ENABLED;
}


/*
 * ============================================================================
 * Disable Trace
 * ============================================================================
 */

void
nxt_trace_disable(void)
{
    trace_state = NXT_TRACE_DISABLED;
}


/*
 * ============================================================================
 * Check Trace Status
 * ============================================================================
 */

bool
nxt_trace_is_enabled(void)
{
    return (trace_state == NXT_TRACE_ENABLED);
}


/*
 * ============================================================================
 * Record Trace Event
 * ============================================================================
 *
 * Creates and transmits one trace event.
 *
 * The event is written directly to the configured channel.
 *
 * The transport backend is responsible for buffering the data.
 *
 * ============================================================================
 */

void
nxt_trace_event(
    nxt_trace_event_id_t    event,
    const nxt_object_header_t *object,
    uint32_t                p0,
    uint32_t                p1)
{
    nxt_trace_event_t packet;
    uint32_t written;


    /*
     * Do nothing when tracing is disabled.
     */
    if (trace_state != NXT_TRACE_ENABLED) {
        return;
    }



    /*
     * Clear event structure.
     */
    memset(
        &packet,
        0,
        sizeof(packet)
    );


    /*
     * Fill event header.
     */
    packet.event_id =
        (uint16_t)event;

    packet.timestamp =
        nxt_trace_get_timestamp();


    /*
     * SMP support.
     *
     * Current target is Cortex-M single-core.
     */
    packet.cpu_id = 0U;


    /*
     * Object information.
     */
    if (object != NULL) {

        packet.object_id =
            object->id;

        packet.object_type =
            object->type;
    }


    /*
     * Event parameters.
     */
    packet.param0 = p0;
    packet.param1 = p1;


    /*
     * Write event directly to the configured channel.
     *
     * The channel backend decides how the data is buffered.
     */
    written = nxt_channel_write(
        NXT_CHANNEL_ID_TRACE,
        (const uint8_t *)&packet,
        sizeof(packet)
    );


    /*
     * Currently there is no trace-level error handling.
     *
     * If the channel cannot accept the complete event, the event is
     * simply considered dropped.
     *
     * A future implementation may maintain:
     *
     *      - dropped event counter
     *      - overflow counter
     *      - channel error counter
     */
    (void)written;
}


/**
 * ============================================================================
 * Flush / Service Trace
 * ============================================================================
 *
 * This function is called periodically by the kernel, normally from the
 * idle task.
 *
 * Responsibilities:
 *
 *      1. Flush pending trace events to the trace channel.
 *      2. Read pending commands from the command channel.
 *      3. Dispatch received commands to NxtTraceCommand.
 *      4. Write generated responses to the response channel.
 *
 * The communication channel itself does not interpret commands.
 *
 * ============================================================================
 */
void
nxt_trace_flush(void)
{
    nxt_trace_event_t event;
    nxt_trace_command_t command;
    const nxt_trace_response_t *response;

    uint32_t received;

    /*
     * Read one complete command.
     *
     * Commands currently use a fixed-size packet.
     */
    received = nxt_channel_read(
        NXT_CHANNEL_ID_CONTROL, 
        (uint8_t *)&command,
        sizeof(command));

    

    /* No complete command available. */
    if (received != sizeof(command)) {
        return;
    }

    printf("Command: \r\n");
    printf("  Id : %u \r\n", command.id);
    printf("  Sequence  : %u \r\n", command.sequence);
    printf("  Param0   : %u \r\n", command.param0);
    printf("  Param1   : %u \r\n", command.param1);

    /* ========================================================================
     * Execute Command
     * ======================================================================== */
    (void)nxt_trace_command_process(&command);

    /* ========================================================================
     * Send Command Response
     * ======================================================================== */
    response = nxt_trace_command_get_response();
    if (response == NULL) {
        return;
    }

    printf("Response: \r\n");
    printf("  Sequence : %u \r\n", response->status);
    printf("  Command  : %u \r\n", response->sequence);
    printf("  Status   : %u \r\n", response->result);
    printf("  Length   : %u \r\n", response->data0);

    /* Send the generated response through the generic channel. */
    nxt_channel_response(
        NXT_CHANNEL_ID_CONTROL,
        response->result,
        response->data0,
        response->data1
    );
}


/*
 * ============================================================================
 * Timestamp Provider
 * ============================================================================
 *
 * Provides the timestamp associated with each trace event.
 *
 * Current Cortex-M implementation uses the platform timestamp provider.
 *
 * ============================================================================
 */

static uint32_t
nxt_trace_get_timestamp(void)
{
#if defined(NXT_CONFIG_TRACE_TIMESTAMP_DWT)

    /*
     * DWT cycle counter / platform timestamp.
     */
    return nxt_port_get_timestamp();

#else

    /*
     * Fall back to kernel tick count.
     */
    return nxt_kernel_get_tick();

#endif
}