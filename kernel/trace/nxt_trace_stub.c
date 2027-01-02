
/******************************************************************************
 * @file    nxt_trace_stub.c
 * @brief   Stub implementation of the ChronOS internal trace interface.
 *
 * @details
 * Provides empty implementations of the kernel-facing trace functions
 * when the NxtTrace module is disabled.
 *
 * This file is compiled only when CHRONOS_BUILD_TRACE is disabled.
 *
 * Responsibilities:
 *   - Provide trace lifecycle function stubs.
 *   - Provide the trace event function stub.
 *   - Prevent unresolved trace symbols when the module is excluded.
 *
 * @copyright
 * Copyright (c) 2027 NxtBits Innovations.
 * All rights reserved.
 ******************************************************************************/

/* ============================================================================
 * Includes
 * ============================================================================
 */

#include "nxt_trace_internal.h"


/* ============================================================================
 * Trace Lifecycle
 * ============================================================================
 */

/**
 * @brief Initializes the trace subsystem.
 *
 * @note No operation is performed because the NxtTrace module is disabled.
 */
void nxt_trace_init(void)
{
    /* Trace module is not included. */
}


/**
 * @brief Enables trace recording.
 *
 * @note No operation is performed because the NxtTrace module is disabled.
 */
void nxt_trace_enable(void)
{
    /* Trace module is not included. */
}

/**
 * @brief Flushes pending trace data.
 *
 * @note No operation is performed because the NxtTrace module is disabled.
 */
void nxt_trace_flush(void)
{
    /* Trace module is not included. */
}

/* ============================================================================
 * Trace Event Recording
 * ============================================================================
 */

/**
 * @brief Records a trace event.
 *
 * @param event  Trace event identifier.
 * @param object Associated kernel object, or NULL.
 * @param p0     First event parameter.
 * @param p1     Second event parameter.
 *
 * @note No operation is performed because the NxtTrace module is disabled.
 */
void nxt_trace_event(
        nxt_trace_event_id_t       event,
        const nxt_object_header_t *object,
        uint32_t                   p0,
        uint32_t                   p1)
{
    (void)event;
    (void)object;
    (void)p0;
    (void)p1;
}


/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
