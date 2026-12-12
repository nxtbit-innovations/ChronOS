/******************************************************************************
 * @file    nxt_syscall_priv.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal syscall dispatch and validation interface.
 *
 * @details
 * Defines the uniform privileged handler signature, immutable dispatch-table
 * entry format, table lookup, and request-validation entry point.
 *
 * @note
 * This header is private to the SVC and direct ISR dispatch paths.
 *
 * @warning
 * Callers must supply the exception-return value captured at SVC entry so
 * validation can distinguish process-stack and main-stack callers.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SYSCALL_PRIV_H
#define NXT_SYSCALL_PRIV_H


#include "nxt_kernel.h"
#include "nxt_kernel_status.h"
#include "nxt_api_section.h"

/*==============================================================================
 *                           PRIVATE TYPEDEFS
 *============================================================================*/

/**
 * @brief Uniform privileged syscall-handler signature.
 *
 * @param[in,out] req Validated request whose arguments are decoded by the
 *                    selected kernel service.
 * @return Internal kernel execution result.
 */
typedef nxt_kernel_status_t (*nxt_syscall_fn_t)(nxt_syscall_req_t *req);

/** @brief Immutable routing and authorization metadata for one syscall ID. */
typedef struct
{
    uint32_t         id;          /**< Expected nxt_syscall_id_t value. */
    nxt_syscall_fn_t handler;     /**< Privileged kernel implementation. */
    uint32_t         privilege;   /**< Minimum nxt_syscall_privilege_t value. */
    uint32_t         permissions; /**< Required task permission bitmap. */
    uint32_t         arg_count;   /**< Argument-count metadata; currently unused. */
    uint32_t         flags;       /**< NXT_SYSCALL_FLAG_* policy bitmap. */
} nxt_syscall_entry_t;

/*==============================================================================
 *                      PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Look up a populated dispatch-table entry.
 *
 * @param[in] id Candidate syscall identifier.
 * @return Read-only entry for @p id, or NULL if the ID is out of range or its
 *         table slot has no handler.
 */
const nxt_syscall_entry_t *
nxt_syscall_get_entry(uint32_t id);

/**
 * @brief Check whether a range is in the current task's stack or bootstrap RAM.
 *
 * @param[in] address Start of the range to check.
 * @param[in] size Range size in bytes.
 * @return true when the range is writable and fully within the current task's
 *         stack, or within platform RAM before a task is running.
 */
bool nxt_syscall_stack_contains(const void *address, uint32_t size);

/**
 * @brief Validate a request and caller against syscall policy.
 *
 * @param[in] req         Request received through the exception stack frame.
 * @param[in] sys_entry   Table entry selected from req->id.
 * @param[in] exec_return ARM exception-return token captured by the SVC stub.
 *
 * @retval NXT_KERNEL_OK Request passed all implemented checks.
 * @retval NXT_KERNEL_NULL_PTR A required pointer is NULL.
 * @return A specific ABI, context, authorization, or object-validation error.
 *
 */
nxt_kernel_status_t nxt_syscall_validate(
        nxt_syscall_req_t *req,
  const nxt_syscall_entry_t* sys_entry,
        uint32_t exec_return);
/**
 * @brief Dispatch an immediate service from a trusted peripheral ISR.
 *
 * @param[in,out] req Initialized request owned by the calling wrapper.
 *
 * @return Kernel completion or validation status.
 *
 * @note Requests from this entry must use NXT_NO_WAIT and must not block.
 */
nxt_kernel_status_t nxt_kernel_dispatch_isr(
    nxt_syscall_req_t *req);

/**
 * @brief Validate ISR request framing and service eligibility.
 *
 * @param[in] req Request in validated storage.
 * @param[in] entry Descriptor selected by service ID.
 *
 * @return Kernel validation status.
 */
nxt_kernel_status_t nxt_syscall_validate_isr(
    const nxt_syscall_req_t *req,
    const nxt_syscall_entry_t *entry
);
#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
