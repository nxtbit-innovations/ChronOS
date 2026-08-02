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
        .handler =  nxt_kernel_default,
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
        .privilege = NXT_PRIV_USER,
        .permissions = NXT_PERM_TIMER_CREATE,
        .arg_count = 1,
        .flags = NXT_SYSCALL_FLAG_BOOTSTRAP |
                 NXT_SYSCALL_FLAG_USER_CALLABLE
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
 * =========================================================
 * Get syscall entry by ID
 *
 * Returns:
 *
 *     Valid entry pointer
 *
 * or
 *
 *     NULL if invalid
 *
 * =========================================================
 */
NXT_SECTION_KERNEL
const nxt_syscall_entry_t *nxt_syscall_get_entry(uint32_t id)
{
    /* validate syscall identifier */
    if(id >= NXT_SYSCALL_MAX){
        return NULL;
    }

    /* get syscall descriptor  */
    const nxt_syscall_entry_t *entry = &syscall_table[id];

    /* check whether syscall exists */
    if (entry->handler == NULL) {
        return NULL;
    }

    /* return read only descriptor */
    return entry;
}
