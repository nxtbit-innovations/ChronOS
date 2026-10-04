/******************************************************************************
 * @file    nxt_mailbox.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 *
 * @brief   Kernel single-slot mailbox interface.
 *
 * @details
 * A mailbox copies one fixed-size message into caller-supplied storage. Sending
 * to a full mailbox overwrites the existing message, while receiving consumes
 * the stored message. Statistics record sends, receives, overwrites, and empty
 * receive attempts.
 *
 * @note
 * The current implementation is non-blocking: send and receive timeout values
 * are ignored, and the embedded wait list is reserved for future use.
 *
 * @warning
 * Mailbox operations contain no critical sections and are not safe for
 * concurrent task/ISR access without external synchronization. The caller
 * owns the message buffer and must keep it valid for the mailbox lifetime.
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

#include "nxt_kernel.h"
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



/* ============================================================================
 * API
 * ==========================================================================
 */


/**
 * @brief Initializes and registers a single-slot mailbox.
 *
 * @param[out] mailbox Caller-owned mailbox object to initialize.
 * @param[in,out] buffer Caller-owned message storage retained by the mailbox.
 * @param[in] size Fixed number of bytes copied by send, receive, and peek.
 *
 * @retval NXT_KERNEL_OK Mailbox initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p buffer is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM @p size is zero.
 * @return An error from object initialization or registration.
 *
 * @note Statistics are cleared and the mailbox starts EMPTY.
 * @warning @p size is not checked against NXT_MAILBOX_MAX_SIZE. The storage at
 *          @p buffer must contain at least @p size bytes for the entire mailbox
 *          lifetime.
 */
nxt_kernel_status_t
nxt_mailbox_create(
        nxt_mailbox_t *mailbox,
        void *buffer,
        uint32_t size);



/**
 * @brief Copies a message into the mailbox, overwriting any unread message.
 *
 * @param[in,out] mailbox Initialized mailbox object.
 * @param[in] message Source buffer containing at least mailbox->size bytes.
 * @param[in] timeout Ignored by the current implementation.
 * @retval NXT_KERNEL_OK Message copied and state set to FULL.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @return An error from nxt_object_is_valid().
 *
 * @note Sending to a FULL mailbox increments overwrite_count before replacing
 *       the stored bytes. send_count is incremented after every successful copy.
 *
 */
nxt_kernel_status_t
nxt_mailbox_send(
        nxt_mailbox_t *mailbox,
        const void *message,
        uint32_t timeout);



/**
 * @brief Copies and consumes the current mailbox message.
 * @param[in,out] mailbox Initialized mailbox object.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 * @param[in] timeout Ignored by the current implementation.
 * @retval NXT_KERNEL_OK Message copied and state changed to EMPTY.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @retval NXT_KERNEL_TIMEOUT Mailbox is empty; returned immediately.
 * @return An error from nxt_object_is_valid().
 */
nxt_kernel_status_t
nxt_mailbox_receive(
        nxt_mailbox_t *mailbox,
        void *message,
        uint32_t timeout);



/**
 * @brief Copies the current message without consuming it.
 *
 * @param[in] mailbox Mailbox to inspect.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 * @retval NXT_KERNEL_OK Message copied; mailbox remains FULL.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @retval NXT_KERNEL_TIMEOUT Mailbox is empty.
 * @warning This function does not validate the object header.
 *
 */
nxt_kernel_status_t
nxt_mailbox_peek(
        nxt_mailbox_t *mailbox,
        void *message);



/**
 * @brief Marks a mailbox empty and zeroes its backing storage.
 * @param[in,out] mailbox Mailbox to clear.
 * @retval NXT_KERNEL_OK State cleared and mailbox->size bytes zeroed.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox is NULL.
 * @warning This function does not validate the object header or buffer pointer.
 */
nxt_kernel_status_t
nxt_mailbox_clear(
        nxt_mailbox_t *mailbox);



/**
 * @brief Returns the mailbox's current slot state.
 * @param[in] mailbox Mailbox to query.
 * @return Stored mailbox state, or NXT_MAILBOX_EMPTY when @p mailbox is NULL.
 * @warning This function does not validate the object header.
 */
nxt_mailbox_state_t
nxt_mailbox_get_state(
        const nxt_mailbox_t *mailbox);



/**
 * @brief Returns read-only access to the mailbox statistics.
 * @param[in] mailbox Mailbox to query.
 * @return Pointer to statistics stored inside @p mailbox, or NULL when the
 *         mailbox pointer is NULL.
 * @warning The returned pointer becomes invalid with the mailbox storage and
 *          may change asynchronously if callers do not serialize operations.
 */
const nxt_mailbox_stats_t *
nxt_mailbox_get_stats(
        const nxt_mailbox_t *mailbox);



#ifdef __cplusplus
}
#endif


#endif /* NXT_MAILBOX_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
