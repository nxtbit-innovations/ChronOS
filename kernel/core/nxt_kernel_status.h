#ifndef NXT_KERNEL_STATUS_H
#define NXT_KERNEL_STATUS_H

typedef enum
{
    NXT_KERNEL_OK = 0,
    /* Generic errors */
    NXT_KERNEL_INVALID_PARAM,
    NXT_KERNEL_NULL_PTR,
    NXT_KERNEL_DENIED,
    
    /* Task errors */
    NXT_KERNEL_ERR,
    NXT_KERNEL_TASK_NOT_FOUND,
    NXT_KERNEL_TASK_INVALID_STATE,
    NXT_KERNEL_TASK_ALREADY_EXISTS,

    /* Scheduler errors */
    NXT_KERNEL_SCHED_EMPTY,
    NXT_KERNEL_SCHED_FAIL,

    /* Memory errors */
    NXT_KERNEL_MEM_FAIL,
    NXT_KERNEL_INVALID_PTR,

    /* System errors */
    NXT_KERNEL_UNSUPPORTED,
    NXT_KERNEL_FAIL

} nxt_kernel_status_t;

#endif