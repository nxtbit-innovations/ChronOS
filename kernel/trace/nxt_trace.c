/**
 * ============================================================================
 * @file    nxt_trace.c
 * @brief   NxtCore-SRT Runtime Trace Core Implementation
 * ============================================================================
 *
 * This file implements the NxTrace core engine.
 *
 * Responsibilities:
 *
 *      - Trace initialization
 *      - Event recording
 *      - Timestamp generation
 *      - Trace state control
 *
 * This module does NOT handle:
 *      - Transport implementation
 *      - ITM/SWO
 *      - UART
 *      - RTT
 *      - USB
 *      - Trace decoding
 *
 * Those are handled by backend modules.
 * ============================================================================
 */


#include "nxt_trace.h"
#include "nxt_trace_backend.h"

#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_port.h"
#include "nxt_object.h"

#include <string.h>

/*
 * ============================================================================
 * Configuration Validation
 * ============================================================================
 */

#ifndef NXT_CONFIG_TRACE_BUFFER_SIZE
#define NXT_CONFIG_TRACE_BUFFER_SIZE     256U
#endif

#ifndef NXT_CONFIG_TRACE_CRITICAL
#define NXT_CONFIG_TRACE_CRITICAL        1
#endif

/*
 * ============================================================================
 * Internal Trace Buffer
 * ============================================================================
 */

NXT_SECTION_TRACE
static nxt_trace_event_t
trace_buffer[NXT_CONFIG_TRACE_BUFFER_SIZE];



/*
 * ============================================================================
 * Buffer Control
 * ============================================================================
 */
typedef struct
{
    /* Write index. */
    volatile uint32_t write_index;

    /* Read index. */
    volatile uint32_t read_index;

    /* Number of stored events. */
    volatile uint32_t count;
} nxt_trace_buffer_control_t;


static nxt_trace_buffer_control_t
trace_buffer_ctrl;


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

static bool
nxt_trace_buffer_push(
        const nxt_trace_event_t *event);

/*
 * ============================================================================
 * Initialize
 * ============================================================================
 */
void nxt_trace_init(void) {

    memset(trace_buffer, 0, sizeof(trace_buffer));

    memset(&trace_buffer_ctrl, 0, sizeof(trace_buffer_ctrl));

    nxt_trace_backend_init();

    trace_state = NXT_TRACE_DISABLED;
}


/*
 * ============================================================================
 * Enable Trace
 * ============================================================================
 */
void nxt_trace_enable(void){

    trace_state = NXT_TRACE_ENABLED;

}



/*
 * ============================================================================
 * Disable Trace
 * ============================================================================
 */
void nxt_trace_disable(void) {

    trace_state = NXT_TRACE_DISABLED;

}


/*
 * ============================================================================
 * Check Trace Status
 * ============================================================================
 */
bool nxt_trace_is_enabled(void) {
    
    return (trace_state == NXT_TRACE_ENABLED);

}


/*
 * ============================================================================
 * Record Trace Event
 * ============================================================================
 *
 * This is the main trace entry point.
 *
 * Execution time must remain deterministic.
 *
 *
 * Event creation:
 *
 *
 * +-------------+
 * | Event ID    |
 * +-------------+
 * | Timestamp   |
 * +-------------+
 * | CPU ID      |
 * +-------------+
 * | Object      |
 * +-------------+
 * | Param0      |
 * +-------------+
 * | Param1      |
 * +-------------+
 *
 */
void nxt_trace_event(
        nxt_trace_event_id_t event,
  const nxt_object_header_t  *object,
        uint32_t p0,
        uint32_t p1) {

#if (NXT_CONFIG_TRACE_ENABLE)
    if(trace_state != NXT_TRACE_ENABLED) {
        return;
    }

    nxt_trace_event_t packet;

    /* Clear event. */
    memset( &packet, 0, sizeof(packet));

    packet.event_id  = (uint16_t)event;
    packet.timestamp = nxt_trace_get_timestamp();

    /* SMP support. Currently Cortex-M single core. */
    packet.cpu_id      = 0;

    if(object != NULL) {
        packet.object_id   = object->id;
        packet.object_type = object->type;
    }

    packet.param0 = p0;
    packet.param1 = p1;

    uint32_t state = nxt_kernel_enter_critical();
    /* Store event. */
    nxt_trace_buffer_push(&packet);

    nxt_kernel_exit_critical(state);

#else

    (void)event;
    (void)object;
    (void)p0;
    (void)p1;

#endif

}


/*
 * ============================================================================
 * Flush Trace Data
 * ============================================================================
 *
 * Future:
 *      - UART transmit
 *      - RTT write
 *      - USB streaming
 */
void nxt_trace_flush(void)
{

#if NXT_CONFIG_TRACE_ENABLE

    nxt_trace_event_t event;

    while(nxt_trace_read(&event))
    {

#if NXT_CONFIG_TRACE_ITM

        nxt_trace_backend_write(
            (uint8_t *)&event,
            sizeof(event));

#endif
    }

#endif
}



/*
 * ============================================================================
 * Timestamp Provider
 * ============================================================================
 *
 * Current implementation:
 *
 *      Placeholder.
 *
 *
 * Future implementations:
 *
 *      Cortex-M:
 *
 *          DWT->CYCCNT
 *
 *
 *      Cortex-A:
 *
 *          Generic Timer
 *
 */


static uint32_t
nxt_trace_get_timestamp(void)
{

#if defined(NXT_CONFIG_TRACE_TIMESTAMP_DWT)
    /* Get DWT cycles */
    return nxt_port_get_timestamp();
#else


    /* Get kernel tick */

    static uint32_t counter = 0;


    return nxt_kernel_get_tick();

#endif

}



/*
 * ============================================================================
 * Ring Buffer Insert
 * ============================================================================
 *
 * Lock-free single producer implementation.
 *
 * Behaviour:
 * If buffer is full:
 *      Oldest event overwritten.
 *
 * This avoids blocking the kernel.
 *
 */
static bool
nxt_trace_buffer_push(
        const nxt_trace_event_t *event)
{

    uint32_t index;

    index = trace_buffer_ctrl.write_index;

    trace_buffer[index] = *event;
    trace_buffer_ctrl.write_index++;


    if(trace_buffer_ctrl.write_index >=
       NXT_CONFIG_TRACE_BUFFER_SIZE) {
        trace_buffer_ctrl.write_index = 0;
    }

    if(trace_buffer_ctrl.count <
       NXT_CONFIG_TRACE_BUFFER_SIZE) {
        trace_buffer_ctrl.count++;
    }
    else {
        /* Overwrite oldest event. */
        trace_buffer_ctrl.read_index++;

        if(trace_buffer_ctrl.read_index >=
           NXT_CONFIG_TRACE_BUFFER_SIZE) {
            trace_buffer_ctrl.read_index = 0;
        }
    }

    return true;
}

bool nxt_trace_read(
        nxt_trace_event_t *event)
{

    if(event == NULL) {
        return false;
    }

    if(trace_buffer_ctrl.count == 0) {
        return false;
    }

    *event = trace_buffer[trace_buffer_ctrl.read_index];

    trace_buffer_ctrl.read_index++;

    if(trace_buffer_ctrl.read_index >=
       NXT_CONFIG_TRACE_BUFFER_SIZE) {
        trace_buffer_ctrl.read_index = 0;
    }

    trace_buffer_ctrl.count--;

    return true;

}
