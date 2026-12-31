/******************************************************************************
 * @file    nxt_channel.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Logical-to-physical channel routing implementation.
 *
 * @details
 * This module resolves logical channel IDs through a compile-time table and
 * forwards each operation to the selected physical backend. It deliberately
 * leaves data validation, buffering, synchronization, and protocol semantics
 * to that backend.
 *
 * The default build maps trace and control IDs to the same RTT instance.
 * Initialization is currently forwarded on every request; the legacy module
 * initialization flag is cleared by deinitialization but never set or read.
 *
 * @note Backend selection in this file uses NXT_CONFIG_CHANNEL_* macros with
 *       local defaults, independently of the CONFIG_NXT_CHANNEL_* Kconfig
 *       symbols used by the module's CMake file.
 *
 * @warning No locking or critical section protects dispatch or backend state.
 *          Concurrent-call safety is entirely backend-dependent.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_channel.h"

#include <stdbool.h>
#include <stddef.h>

/* ============================================================================
 * Configuration
 * ============================================================================ */

/** @brief Enable the RTT route when no build override is supplied. */
#ifndef NXT_CONFIG_CHANNEL_RTT
#define NXT_CONFIG_CHANNEL_RTT    1
#endif

/** @brief Enable the ITM route when no build override is supplied. */
#ifndef NXT_CONFIG_CHANNEL_ITM
#define NXT_CONFIG_CHANNEL_ITM    0
#endif

/** @brief Enable the UART route when no build override is supplied. */
#ifndef NXT_CONFIG_CHANNEL_UART
#define NXT_CONFIG_CHANNEL_UART   0
#endif


/* ============================================================================
 * External Channel Backends
 * ============================================================================ */

#if NXT_CONFIG_CHANNEL_RTT

#include "nxt_channel_rtt.h"

extern const nxt_channel_ops_t
nxt_channel_rtt_ops;

extern nxt_channel_t
nxt_channel_rtt;

#endif


#if NXT_CONFIG_CHANNEL_ITM

#include "nxt_channel_itm.h"

extern const nxt_channel_ops_t
nxt_channel_itm_ops;

extern nxt_channel_t
nxt_channel_itm;

#endif


#if NXT_CONFIG_CHANNEL_UART

#include "nxt_channel_uart.h"

extern const nxt_channel_ops_t
nxt_channel_uart_ops;

extern nxt_channel_t
nxt_channel_uart;

#endif

/* ============================================================================
 * Channel Table Entry
 * ============================================================================
 * This is the important distinction between a physical channel and a
 * logical channel.
 */

/**
 * @brief Immutable mapping from a logical ID to a physical channel object.
 */
typedef struct
{
    nxt_channel_id_t  id;      /**< Logical endpoint used for lookup. */
    nxt_channel_t    *channel; /**< Physical backend serving the endpoint. */
} nxt_channel_table_entry_t;


/* ============================================================================
 * Channel Table
 * ============================================================================ */

/**
 * @brief Compile-time logical-channel routing table.
 *
 * @note Designated initializers leave unmapped indices zero-initialized. When
 *       multiple enabled backends designate the same logical ID, their table
 *       initializers conflict at compile time.
 */
static const nxt_channel_table_entry_t
nxt_channel_table[] =
{
#if NXT_CONFIG_CHANNEL_RTT
    [NXT_CHANNEL_ID_TRACE]    = { NXT_CHANNEL_ID_TRACE,    &nxt_channel_rtt},
    [NXT_CHANNEL_ID_CONTROL]  = { NXT_CHANNEL_ID_CONTROL,  &nxt_channel_rtt},
#endif
#if NXT_CONFIG_CHANNEL_ITM
    [NXT_CHANNEL_ID_TRACE]    = { NXT_CHANNEL_ID_TRACE, &nxt_channel_itm},
#endif
#if NXT_CONFIG_CHANNEL_UART
    [NXT_CHANNEL_ID_CLI]      = { NXT_CHANNEL_ID_CLI,   &nxt_channel_uart},
#endif
};


/** @brief Number of slots materialized in the routing table. */
#define NXT_CHANNEL_TABLE_COUNT \
    (sizeof(nxt_channel_table) / sizeof(nxt_channel_table[0]))

/* ============================================================================
 * Internal State
 * ============================================================================ */

/**
 * @brief Legacy initialization flag retained by the implementation.
 *
 * The current code only clears this flag after successful deinitialization;
 * no operation reads it or sets it to true.
 */
static bool
nxt_channel_initialized = false;


/* ============================================================================
 * Find Channel
 * ============================================================================ */
/**
 * @brief Resolve a logical channel through the immutable route table.
 *
 * @param[in] channel_id Logical endpoint to locate.
 *
 * @return Mapped backend pointer, or NULL if no entry matches.
 */
static nxt_channel_t *
nxt_channel_find(
    nxt_channel_id_t channel_id)
{
    uint32_t i;

    for (i = 0U; i < NXT_CHANNEL_TABLE_COUNT; i++) {
        if (nxt_channel_table[i].id == channel_id) {
            return nxt_channel_table[i].channel;
        }
    }

    return NULL;
}


