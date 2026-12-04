/******************************************************************************
 * @file    nxt_trace.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 * @brief   Implements NxtTrace event recording and control-channel service.
 *
 * @details
 * Maintains the runtime enable state, timestamps and writes fixed-size events,
 * and dispatches one control command per flush call through NxtChannel.
 * Timestamp selection is compile-time: the port provider is used when DWT
 * timestamp support is configured, otherwise the kernel tick is used.
 *
 * @note
 * Events are written directly to NXT_CHANNEL_ID_TRACE; this file does not own
 * a trace ring buffer. nxt_trace_flush() is called from the kernel idle task.
 *
 * @warning
 * Trace-state changes are not synchronized. Event writes are serialized with
 * the kernel critical section; the RTT backend tracks complete-record drops.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_trace.h"

#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_port.h"
#include "nxt_trace_command.h"

#include "nxt_channel.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>


/*
 * ============================================================================
 * Trace State
 * ============================================================================
 */

/** @brief Global run-time gate checked before each event write. */
static volatile nxt_trace_state_t
trace_state = NXT_TRACE_DISABLED;


/*
 * ============================================================================
 * Internal Functions
 * ============================================================================
 */

/**
 * @brief Obtains the timestamp placed in a trace record.
 * @return Port timestamp when DWT support is configured; otherwise kernel tick.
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

/* Initialize the control backend while deliberately leaving tracing disabled. */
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

/* Open the run-time gate checked by nxt_trace_event(). */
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

/* Close the run-time gate checked by nxt_trace_event(). */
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

/* Read the current run-time trace gate. */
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

/* Construct a record and submit it directly to the trace channel. */
void
nxt_trace_event(
    nxt_trace_event_id_t    event,
    const nxt_object_header_t *object,
    uint32_t                p0,
    uint32_t                p1)
{
    nxt_trace_event_t packet;
    uint32_t written;
    uint32_t irq_state;


    /*
     * Do nothing when tracing is disabled.
     */
    if (trace_state != NXT_TRACE_ENABLED) {
        return;
    }

     /*
      * Trace events can originate from both tasks and interrupts. Serialize
      * publication so the RTT ring's single-producer indices remain coherent.
      */
     irq_state = nxt_kernel_enter_critical();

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
     * The RTT backend accounts for rejected records in its dropped-byte
     * counter, which the host checks after capture.
     */
    (void)written;
    nxt_kernel_exit_critical(irq_state);
}


/* Service at most one fixed-size control command from the idle-task path. */
void
nxt_trace_flush(void)
{
    nxt_trace_event_t event;
    nxt_trace_command_t command;
    const nxt_trace_response_t *response;

    uint32_t received;

    /* Read one complete command. */
    received = nxt_channel_read(
        NXT_CHANNEL_ID_CONTROL, 
        (uint8_t *)&command,
        sizeof(command));

    /* No complete command available. */
    if (received != sizeof(command)) {
        return;
    }

    /* Execute Command */
    (void)nxt_trace_command_process(&command);

    /* Send Command Response */
    response = nxt_trace_command_get_response();
    if (response == NULL) {
        return;
    }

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

/**
 * @brief Reads the configured trace timestamp source.
 * @return Current port timestamp or kernel tick value.
 */
static uint32_t
nxt_trace_get_timestamp(void)
{
#if defined(CONFIG_NXT_TRACE_TIMESTAMP_DWT)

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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
