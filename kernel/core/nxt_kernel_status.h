#ifndef NXT_KERNEL_STATUS_H
#define NXT_KERNEL_STATUS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* =========================================================
 * NXT KERNEL STATUS CODES
 * =========================================================
 *
 * These status codes are used INTERNALLY inside the kernel.
 *
 * IMPORTANT DESIGN RULE:
 * ---------------------------------------------------------
 * - Kernel status = internal execution result
 * - Syscall status = user-visible result (mapped from kernel)
 *
 * They may be identical in value, but conceptually separated.
 *
 * =========================================================
 */
/* =========================================================
 * Common defines
 * ========================================================= */

#ifndef NXT_NO_WAIT
#define NXT_NO_WAIT        (0U)
#endif

#ifndef NXT_WAIT_FOREVER
#define NXT_WAIT_FOREVER   (0xFFFFFFFFUL)
#endif

/* =========================================================
 * STATUS TYPE
 * ========================================================= */
typedef enum
{
    /* =====================================================
     * SUCCESS
     * ===================================================== */
    NXT_KERNEL_OK = 0,

    /* =====================================================
     * GENERIC ERRORS
     * ===================================================== */
    NXT_KERNEL_INVALID_PARAM,      /* Invalid argument passed */
    NXT_KERNEL_NULL_PTR,           /* Null pointer detected */
    NXT_KERNEL_DENIED,             /* Permission or security failure */
    NXT_KERNEL_FAIL,               /* Generic failure (unspecified) */
    NXT_KERNEL_SYSBLOCK,           /* Block system call */
    NXT_KERNEL_UNSUPPORTED,        /* Feature not implemented */
    NXT_KERNEL_BAD_MAGIC,          /* Bad magic value */
    NXT_KERNEL_BAD_VERSION,        /* Bad syscall version */
    NXT_KERNEL_BAD_OBJECT,         /* Bad object */
    NXT_KERNEL_INVALID_SIZE,       /* Invalid size */
    NXT_KERNEL_INVALID_OBJECT,     /* Invalid object */
    NXT_KERNEL_UNSUPPORTED_SYSCALL,/* unsupported syscall */
    NXT_KERNEL_UNSUPPORTED_OP,     /* Unsupported object */
    NXT_KERNEL_INVALID_TYPE,       /* Invalid type */
    NXT_KERNEL_INVALID_CONTEXT,    /* Invalid context */
    NXT_KERNEL_PRIVILEGE_DENIED,   /* Privilege denied */
    NXT_KERNEL_PERMISSION_DENIED,  /* Permission denied */
    NXT_KERNEL_TIMEOUT,            /* Timeout */
    NXT_KERNEL_BUSY,               /* Busy */

    /* =====================================================
     * TASK MANAGEMENT ERRORS
     * ===================================================== */
    NXT_KERNEL_TASK_NOT_FOUND,         /* Task ID/TCB not found */
    NXT_KERNEL_TASK_INVALID_STATE,     /* Illegal state transition */
    NXT_KERNEL_TASK_ALREADY_EXISTS,    /* Duplicate task creation */
    NXT_KERNEL_TASK_STACK_OVERFLOW,    /* Task stack over flow */

    /* =====================================================
     * SCHEDULER ERRORS
     * ===================================================== */
    NXT_KERNEL_SCHED_EMPTY,            /* No runnable tasks */
    NXT_KERNEL_SCHED_FAIL,             /* Scheduler internal failure */
    NXT_KERNEL_QUEUE_EMPTY,            /* Queue empty */
    NXT_KERNEL_QUEUE_FULL,             /* Queue full */

    /* =====================================================
     * MEMORY / POINTER ERRORS
     * ===================================================== */
    NXT_KERNEL_MEM_FAIL,               /* Memory allocation failure */
    NXT_KERNEL_INVALID_PTR,            /* Pointer not valid for kernel */
    NXT_KERNEL_NO_RESOURCE,            /* No resource available */

    /* =====================================================
     * SYSTEM / INTERNAL ERRORS
     * ===================================================== */
    NXT_KERNEL_ERR                     /* Generic internal error (legacy fallback) */

} nxt_kernel_status_t;

#ifdef __cplusplus
}
#endif

#endif /* NXT_KERNEL_STATUS_H */
