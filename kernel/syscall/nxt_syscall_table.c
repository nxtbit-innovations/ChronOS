/******************************************************************************
 * @file    nxt_syscall_table.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Immutable syscall routing and authorization table.
 *
 * @details
 * Maps each nxt_syscall_id_t index to a privileged handler, required privilege,
 * capability bitmap, argument-count metadata, and entry flags. Lookup is O(1).
 *
 * @note
 * Task validation uses USER_CALLABLE, KERNEL_ONLY and BOOTSTRAP.
 * Direct ISR validation requires ISR_CALLABLE, currently set only for
 * tick read, semaphore give/take, event flags set and queue send.
 * arg_count records the number of occupied ABI words (packed blocks count as one).
 *
 * @warning
 * Designated indices must remain synchronized with nxt_syscall_id_t. All
 * user-callable entries declare USER privilege; timer creation is kernel-only
 * because expiry callbacks run in privileged tick context.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_syscall_priv.h"


/* =========================================================
 * STATIC SYSCALL TABLE
 * =========================================================
 *
 * Stored in dedicated linker section:
 *
 *      .nxt_syscall_table
 *
 *
 * IMPORTANT:
 *
 * - Index MUST match nxt_syscall_id_t enum.
 * - Table is const because runtime modification
 *   must not be possible.
 * - O(1) lookup:
 *
 *       syscall_table[id]
 */
/**
 * @brief Read-only descriptor table indexed by nxt_syscall_id_t.
 * @note Each ID has one descriptor; component feature gates are enforced in dispatch.
 */
