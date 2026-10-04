/******************************************************************************
 * @file    nxt_syscall_status.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   User-facing syscall status type.
 *
 * @details
 * Defines the result codes nominally returned by syscall wrappers.
 *
 * @note
 * The current dispatcher writes raw nxt_kernel_status_t values into the
 * request and wrappers cast those values to nxt_syscall_status_t. Only values
 * whose numeric representations coincide have the names shown here.
 *
 * @warning
 * Do not assume every returned numeric value is a member of this enumeration;
 * kernel validation and service errors are not translated by this component.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SYSCALL_STATUS_H
#define NXT_SYSCALL_STATUS_H

/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/** @brief Nominal result codes for the user-side syscall interface. */
typedef enum
{
    NXT_SYSCALL_OK = 0, /**< Operation completed successfully. */

    /* Generic errors */
    NXT_SYSCALL_ERR_INVALID_ID, /**< Syscall identifier is invalid. */
    NXT_SYSCALL_ERR_INVALID_PARAM, /**< A supplied parameter is invalid. */
    NXT_SYSCALL_ERR_NULL_PTR, /**< A required pointer is NULL. */

    /* Permission / security (future-proof) */
    NXT_SYSCALL_ERR_DENIED, /**< Caller is not authorized. */
    NXT_SYSCALL_BLOCKED, /**< Operation is deferred while the task blocks. */

    /* Kernel issues */
    NXT_SYSCALL_ERR_KERNEL_FAIL, /**< Kernel service failed. */

    /* Resource issues */
    NXT_SYSCALL_ERR_NO_MEMORY, /**< Required memory is unavailable. */
    NXT_SYSCALL_ERR_NO_TASK, /**< Required task is unavailable. */

    /* Unknown */
    NXT_SYSCALL_ERR_UNKNOWN /**< Unclassified failure. */

} nxt_syscall_status_t;

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
