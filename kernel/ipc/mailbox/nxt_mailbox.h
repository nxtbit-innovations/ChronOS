/******************************************************************************
 * @file    nxt_mailbox.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 *
 * @brief   Kernel single-slot mailbox interface.
 *
 * @details
 * Public task services are declared in nxt_api.h; include that header to call
 * this component through the validated user API.
 *
 * A mailbox copies one fixed-size message into caller-supplied storage. Sending
 * to a full mailbox overwrites the existing message, while receiving consumes
 * the stored message. Statistics record sends, receives, overwrites, and empty
 * receive attempts.
 *
 * @note
 * The current implementation is non-blocking: send and receive timeouts
 * must be NXT_NO_WAIT, and the embedded wait list is reserved for future use.
 *
 * @warning
 * Public operations require Thread mode with interrupts enabled and validate
 * object access through SVC. Backends serialize copies with kernel critical
 * sections. The caller owns storage throughout the mailbox lifetime.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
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

#include "nxt_kernel_status.h"
#include "nxt_object.h"
#include "nxt_list.h"
#include "nxt_kernel_status.h"


/* ============================================================================
 * Configuration
 * ==========================================================================
 */


#ifndef NXT_MAILBOX_MAX_SIZE
/**
 * @brief Nominal maximum mailbox message size, in bytes.
 * @warning nxt_mailbox_create() does not currently enforce this limit.
 */
#define NXT_MAILBOX_MAX_SIZE   64U
#endif


/* ============================================================================
 * Mailbox State
 * ==========================================================================
 */

/** @brief Indicates whether the mailbox currently contains a message. */
typedef enum
{
    NXT_MAILBOX_EMPTY = 0, /**< No message is available. */
    NXT_MAILBOX_FULL /**< One message is available. */
}
nxt_mailbox_state_t;


/* ============================================================================
 * Statistics
 * ==========================================================================
 */

/** @brief Cumulative mailbox operation counters. */
typedef struct
{
    uint32_t send_count; /**< Successful send operations. */
    uint32_t receive_count; /**< Successful consuming receives. */
    uint32_t overwrite_count; /**< Sends that replaced an unread message. */
    uint32_t send_fail; /**< Reserved send-failure count; currently unchanged. */
    uint32_t receive_fail; /**< Receives attempted while the mailbox was empty. */

}
nxt_mailbox_stats_t;


/* ============================================================================
 * Mailbox Object
 * ==========================================================================
 */


/** @brief Single-message mailbox backed by caller-owned storage. */
typedef struct
{
    nxt_object_header_t obj_header; /**< Kernel validation and registry metadata. */
    void *buffer; /**< Caller-owned storage for exactly one message. */
    uint32_t size; /**< Fixed number of bytes copied per operation. */
    nxt_mailbox_state_t state; /**< EMPTY or FULL slot state. */

    /*
     * Waiting tasks
     *
     * Future:
     * - sender wait list
     * - receiver wait list
     */
    nxt_list_t wait_list; /**< Reserved waiter list; currently unused. */

    nxt_mailbox_stats_t stats; /**< Operation counters owned by this mailbox. */

}
nxt_mailbox_t;


/*==============================================================================
 *                       PRIVATE COMPONENT IMPLEMENTATION
 *============================================================================*/

/**
 * @note These privileged backends are for validated kernel callers. Public
 *       task code includes nxt_api.h for service declarations and wrappers.
 */

/** @brief Initialize and register a single-slot mailbox. */
nxt_kernel_status_t __nxt_internal_mailbox_create(
    nxt_mailbox_t *mailbox,
    void *buffer,
    uint32_t size
);

/** @brief Copies a message into the mailbox, overwriting any unread message. */
nxt_kernel_status_t __nxt_internal_mailbox_send(
    nxt_mailbox_t *mailbox,
    const void *message,
    uint32_t timeout
);

/** @brief Copies and consumes the current mailbox message. */
nxt_kernel_status_t __nxt_internal_mailbox_receive(
    nxt_mailbox_t *mailbox,
    void *message,
    uint32_t timeout
);

/** @brief Copies the current message without consuming it. */
nxt_kernel_status_t __nxt_internal_mailbox_peek(
    nxt_mailbox_t *mailbox,
    void *message
);

/** @brief Marks a mailbox empty and zeroes its backing storage. */
nxt_kernel_status_t __nxt_internal_mailbox_clear(
    nxt_mailbox_t *mailbox
);

/** @brief Returns the mailbox's current slot state. */
nxt_mailbox_state_t __nxt_internal_mailbox_get_state(
    const nxt_mailbox_t *mailbox
);

/** @brief Returns read-only access to the mailbox statistics. */
const nxt_mailbox_stats_t * __nxt_internal_mailbox_get_stats(
    const nxt_mailbox_t *mailbox
);


#ifdef __cplusplus
}
#endif


#endif /* NXT_MAILBOX_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
