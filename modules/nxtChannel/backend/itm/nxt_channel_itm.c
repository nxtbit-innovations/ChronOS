/**
 * ============================================================================
 * @file    nxt_trace_itm.c
 *
 * @brief   NxTrace ITM/SWO Transport Backend
 *
 * ============================================================================
 *
 * This module implements the ITM backend for NxTrace.
 *
 * Responsibilities:
 *      - Initialize ITM transport
 *      - Send trace bytes through ITM
 *
 * This module DOES NOT:
 *      - Create trace events
 *      - Manage trace buffer
 *      - Decode trace packets
 * ============================================================================
 */

#include "nxt_config.h"
#include "nxt_trace_backend.h"
#include "nxt_port.h"




#if (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_ITM)

/*
 * ============================================================================
 * ITM Backend Configuration
 * ============================================================================
 */
#ifndef NXT_TRACE_ITM_PORT
#define NXT_TRACE_ITM_PORT     0U
#endif


/**
 * ============================================================================
 * Initialize ITM backend
 * ============================================================================
 * ITM hardware initialization is handled by the port layer because
 * register access is CPU dependent.
 */
static void nxt_trace_itm_init(void) {

    nxt_port_trace_init();

}


/**
 * ============================================================================
 * Write trace data
 * ============================================================================
 * The trace core provides a complete event packet.
 */
static bool nxt_trace_itm_write( const uint8_t *data, uint32_t length) {

    if(data == NULL || length == 0U) {
        return false;
    }

    nxt_port_trace_write( data, length);

    return true;
}


/**
 * ============================================================================
 * Flush ITM backend
 * ============================================================================
 * ITM is a streaming peripheral.
 */

static void nxt_trace_itm_flush(void) {

    /*
     * Nothing required.
     */

}

/*
 * ============================================================================
 * ITM Backend Instance
 * ============================================================================
 */

 const nxt_trace_backend_t
nxt_trace_itm_backend =
{
    /* Initialization. */
    .init = nxt_trace_itm_init,

    /* Data transmission. */
    .write = nxt_trace_itm_write,

    /* Flush. */
    .flush = nxt_trace_itm_flush,

    /* Backend capabilities. */
    .capabilities = NXT_TRACE_CAP_BINARY
                  | NXT_TRACE_CAP_STREAMING
                  | NXT_TRACE_CAP_HW_TIMESTAMP
                  | NXT_TRACE_CAP_DEBUGGER,

    /* Backend name. */
    .name = "ITM"
};

#endif
