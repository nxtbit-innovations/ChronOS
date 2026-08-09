/******************************************************************************
 * @file    nxt_mailbox.h
 * @author  NxtCore-SRT
 *
 * @brief   Kernel mailbox communication object.
 *
 * Features:
 *  - Single message storage
 *  - Static memory support
 *  - Blocking receive
 *  - Timeout support
 *  - Object validation
 *  - Future ISR support
 *
 ******************************************************************************/


#ifndef NXT_MAILBOX_H
#define NXT_MAILBOX_H


#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ==========================================================================
 */


#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel.h"
#include "nxt_object.h"
#include "nxt_list.h"
#include "nxt_kernel_status.h"


/* ============================================================================
 * Configuration
 * ==========================================================================
 */


#ifndef NXT_MAILBOX_MAX_SIZE
#define NXT_MAILBOX_MAX_SIZE   64U
#endif



/* ============================================================================
 * Mailbox State
 * ==========================================================================
 */

typedef enum
{
    NXT_MAILBOX_EMPTY = 0,
    NXT_MAILBOX_FULL
}
nxt_mailbox_state_t;


/* ============================================================================
 * Statistics
 * ==========================================================================
 */

typedef struct
{

    uint32_t send_count;

    uint32_t receive_count;

    uint32_t overwrite_count;

    uint32_t send_fail;

    uint32_t receive_fail;

}
nxt_mailbox_stats_t;



/* ============================================================================
 * Mailbox Object
 * ==========================================================================
 */


typedef struct
{
    /* Common kernel object */
    nxt_object_header_t obj_header;

    /* User supplied message storage */
    void *buffer;

    /* Message size */
    uint32_t size;

    /* Current state */
    nxt_mailbox_state_t state;

    /*
     * Waiting tasks
     *
     * Future:
     * - sender wait list
     * - receiver wait list
     */
    nxt_list_t wait_list;

    /* Statistics */
    nxt_mailbox_stats_t stats;

}
nxt_mailbox_t;



/* ============================================================================
 * API
 * ==========================================================================
 */


/**
 * @brief Initialize mailbox.
 *
 * @param mailbox mailbox object
 * @param buffer  user supplied storage
 * @param size    message size
 *
 */
nxt_kernel_status_t
nxt_mailbox_create(
        nxt_mailbox_t *mailbox,
        void *buffer,
        uint32_t size);



/**
 * @brief Send message.
 *
 * If mailbox already contains message:
 * current message is overwritten.
 *
 */
nxt_kernel_status_t
nxt_mailbox_send(
        nxt_mailbox_t *mailbox,
        const void *message,
        uint32_t timeout);



/**
 * @brief Receive message.
 *
 */
nxt_kernel_status_t
nxt_mailbox_receive(
        nxt_mailbox_t *mailbox,
        void *message,
        uint32_t timeout);



/**
 * @brief Peek current message.
 *
 * Does not clear mailbox.
 *
 */
nxt_kernel_status_t
nxt_mailbox_peek(
        nxt_mailbox_t *mailbox,
        void *message);



/**
 * @brief Clear mailbox.
 *
 */
nxt_kernel_status_t
nxt_mailbox_clear(
        nxt_mailbox_t *mailbox);



/**
 * @brief Check mailbox state.
 *
 */
nxt_mailbox_state_t
nxt_mailbox_get_state(
        const nxt_mailbox_t *mailbox);



/**
 * @brief Get statistics.
 *
 */
const nxt_mailbox_stats_t *
nxt_mailbox_get_stats(
        const nxt_mailbox_t *mailbox);



#ifdef __cplusplus
}
#endif


#endif /* NXT_MAILBOX_H */