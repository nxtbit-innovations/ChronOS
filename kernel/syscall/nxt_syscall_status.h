/******************************************************************************
 * @file    nxt_syscall_status.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   User-facing syscall status type.
 *
 * @details
 * Syscalls and direct services share the same result codes. The syscall
 * names are aliases for existing callers.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SYSCALL_STATUS_H
#define NXT_SYSCALL_STATUS_H

#include "nxt_kernel_status.h"

/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/** @brief Kernel result returned across the syscall boundary. */
typedef nxt_kernel_status_t nxt_syscall_status_t;

/*==============================================================================
 *                         PUBLIC STATUS ALIASES
 *============================================================================*/

#define NXT_SYSCALL_OK                NXT_KERNEL_OK
#define NXT_SYSCALL_ERR_INVALID_ID    NXT_KERNEL_UNSUPPORTED_SYSCALL
#define NXT_SYSCALL_ERR_INVALID_PARAM NXT_KERNEL_INVALID_PARAM
#define NXT_SYSCALL_ERR_NULL_PTR      NXT_KERNEL_NULL_PTR
#define NXT_SYSCALL_ERR_DENIED        NXT_KERNEL_PERMISSION_DENIED
#define NXT_SYSCALL_BLOCKED           NXT_KERNEL_SYSBLOCK
#define NXT_SYSCALL_ERR_KERNEL_FAIL   NXT_KERNEL_FAIL
#define NXT_SYSCALL_ERR_NO_MEMORY     NXT_KERNEL_MEM_FAIL
#define NXT_SYSCALL_ERR_NO_TASK       NXT_KERNEL_TASK_NOT_FOUND
#define NXT_SYSCALL_ERR_UNKNOWN       NXT_KERNEL_ERR

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
