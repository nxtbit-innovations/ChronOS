/******************************************************************************
 * @file    nxt_channel_itm.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Legacy NxTrace ITM/SWO backend implementation.
 *
 * @details
 * This file adapts the processor port's trace initialization and write hooks
 * to nxt_trace_backend_t. It does not currently implement the nxt_channel_t
 * operation table expected by the generic NxtChannel router.
 *
 * @note Compilation is guarded by the legacy NXT_CONFIG_TRACE_BACKEND and
 *       NXT_TRACE_BACKEND_ITM symbols rather than CONFIG_NXT_CHANNEL_ITM.
 *
 * @warning The required nxt_trace_backend.h interface and the
 *          nxt_channel_itm symbols referenced by the generic router are not
 *          present in this component.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "chronos_config.h"
#include "nxt_trace_backend.h"
#include "nxt_port.h"




#if (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_ITM)

/*
 * ============================================================================
 * ITM Backend Configuration
 * ============================================================================
 */
#ifndef NXT_TRACE_ITM_PORT
/** @brief Legacy ITM stimulus-port selection; unused by this implementation. */
#define NXT_TRACE_ITM_PORT     0U
#endif


/**
 * @brief Initialize CPU-specific trace hardware through the port layer.
 */
static void nxt_trace_itm_init(void) {

    nxt_port_trace_init();

}


/**
 * @brief Forward one complete trace packet to the port's ITM writer.
 *
 * @param[in] data   Trace packet bytes.
 * @param[in] length Packet size in bytes.
 *
 * @retval true  The arguments were non-null and nonzero and the port function
 *               was called.
 * @retval false @p data was NULL or @p length was zero.
 *
 * @warning A true result does not prove that hardware accepted the bytes;
 *          nxt_port_trace_write() has no status return.
 */
static bool nxt_trace_itm_write( const uint8_t *data, uint32_t length) {

    if(data == NULL || length == 0U) {
        return false;
    }

    nxt_port_trace_write( data, length);

    return true;
}


/**
 * @brief Complete the trace-backend flush operation.
 *
 * @details ITM is treated as a streaming peripheral, so no action is taken.
 */

static void nxt_trace_itm_flush(void) {

    /*
     * Nothing required.
     */

}

/**
 * @brief Legacy trace-backend operation table for ITM/SWO output.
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
