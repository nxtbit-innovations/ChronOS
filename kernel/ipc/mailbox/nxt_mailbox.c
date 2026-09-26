/******************************************************************************
 * @file    nxt_mailbox.c
 * @author  NxtCore-SRT
 *
 * @brief   Kernel mailbox implementation.
 *
 * Features:
 *  - Static memory mailbox
 *  - Single message storage
 *  - Message overwrite
 *  - Object validation
 *  - Statistics
 *
 ******************************************************************************/


#include "nxt_mailbox.h"

#include <string.h>


/* ============================================================================
 * Create Mailbox
 * ==========================================================================
 */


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

const nxt_mailbox_stats_t *
nxt_mailbox_get_stats(
        const nxt_mailbox_t *mailbox)
{

    if (mailbox == NULL) {
        return NULL;
    }

    return &mailbox->stats;
}