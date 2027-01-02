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
 * Message copies and state updates use a kernel critical section. Copies
 * contribute to the interrupt-masked duration.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/


#include "nxt_mailbox.h"
#include "nxt_kernel.h"
#include "nxt_trace_internal.h"

#include <string.h>


/* ============================================================================
 * Create Mailbox
 * ==========================================================================
 */


/* Bind caller storage, reset state/statistics, and register object metadata. */
nxt_kernel_status_t
__nxt_internal_mailbox_create(
        nxt_mailbox_t *mailbox,
        void *buffer,
        uint32_t size)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if ((mailbox == NULL) ||
        (buffer == NULL)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (size == 0U) {
        nxt_kernel_exit_critical(irq_state);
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
        nxt_kernel_exit_critical(irq_state);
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
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MAILBOX_CREATE,
        &mailbox->obj_header,
        size,
        NXT_MAILBOX_EMPTY);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}


/* ============================================================================
 * Send Message
 * ==========================================================================
 */
/* Require an immediate request; overwrite the stored message when already full. */
nxt_kernel_status_t
__nxt_internal_mailbox_send(
        nxt_mailbox_t *mailbox,
        const void *message,
        uint32_t timeout)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if (timeout != NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    if ((mailbox == NULL) ||
        (message == NULL)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_object_is_valid(
                &mailbox->obj_header,
                NXT_OBJECT_MAILBOX);

    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    /* Existing message overwritten */
    if (mailbox->state == NXT_MAILBOX_FULL) {
        mailbox->stats.overwrite_count++;
    }

    memcpy(mailbox->buffer, message, mailbox->size);

    mailbox->state = NXT_MAILBOX_FULL;
    mailbox->stats.send_count++;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MAILBOX_SEND,
        &mailbox->obj_header,
        NXT_KERNEL_OK,
        mailbox->stats.overwrite_count);

    /* Future: wake waiting receiver */

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}


/* ============================================================================
 * Receive Message
 * ==========================================================================
 */
/* Require an immediate request; fail when empty or copy and consume the slot. */
nxt_kernel_status_t
__nxt_internal_mailbox_receive(
        nxt_mailbox_t *mailbox,
        void *message,
        uint32_t timeout)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if (timeout != NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    if ((mailbox == NULL) ||
        (message == NULL)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_kernel_status_t status;

    status = nxt_object_is_valid(
                &mailbox->obj_header,
                NXT_OBJECT_MAILBOX);
    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    if (mailbox->state == NXT_MAILBOX_EMPTY) {
        mailbox->stats.receive_fail++;

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MAILBOX_RECEIVE,
            &mailbox->obj_header,
            NXT_KERNEL_TIMEOUT,
            mailbox->state);

        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_TIMEOUT;
    }


    memcpy(message, mailbox->buffer, mailbox->size);

    /* Reading removes message */
    mailbox->state = NXT_MAILBOX_EMPTY;
    mailbox->stats.receive_count++;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MAILBOX_RECEIVE,
        &mailbox->obj_header,
        NXT_KERNEL_OK,
        mailbox->state);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Peek
 * ==========================================================================
 */
/* Copy the slot without validation, consumption, or statistics updates. */
nxt_kernel_status_t
__nxt_internal_mailbox_peek(
        nxt_mailbox_t *mailbox,
        void *message)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if ((mailbox == NULL) ||
        (message == NULL)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if (mailbox->state == NXT_MAILBOX_EMPTY) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_TIMEOUT;
    }

    memcpy(message, mailbox->buffer, mailbox->size);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MAILBOX_PEEK,
        &mailbox->obj_header,
        NXT_KERNEL_OK,
        mailbox->state);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Clear
 * ==========================================================================
 */
/* Empty the slot and erase exactly the configured storage size. */
nxt_kernel_status_t
__nxt_internal_mailbox_clear(
        nxt_mailbox_t *mailbox)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if (mailbox == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    mailbox->state = NXT_MAILBOX_EMPTY;

    memset(mailbox->buffer, 0, mailbox->size);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MAILBOX_CLEAR,
        &mailbox->obj_header,
        NXT_KERNEL_OK,
        mailbox->state);

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Get State
 * ==========================================================================
 */

/* Return EMPTY for NULL; otherwise expose state without object validation. */
nxt_mailbox_state_t
__nxt_internal_mailbox_get_state(
        const nxt_mailbox_t *mailbox)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    if (mailbox == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_MAILBOX_EMPTY;
    }

    nxt_mailbox_state_t snapshot = mailbox->state;
    nxt_kernel_exit_critical(irq_state);
    return snapshot;
}


/* ============================================================================
 * Statistics
 * ==========================================================================
 */

/* Expose internal counters directly for the lifetime of the mailbox object. */
const nxt_mailbox_stats_t *
__nxt_internal_mailbox_get_stats(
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