/* Initialize the selected physical backend. Backend-specific failures are
 * intentionally collapsed to NXT_CHANNEL_STATUS_ERROR by this wrapper. */
nxt_channel_status_t
nxt_channel_init(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;
    nxt_channel_status_t status;

    channel = nxt_channel_find(channel_id);
    if (channel == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops->init == NULL) {
        return NXT_CHANNEL_STATUS_NOT_SUPPORTED;
    }

    /* Shared physical backends are reinitialized for each logical-ID call. */

    status = channel->ops->init();
    if (status != NXT_CHANNEL_STATUS_OK) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    return NXT_CHANNEL_STATUS_OK;

}


/* Deinitialize the selected backend and clear the legacy initialization flag
 * only when the backend reports success. */
nxt_channel_status_t
nxt_channel_deinit(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;
    nxt_channel_status_t status;

    channel = nxt_channel_find(channel_id);
    if (channel == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops->deinit == NULL) {
        return NXT_CHANNEL_STATUS_NOT_SUPPORTED;
    }

    status = channel->ops->deinit();
    if (status == NXT_CHANNEL_STATUS_OK) {
        nxt_channel_initialized = false;
    }

    return status;
}


/* Forward a write without imposing generic buffer validation. */

uint32_t
nxt_channel_write(
    nxt_channel_id_t channel_id,
    const uint8_t *data,
    uint32_t length)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if (channel == NULL) {
        return 0U;
    }

    if (channel->ops == NULL) {
        return 0U;
    }

    if (channel->ops->write == NULL) {
        return 0U;
    }

    return channel->ops->write(
        channel_id,
        data,
        length
    );
}


/* Forward a read; zero represents unavailable routing, unsupported operation,
 * no data, invalid backend arguments, or a backend-specific failure. */

uint32_t
nxt_channel_read(
    nxt_channel_id_t channel_id,
    uint8_t *data,
    uint32_t length)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);
    if (channel == NULL) {
        return 0U;
    }

    if (channel->ops == NULL) {
        return 0U;
    }

    if (channel->ops->read == NULL) {
        return 0U;
    }

    return channel->ops->read(
        channel_id,
        data,
        length
    );
}


/* Forward a flush request when the backend implements one. */

nxt_channel_status_t
nxt_channel_flush(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);
    if (channel == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops->flush == NULL) {
        return NXT_CHANNEL_STATUS_NOT_SUPPORTED;
    }

    return channel->ops->flush(channel_id);
}


/* Query receive readiness when the backend provides an explicit callback. */

bool
nxt_channel_rx_available(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if (channel == NULL) {
        return false;
    }

    if (channel->ops == NULL) {
        return false;
    }

    if (channel->ops->rx_available == NULL) {
        return false;
    }

    return channel->ops->rx_available(channel_id);
}

/* Publish a structured response through the selected backend. */
nxt_channel_status_t
nxt_channel_response(
    nxt_channel_id_t channel_id,
    uint32_t result,
    uint32_t data0,
    uint32_t data1)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if (channel == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops == NULL) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    if (channel->ops->response == NULL) {
        return NXT_CHANNEL_STATUS_NOT_SUPPORTED;
    }

    return channel->ops->response(
        channel_id,
        result,
        data0,
        data1
    );
}


/* Return the borrowed backend object used by the route table. */
nxt_channel_t *
nxt_channel_get(
    nxt_channel_id_t channel_id)
{
    return nxt_channel_find(channel_id);
}


/* Internal convenience lookup; this symbol is not declared by the public
 * header in the current component. */

nxt_channel_t *
nxt_channel_get_trace(void)
{
    return nxt_channel_find(
        NXT_CHANNEL_ID_TRACE
    );
}


/* Internal convenience lookup; this symbol is not declared by the public
 * header in the current component. */

nxt_channel_t *
nxt_channel_get_control(void)
{
    return nxt_channel_find(
        NXT_CHANNEL_ID_CONTROL
    );
}



/* Return the backend's advertised capability bitmap without runtime probing. */

uint32_t
nxt_channel_capabilities(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if ((channel == NULL) ||
        (channel->ops == NULL)) {
        return NXT_CHANNEL_CAP_NONE;
    }

    return channel->ops->capabilities;
}


/* Return the physical transport type recorded in the operation table. */

nxt_channel_type_t
nxt_channel_type(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if ((channel == NULL) ||
        (channel->ops == NULL)) {
        return NXT_CHANNEL_TYPE_NONE;
    }

    return (nxt_channel_type_t)channel->ops->type;
}


/* Return the backend-owned name pointer without copying it. */

const char *
nxt_channel_name(
    nxt_channel_id_t channel_id)
{
    nxt_channel_t *channel;

    channel = nxt_channel_find(channel_id);

    if ((channel == NULL) ||
        (channel->ops == NULL)) {
        return NULL;
    }

    return channel->ops->name;
}


/* Require every requested capability bit. A zero mask evaluates true. */

bool
nxt_channel_has_capability(
    nxt_channel_id_t channel_id,
    uint32_t capability)
{
    uint32_t capabilities;

    capabilities = nxt_channel_capabilities(channel_id);

    return ((capabilities & capability) == capability);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
