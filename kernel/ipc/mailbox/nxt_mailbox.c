/******************************************************************************
 * @file    nxt_mailbox.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 *
 * @brief   Implements the kernel's single-slot copy mailbox.
 *
 * @details
 * Registers mailbox metadata around caller-owned storage and provides direct
 * fixed-size copy, consume, peek, clear, state, and statistics operations.
 * A send never blocks and replaces any unread message already in the slot.
 *
 * @note
 * Timeout parameters and the initialized wait list are currently unused.
 * No destroy/unregister operation is provided by this component.
 *
 * @warning
 * State, storage, and counters are updated without a critical section. Callers
 * must serialize concurrent access and must not use the API from an interrupt
 * concurrently with task-context operations.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/


#include "nxt_mailbox.h"

#include <string.h>


/* ============================================================================
 * Create Mailbox
 * ==========================================================================
 */


/* Bind caller storage, reset state/statistics, and register object metadata. */
nxt_kernel_status_t
nxt_mailbox_create(
        nxt_mailbox_t *mailbox,
        void *buffer,
        uint32_t size)
{

    if ((mailbox == NULL) ||
        (buffer == NULL)) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (size == 0U) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* Initialize kernel object */

    nxt_kernel_status_t status;

    status = nxt_object_init(
                &mailbox->obj_header,
                NXT_OBJECT_MAILBOX,
                NXT_PRIV_KERNEL,
                NXT_PERM_NONE,
                NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC);

    if (status != NXT_KERNEL_OK) {
        return status;
    }


    mailbox->buffer = buffer;
    mailbox->size = size;
    mailbox->state = NXT_MAILBOX_EMPTY;

    memset( &mailbox->stats, 0, sizeof(mailbox->stats));

    /* Initialize wait list, Blocking support will use this later. */
    nxt_list_init(&mailbox->wait_list);

    status = nxt_object_register(&mailbox->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * Send Message
 * ==========================================================================
 */
/* Ignore timeout and overwrite the single stored message when already full. */
nxt_kernel_status_t
nxt_mailbox_send(
        nxt_mailbox_t *mailbox,
        const void *message,
        uint32_t timeout)
{

    (void)timeout;

    if ((mailbox == NULL) ||
        (message == NULL)) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_object_is_valid(
                &mailbox->obj_header,
                NXT_OBJECT_MAILBOX);

    if (status != NXT_KERNEL_OK) {
        return status;
    }

    /* Existing message overwritten */
    if (mailbox->state == NXT_MAILBOX_FULL) {
        mailbox->stats.overwrite_count++;
    }

    memcpy(mailbox->buffer, message, mailbox->size);

    mailbox->state = NXT_MAILBOX_FULL;
    mailbox->stats.send_count++;

    /* Future: wake waiting receiver */

    return NXT_KERNEL_OK;
}



/* ============================================================================
 * Receive Message
 * ==========================================================================
 */
/* Ignore timeout, fail immediately when empty, or copy and consume the slot. */
nxt_kernel_status_t
nxt_mailbox_receive(
        nxt_mailbox_t *mailbox,
        void *message,
        uint32_t timeout)
{

    (void)timeout;

    if ((mailbox == NULL) ||
        (message == NULL)) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_object_is_valid(
                &mailbox->obj_header,
                NXT_OBJECT_MAILBOX);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    if (mailbox->state == NXT_MAILBOX_EMPTY) {
        mailbox->stats.receive_fail++;

        return NXT_KERNEL_TIMEOUT;
    }


    memcpy(message, mailbox->buffer, mailbox->size);

    /* Reading removes message */
    mailbox->state = NXT_MAILBOX_EMPTY;
    mailbox->stats.receive_count++;

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Peek
 * ==========================================================================
 */
/* Copy the slot without validation, consumption, or statistics updates. */
nxt_kernel_status_t
nxt_mailbox_peek(
        nxt_mailbox_t *mailbox,
        void *message)
{

    if ((mailbox == NULL) ||
        (message == NULL)) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (mailbox->state == NXT_MAILBOX_EMPTY) {
        return NXT_KERNEL_TIMEOUT;
    }

    memcpy(message, mailbox->buffer, mailbox->size);

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Clear
 * ==========================================================================
 */
/* Empty the slot and erase exactly the configured storage size. */
nxt_kernel_status_t
nxt_mailbox_clear(
        nxt_mailbox_t *mailbox)
{

    if (mailbox == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    mailbox->state = NXT_MAILBOX_EMPTY;

    memset(mailbox->buffer, 0, mailbox->size);

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Get State
 * ==========================================================================
 */

/* Return EMPTY for NULL; otherwise expose state without object validation. */
nxt_mailbox_state_t
nxt_mailbox_get_state(
        const nxt_mailbox_t *mailbox)
{

    if (mailbox == NULL) {
        return NXT_MAILBOX_EMPTY;
    }

    return mailbox->state;
}


/* ============================================================================
 * Statistics
 * ==========================================================================
 */

/* Expose internal counters directly for the lifetime of the mailbox object. */
const nxt_mailbox_stats_t *
nxt_mailbox_get_stats(
        const nxt_mailbox_t *mailbox)
{

    if (mailbox == NULL) {
        return NULL;
    }

    return &mailbox->stats;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