NXT_SECTION_SYSCALL_TABLE
static const nxt_syscall_entry_t syscall_table[NXT_SYSCALL_MAX] =
{
    /* Diagnostics */
    [NXT_SYSCALL_TEST] = {
        .id          = NXT_SYSCALL_TEST,
        .handler     = nxt_kernel_default,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* Time and Scheduler */
    [NXT_SYSCALL_DELAY] = {
        .id          = NXT_SYSCALL_DELAY,
        .handler     = nxt_kernel_task_delay,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_DELAY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_YIELD] = {
        .id          = NXT_SYSCALL_YIELD,
        .handler     = nxt_kernel_task_yield,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count   = 0U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_GET_TICK] = {
        .id          = NXT_SYSCALL_GET_TICK,
        .handler     = nxt_kernel_read_tick,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count   = 0U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_ISR_CALLABLE,
    },

    /* Task Lifecycle */
    [NXT_SYSCALL_TASK_CREATE] = {
        .id          = NXT_SYSCALL_TASK_CREATE,
        .handler     = nxt_kernel_task_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_CREATE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_DESTROY] = {
        .id          = NXT_SYSCALL_TASK_DESTROY,
        .handler     = nxt_kernel_task_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_DESTROY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_SUSPEND] = {
        .id          = NXT_SYSCALL_TASK_SUSPEND,
        .handler     = nxt_kernel_task_suspend,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_SUSPEND,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_RESUME] = {
        .id          = NXT_SYSCALL_TASK_RESUME,
        .handler     = nxt_kernel_task_resume,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_RESUME,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },

    /* Mutexes */
    [NXT_SYSCALL_MUTEX_CREATE] = {
        .id          = NXT_SYSCALL_MUTEX_CREATE,
        .handler     = nxt_kernel_mutex_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_CREATE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_MUTEX_LOCK] = {
        .id          = NXT_SYSCALL_MUTEX_LOCK,
        .handler     = nxt_kernel_mutex_lock,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_LOCK,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_MUTEX_UNLOCK] = {
        .id          = NXT_SYSCALL_MUTEX_UNLOCK,
        .handler     = nxt_kernel_mutex_unlock,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_UNLOCK,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },

    /* Software Timers */
    [NXT_SYSCALL_TIMER_CREATE] = {
        .id          = NXT_SYSCALL_TIMER_CREATE,
        .handler     = nxt_kernel_timer_create,
        .privilege   = NXT_PRIV_KERNEL,
        .permissions = NXT_PERM_TIMER_CREATE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_KERNEL_ONLY,
    },
    [NXT_SYSCALL_TIMER_DESTROY] = {
        .id          = NXT_SYSCALL_TIMER_DESTROY,
        .handler     = nxt_kernel_timer_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_DESTROY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_START] = {
        .id          = NXT_SYSCALL_TIMER_START,
        .handler     = nxt_kernel_timer_start,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_START,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_RESTART] = {
        .id          = NXT_SYSCALL_TIMER_RESTART,
        .handler     = nxt_kernel_timer_restart,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_RESTART,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_STOP] = {
        .id          = NXT_SYSCALL_TIMER_STOP,
        .handler     = nxt_kernel_timer_stop,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_STOP,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_CHANGE_PERIOD] = {
        .id          = NXT_SYSCALL_TIMER_CHANGE_PERIOD,
        .handler     = nxt_kernel_timer_change_period,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_CHANGE_PERIOD,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_GET_STATUS] = {
        .id          = NXT_SYSCALL_TIMER_GET_STATUS,
        .handler     = nxt_kernel_timer_get_status,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_QUERY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TIMER_GET_REMAINING] = {
        .id          = NXT_SYSCALL_TIMER_GET_REMAINING,
        .handler     = nxt_kernel_timer_get_remaining,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_QUERY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },

    /* Event Flags */
    [NXT_SYSCALL_EVENT_FLAGS_CREATE] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_CREATE,
        .handler     = nxt_kernel_event_flags_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_CREATE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_EVENT_FLAGS_SET] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_SET,
        .handler     = nxt_kernel_event_flags_set,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_SET,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_ISR_CALLABLE,
    },
    [NXT_SYSCALL_EVENT_FLAGS_CLEAR] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_CLEAR,
        .handler     = nxt_kernel_event_flags_clear,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_CLEAR,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_EVENT_FLAGS_WAIT] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_WAIT,
        .handler     = nxt_kernel_event_flags_wait,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_WAIT,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_EVENT_FLAGS_DESTROY] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_DESTROY,
        .handler     = nxt_kernel_event_flags_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_DESTROY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_EVENT_FLAGS_GET] = {
        .id          = NXT_SYSCALL_EVENT_FLAGS_GET,
        .handler     = nxt_kernel_event_flags_get,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_QUERY,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },

    /* Semaphores */
    [NXT_SYSCALL_SEMAPHORE_CREATE] = {
        .id          = NXT_SYSCALL_SEMAPHORE_CREATE,
        .handler     = nxt_kernel_semaphore_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_SEMAPHORE_TAKE] = {
        .id          = NXT_SYSCALL_SEMAPHORE_TAKE,
        .handler     = nxt_kernel_semaphore_take,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_ISR_CALLABLE,
    },
    [NXT_SYSCALL_SEMAPHORE_GIVE] = {
        .id          = NXT_SYSCALL_SEMAPHORE_GIVE,
        .handler     = nxt_kernel_semaphore_give,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_ISR_CALLABLE,
    },
    [NXT_SYSCALL_SEMAPHORE_GET_COUNT] = {
        .id          = NXT_SYSCALL_SEMAPHORE_GET_COUNT,
        .handler     = nxt_kernel_semaphore_get_count,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_SEMAPHORE_GET_MAX_COUNT] = {
        .id          = NXT_SYSCALL_SEMAPHORE_GET_MAX_COUNT,
        .handler     = nxt_kernel_semaphore_get_max_count,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_SEMAPHORE_RESET] = {
        .id          = NXT_SYSCALL_SEMAPHORE_RESET,
        .handler     = nxt_kernel_semaphore_reset,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_SEMAPHORE_DESTROY] = {
        .id          = NXT_SYSCALL_SEMAPHORE_DESTROY,
        .handler     = nxt_kernel_semaphore_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_SEMAPHORE_GET_WAITER_COUNT] = {
        .id          = NXT_SYSCALL_SEMAPHORE_GET_WAITER_COUNT,
        .handler     = nxt_kernel_semaphore_get_waiter_count,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_SEMAPHORE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* Queues */
    [NXT_SYSCALL_QUEUE_CREATE] = {
        .id          = NXT_SYSCALL_QUEUE_CREATE,
        .handler     = nxt_kernel_queue_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_DESTROY] = {
        .id          = NXT_SYSCALL_QUEUE_DESTROY,
        .handler     = nxt_kernel_queue_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_SEND] = {
        .id          = NXT_SYSCALL_QUEUE_SEND,
        .handler     = nxt_kernel_queue_send,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP |
                       NXT_SYSCALL_FLAG_ISR_CALLABLE,
    },
    [NXT_SYSCALL_QUEUE_RECEIVE] = {
        .id          = NXT_SYSCALL_QUEUE_RECEIVE,
        .handler     = nxt_kernel_queue_receive,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_PEEK] = {
        .id          = NXT_SYSCALL_QUEUE_PEEK,
        .handler     = nxt_kernel_queue_peek,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_RESET] = {
        .id          = NXT_SYSCALL_QUEUE_RESET,
        .handler     = nxt_kernel_queue_reset,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_GET_COUNT] = {
        .id          = NXT_SYSCALL_QUEUE_GET_COUNT,
        .handler     = nxt_kernel_queue_get_count,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_GET_FREE] = {
        .id          = NXT_SYSCALL_QUEUE_GET_FREE,
        .handler     = nxt_kernel_queue_get_free,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_IS_EMPTY] = {
        .id          = NXT_SYSCALL_QUEUE_IS_EMPTY,
        .handler     = nxt_kernel_queue_is_empty,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_IS_FULL] = {
        .id          = NXT_SYSCALL_QUEUE_IS_FULL,
        .handler     = nxt_kernel_queue_is_full,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_QUEUE_GET_STATS] = {
        .id          = NXT_SYSCALL_QUEUE_GET_STATS,
        .handler     = nxt_kernel_queue_get_stats,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_QUEUE,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* Mailboxes */
    [NXT_SYSCALL_MAILBOX_CREATE] = {
        .id          = NXT_SYSCALL_MAILBOX_CREATE,
        .handler     = nxt_kernel_mailbox_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_SEND] = {
        .id          = NXT_SYSCALL_MAILBOX_SEND,
        .handler     = nxt_kernel_mailbox_send,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_RECEIVE] = {
        .id          = NXT_SYSCALL_MAILBOX_RECEIVE,
        .handler     = nxt_kernel_mailbox_receive,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_PEEK] = {
        .id          = NXT_SYSCALL_MAILBOX_PEEK,
        .handler     = nxt_kernel_mailbox_peek,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_CLEAR] = {
        .id          = NXT_SYSCALL_MAILBOX_CLEAR,
        .handler     = nxt_kernel_mailbox_clear,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_GET_STATE] = {
        .id          = NXT_SYSCALL_MAILBOX_GET_STATE,
        .handler     = nxt_kernel_mailbox_get_state,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MAILBOX_GET_STATS] = {
        .id          = NXT_SYSCALL_MAILBOX_GET_STATS,
        .handler     = nxt_kernel_mailbox_get_stats,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MAILBOX,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* Stream Buffers */
    [NXT_SYSCALL_STREAM_BUFFER_CREATE] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_CREATE,
        .handler     = nxt_kernel_stream_buffer_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_RESET] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_RESET,
        .handler     = nxt_kernel_stream_buffer_reset,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_SEND] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_SEND,
        .handler     = nxt_kernel_stream_buffer_send,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_RECEIVE] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_RECEIVE,
        .handler     = nxt_kernel_stream_buffer_receive,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_BYTES_AVAILABLE] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_BYTES_AVAILABLE,
        .handler     = nxt_kernel_stream_buffer_bytes_available,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_SPACE_AVAILABLE] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_SPACE_AVAILABLE,
        .handler     = nxt_kernel_stream_buffer_space_available,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_CAPACITY] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_CAPACITY,
        .handler     = nxt_kernel_stream_buffer_capacity,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_IS_EMPTY] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_IS_EMPTY,
        .handler     = nxt_kernel_stream_buffer_is_empty,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_STREAM_BUFFER_IS_FULL] = {
        .id          = NXT_SYSCALL_STREAM_BUFFER_IS_FULL,
        .handler     = nxt_kernel_stream_buffer_is_full,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_STREAM_BUFFER,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* Memory Pools */
    [NXT_SYSCALL_MEMPOOL_CREATE] = {
        .id          = NXT_SYSCALL_MEMPOOL_CREATE,
        .handler     = nxt_kernel_mempool_create,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 4U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_DESTROY] = {
        .id          = NXT_SYSCALL_MEMPOOL_DESTROY,
        .handler     = nxt_kernel_mempool_destroy,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_ALLOC] = {
        .id          = NXT_SYSCALL_MEMPOOL_ALLOC,
        .handler     = nxt_kernel_mempool_alloc,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 3U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_FREE] = {
        .id          = NXT_SYSCALL_MEMPOOL_FREE,
        .handler     = nxt_kernel_mempool_free,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_RESET] = {
        .id          = NXT_SYSCALL_MEMPOOL_RESET,
        .handler     = nxt_kernel_mempool_reset,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_GET_STATS] = {
        .id          = NXT_SYSCALL_MEMPOOL_GET_STATS,
        .handler     = nxt_kernel_mempool_get_stats,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 2U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_GET_BLOCK_SIZE] = {
        .id          = NXT_SYSCALL_MEMPOOL_GET_BLOCK_SIZE,
        .handler     = nxt_kernel_mempool_get_block_size,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_GET_BLOCK_COUNT] = {
        .id          = NXT_SYSCALL_MEMPOOL_GET_BLOCK_COUNT,
        .handler     = nxt_kernel_mempool_get_block_count,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_GET_FREE_BLOCKS] = {
        .id          = NXT_SYSCALL_MEMPOOL_GET_FREE_BLOCKS,
        .handler     = nxt_kernel_mempool_get_free_blocks,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_GET_USED_BLOCKS] = {
        .id          = NXT_SYSCALL_MEMPOOL_GET_USED_BLOCKS,
        .handler     = nxt_kernel_mempool_get_used_blocks,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_IS_EMPTY] = {
        .id          = NXT_SYSCALL_MEMPOOL_IS_EMPTY,
        .handler     = nxt_kernel_mempool_is_empty,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },
    [NXT_SYSCALL_MEMPOOL_IS_FULL] = {
        .id          = NXT_SYSCALL_MEMPOOL_IS_FULL,
        .handler     = nxt_kernel_mempool_is_full,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_MEMPOOL,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

    /* CPU Statistics */
    [NXT_SYSCALL_CPU_STATS_GET] = {
        .id          = NXT_SYSCALL_CPU_STATS_GET,
        .handler     = nxt_kernel_cpu_stats_get,
        .privilege   = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count   = 1U,
        .flags       = NXT_SYSCALL_FLAG_USER_CALLABLE |
                       NXT_SYSCALL_FLAG_BOOTSTRAP,
    },

};

/*
 * @brief Return a populated descriptor for a syscall ID.
 *
 * @param[in] id Candidate nxt_syscall_id_t value.
 * @return Read-only table entry, or NULL when @p id is out of range or its
 *         handler slot is NULL.
 */
NXT_SECTION_KERNEL
const nxt_syscall_entry_t *nxt_syscall_get_entry(uint32_t id)
{
    /* Bounds checking is required before using the ID as an array index. */
    if (id >= NXT_SYSCALL_MAX) {
        return NULL;
    }

    /* get syscall descriptor  */
    const nxt_syscall_entry_t *entry = &syscall_table[id];

    /* A sparse future table may contain deliberately unsupported slots. */
    if (entry->handler == NULL) {
        return NULL;
    }

    /* return read only descriptor */
    return entry;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
