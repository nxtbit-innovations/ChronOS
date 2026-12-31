/******************************************************************************
 * @file    nxt_kernel_status.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Internal NxtCore kernel status and wait constants.
 *
 * @details
 * Defines execution results returned inside the privileged kernel. Public API
 * or syscall layers may translate these values before exposing them to users.
 *
 * @note
 * The numeric order is part of the current ABI because values are stored in
 * syscall responses; add new entries deliberately.
 *
 * @warning
 * NXT_WAIT_FOREVER is a sentinel timeout, not a finite tick count.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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
/** @brief Requests a non-blocking operation. */
#define NXT_NO_WAIT        (0U)
#endif

#ifndef NXT_WAIT_FOREVER
/** @brief Requests an indefinite wait. */
#define NXT_WAIT_FOREVER   (0xFFFFFFFFUL)
#endif

/* =========================================================
 * STATUS TYPE
 * ========================================================= */
/** @brief Internal kernel operation result. */
typedef enum
{
    /* =====================================================
     * SUCCESS
     * ===================================================== */
    NXT_KERNEL_OK = 0, /**< Operation completed successfully. */

    /* =====================================================
     * GENERIC ERRORS
     * ===================================================== */
    NXT_KERNEL_INVALID_PARAM,      /**< Invalid argument value. */
    NXT_KERNEL_NULL_PTR,           /**< Required pointer is NULL. */
    NXT_KERNEL_DENIED,             /**< Generic permission or security denial. */
    NXT_KERNEL_FAIL,               /**< Unspecified operation failure. */
    NXT_KERNEL_SYSBLOCK,           /**< Syscall requires blocking/rescheduling. */
    NXT_KERNEL_UNSUPPORTED,        /**< Feature is not implemented. */
    NXT_KERNEL_BAD_MAGIC,          /**< Validation magic does not match. */
    NXT_KERNEL_BAD_VERSION,        /**< Syscall version is unsupported. */
    NXT_KERNEL_BAD_OBJECT,         /**< Object representation is malformed. */
    NXT_KERNEL_INVALID_SIZE,       /**< Supplied size is invalid. */
    NXT_KERNEL_INVALID_OBJECT,     /**< Object is not in a usable state. */
    NXT_KERNEL_UNSUPPORTED_SYSCALL,/**< Syscall identifier is unsupported. */
    NXT_KERNEL_UNSUPPORTED_OP,     /**< Operation is unsupported for the object. */
    NXT_KERNEL_INVALID_TYPE,       /**< Object or value has the wrong type. */
    NXT_KERNEL_INVALID_CONTEXT,    /**< Caller context cannot perform the operation. */
    NXT_KERNEL_PRIVILEGE_DENIED,   /**< Caller lacks the required privilege. */
    NXT_KERNEL_PERMISSION_DENIED,  /**< Caller lacks the required permission. */
    NXT_KERNEL_TIMEOUT,            /**< Wait interval expired. */
    NXT_KERNEL_BUSY,               /**< Resource is currently busy. */

    /* =====================================================
     * TASK MANAGEMENT ERRORS
     * ===================================================== */
    NXT_KERNEL_TASK_NOT_FOUND,         /**< Task ID or TCB was not found. */
    NXT_KERNEL_TASK_INVALID_STATE,     /**< Requested task transition is illegal. */
    NXT_KERNEL_TASK_ALREADY_EXISTS,    /**< Task has already been created. */
    NXT_KERNEL_TASK_STACK_OVERFLOW,    /**< Task stack overflow was detected. */

    /* =====================================================
     * SCHEDULER ERRORS
     * ===================================================== */
    NXT_KERNEL_SCHED_EMPTY,            /**< No runnable task is available. */
    NXT_KERNEL_SCHED_FAIL,             /**< Scheduler internal failure. */
    NXT_KERNEL_QUEUE_EMPTY,            /**< Queue contains no item. */
    NXT_KERNEL_QUEUE_FULL,             /**< Queue has no free slot. */

    /* =====================================================
     * MEMORY / POINTER ERRORS
     * ===================================================== */
    NXT_KERNEL_MEM_FAIL,               /**< Memory allocation failed. */
    NXT_KERNEL_INVALID_PTR,            /**< Pointer is not valid for kernel access. */
    NXT_KERNEL_NO_RESOURCE,            /**< Required resource is unavailable. */

    /* =====================================================
     * SYSTEM / INTERNAL ERRORS
     * ===================================================== */
    NXT_KERNEL_ERR                     /**< Legacy generic internal error. */

} nxt_kernel_status_t;

#ifdef __cplusplus
}
#endif

#endif /* NXT_KERNEL_STATUS_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
