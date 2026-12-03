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
 * arg_count, USER_CALLABLE, and KERNEL_ONLY metadata are not consumed by the
 * current validator. BOOTSTRAP is enforced when no current task exists.
 *
 * @warning
 * Designated indices must remain synchronized with nxt_syscall_id_t. Every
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
 * @warning NXT_SYSCALL_TASK_CREATE reports six arguments although the ABI uses
 * one packed pointer, and TIMER_CHANGE_PERIOD reports one while using two words;
 * arg_count is currently informational only.
 */
NXT_SECTION_SYSCALL_TABLE
static const nxt_syscall_entry_t syscall_table[NXT_SYSCALL_MAX] =
{
    [NXT_SYSCALL_TEST] = {
        .id = NXT_SYSCALL_TEST,
        .handler =  nxt_kernel_default,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count = 0,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_DELAY] = { 
        .id = NXT_SYSCALL_DELAY,
        .handler =  nxt_kernel_task_delay,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_DELAY,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_YIELD] = { 
        .id = NXT_SYSCALL_YIELD,
        .handler =  nxt_kernel_task_yield,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count = 0,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_GET_TICK] = { 
        .id = NXT_SYSCALL_GET_TICK,
        .handler = nxt_kernel_read_tick,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_NONE,
        .arg_count = 0,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_CREATE] = { 
        .id = NXT_SYSCALL_TASK_CREATE,
        .handler =  nxt_kernel_task_create,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_CREATE,
        .arg_count = 6,
        .flags = NXT_SYSCALL_FLAG_BOOTSTRAP     |
                 NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TASK_DELETE] = { 
        .id = NXT_SYSCALL_TASK_DELETE,
        .handler =  nxt_kernel_task_delete,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_DELETE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_SUSPEND] = { 
        .id = NXT_SYSCALL_TASK_SUSPEND,
        .handler =  nxt_kernel_task_suspend,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_SUSPEND,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_TASK_RESUME] = { 
        .id = NXT_SYSCALL_TASK_RESUME,
        .handler =  nxt_kernel_task_resume,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TASK_RESUME,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },
    [NXT_SYSCALL_MUTEX_CREATE] = {
        .id = NXT_SYSCALL_MUTEX_CREATE,
        .handler = nxt_kernel_mutex_create,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_CREATE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_BOOTSTRAP | 
                 NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_MUTEX_LOCK] = {
        .id = NXT_SYSCALL_MUTEX_LOCK,
        .handler = nxt_kernel_mutex_lock,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_LOCK,
        .arg_count = 2,
        .flags =  NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_MUTEX_UNLOCK] = {
        .id = NXT_SYSCALL_MUTEX_UNLOCK,
        .handler = nxt_kernel_mutex_unlock,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_MUTEX_UNLOCK,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_CREATE] = {
        .id = NXT_SYSCALL_TIMER_CREATE,
        .handler = nxt_kernel_timer_create,
        .privilege = NXT_PRIV_KERNEL,
        .permissions = NXT_PERM_TIMER_CREATE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_BOOTSTRAP
    },
    [NXT_SYSCALL_TIMER_DELETE] = {
        .id = NXT_SYSCALL_TIMER_DELETE,
        .handler = nxt_kernel_timer_delete,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_DELETE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_START] = {
        .id = NXT_SYSCALL_TIMER_START,
        .handler = nxt_kernel_timer_start,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_START,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_RESTART] = {
        .id = NXT_SYSCALL_TIMER_RESTART,
        .handler = nxt_kernel_timer_restart,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_RESTART,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_STOP] = {
        .id = NXT_SYSCALL_TIMER_STOP,
        .handler = nxt_kernel_timer_stop,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_STOP,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_CHANGE_PERIOD] = {
        .id = NXT_SYSCALL_TIMER_CHANGE_PERIOD,
        .handler = nxt_kernel_timer_change_period,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_CHANGE_PERIOD,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_GET_STATUS] = {
        .id = NXT_SYSCALL_TIMER_GET_STATUS,
        .handler = nxt_kernel_timer_get_status,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_QUERY,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_TIMER_GET_REMAINING] = {
        .id = NXT_SYSCALL_TIMER_GET_REMAINING,
        .handler = nxt_kernel_timer_get_remaining,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_QUERY,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },
    [NXT_SYSCALL_EVENT_FLAGS_CREATE] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_CREATE,
        .handler = nxt_kernel_event_flags_create,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_CREATE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_BOOTSTRAP |
                 NXT_SYSCALL_FLAG_USER_CALLABLE
    },

    [NXT_SYSCALL_EVENT_FLAGS_SET] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_SET,
        .handler = nxt_kernel_event_flags_set,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_SET,
        .arg_count = 2,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },

    [NXT_SYSCALL_EVENT_FLAGS_CLEAR] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_CLEAR,
        .handler = nxt_kernel_event_flags_clear,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_CLEAR,
        .arg_count = 2,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },

    [NXT_SYSCALL_EVENT_FLAGS_WAIT] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_WAIT,
        .handler = nxt_kernel_event_flags_wait,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_WAIT,
        .arg_count = 4,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
    },

    [NXT_SYSCALL_EVENT_FLAGS_DELETE] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_DELETE,
        .handler = nxt_kernel_event_flags_delete,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_DELETE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE,
    },

    [NXT_SYSCALL_EVENT_FLAGS_GET] = {
        .id = NXT_SYSCALL_EVENT_FLAGS_GET,
        .handler = nxt_kernel_event_flags_get,
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_EVENT_FLAGS_QUERY,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_USER_CALLABLE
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
    if(id >= NXT_SYSCALL_MAX){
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
