#ifndef NXT_SYSCALL_STATUS_H
#define NXT_SYSCALL_STATUS_H

typedef enum
{
    NXT_SYSCALL_OK = 0,

    /* Generic errors */
    NXT_SYSCALL_ERR_INVALID_ID,
    NXT_SYSCALL_ERR_INVALID_PARAM,
    NXT_SYSCALL_ERR_NULL_PTR,

    /* Permission / security (future-proof) */
    NXT_SYSCALL_ERR_DENIED,
    NXT_SYSCALL_BLOCKED,

    /* Kernel issues */
    NXT_SYSCALL_ERR_KERNEL_FAIL,

    /* Resource issues */
    NXT_SYSCALL_ERR_NO_MEMORY,
    NXT_SYSCALL_ERR_NO_TASK,

    /* Unknown */
    NXT_SYSCALL_ERR_UNKNOWN

} nxt_syscall_status_t;

#endif