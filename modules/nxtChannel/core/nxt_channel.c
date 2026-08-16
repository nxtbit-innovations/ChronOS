/**
 * ============================================================================
 * @file    nxt_channel.c
 *
 * @brief   NxChannel Generic Communication Channel Implementation
 * ============================================================================
 *
 * This module provides the generic NxChannel interface.
 *
 * NxChannel maintains the configured physical communication channels while
 * allowing each physical backend to expose multiple logical channels.
 *
 * Example:
 *
 *      RTT
 *       |
 *       +-- TRACE
 *       +-- CONTROL
 *       +-- RESPONSE
 *       +-- TEST
 *
 * The NxChannel layer does not interpret the contents of the data.
 *
 * ============================================================================
 */

#include "nxt_channel.h"

#include <stdbool.h>
#include <stddef.h>

/* ============================================================================
 * Configuration
 * ============================================================================ */

#ifndef NXT_CONFIG_CHANNEL_RTT
#define NXT_CONFIG_CHANNEL_RTT    1
#endif

#ifndef NXT_CONFIG_CHANNEL_ITM
#define NXT_CONFIG_CHANNEL_ITM    0
#endif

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

typedef struct
{
    nxt_channel_id_t  id;
    nxt_channel_t    *channel;
} nxt_channel_table_entry_t;


/* ============================================================================
 * Channel Table
 * ============================================================================ */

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


#define NXT_CHANNEL_TABLE_COUNT \
    (sizeof(nxt_channel_table) / sizeof(nxt_channel_table[0]))

/* ============================================================================
 * Internal State
 * ============================================================================ */

static bool
nxt_channel_initialized = false;


/* ============================================================================
 * Find Channel
 * ============================================================================ */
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


/* ============================================================================
 * Initialize Channel
 * ============================================================================ */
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

    /*
     * If this physical channel has already been initialized, do not
     * initialize it again just because another logical channel uses it.
     */
    // if (nxt_channel_initialized) {
    //     return NXT_CHANNEL_STATUS_OK;
    // }

    status = channel->ops->init();
    if (status != NXT_CHANNEL_STATUS_OK) {
        return NXT_CHANNEL_STATUS_ERROR;
    }

    return NXT_CHANNEL_STATUS_OK;

}


/* ============================================================================
 * Deinitialize Channel
 * ============================================================================ */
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


/*
 * ============================================================================
 * Write
 * ============================================================================
 */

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


/*
 * ============================================================================
 * Read
 * ============================================================================
 */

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


/*
 * ============================================================================
 * Flush
 * ============================================================================
 */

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


/*
 * ============================================================================
 * RX Available
 * ============================================================================
 */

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

/*
 * ============================================================================
 * Command Response
 * ============================================================================
 */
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


/* ============================================================================
 * Channel Lookup
 * ============================================================================ */
nxt_channel_t *
nxt_channel_get(
    nxt_channel_id_t channel_id)
{
    return nxt_channel_find(channel_id);
}


/*
 * ============================================================================
 * Get Trace Channel
 * ============================================================================
 */

nxt_channel_t *
nxt_channel_get_trace(void)
{
    return nxt_channel_find(
        NXT_CHANNEL_ID_TRACE
    );
}


/*
 * ============================================================================
 * Get Control Channel
 * ============================================================================
 */

nxt_channel_t *
nxt_channel_get_control(void)
{
    return nxt_channel_find(
        NXT_CHANNEL_ID_CONTROL
    );
}



/*
 * ============================================================================
 * Channel Capabilities
 * ============================================================================
 */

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


/*
 * ============================================================================
 * Channel Type
 * ============================================================================
 */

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


/*
 * ============================================================================
 * Channel Name
 * ============================================================================
 */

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


/*
 * ============================================================================
 * Check Capability
 * ============================================================================
 */

bool
nxt_channel_has_capability(
    nxt_channel_id_t channel_id,
    uint32_t capability)
{
    uint32_t capabilities;

    capabilities = nxt_channel_capabilities(channel_id);

    return ((capabilities & capability) == capability);
}
