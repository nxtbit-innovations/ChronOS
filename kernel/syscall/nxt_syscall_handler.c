/******************************************************************************
 * @file    nxt_syscall_handler.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Privileged ARM SVC decoding and syscall dispatch.
 *
 * @details
 * Decodes the SVC immediate from the instruction preceding the stacked return
 * address. Bootstrap SVC starts scheduling; generic SVC validates the request,
 * routes it through the immutable syscall table, and records immediate results.
 *
 * @note
 * Direct peripheral ISR entry shares the dispatcher and uses its own validator.
 * Deferred SVC status is published before restoring the interrupt mask.
 *
 * @warning
 * Invalid exception frames are rejected before the stacked PC or syscall
 * request is dereferenced.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_port.h"
#include "nxt_syscall_priv.h"
#include "nxt_scheduler.h"
#include "nxt_panic.h"


/* =========================================================
 * KERNEL DISPATCHER (INTERNAL ONLY)
 * =========================================================
 *
 * Executes inside SVC handler.
 * Routes syscall requests to kernel services.
 */
/**
 * @brief Validate, execute and publish a service result under one mask.
 *
 * @param[in,out] req Request in validated writable storage.
 * @param[in] from_isr True for direct peripheral ISR entry.
 * @param[in] exec_return Exception return token for SVC entry.
 *
 * @return Kernel completion or validation status.
 */
NXT_SECTION_KERNEL
static nxt_kernel_status_t nxt_syscall_dispatch(
    nxt_syscall_req_t *req,
    bool from_isr,
    uint32_t exec_return
)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(req->id);
    nxt_kernel_status_t status = from_isr
        ? nxt_syscall_validate_isr(req, entry)
        : nxt_syscall_validate(req, entry, exec_return);

    req->value = 0U;
    if (status == NXT_KERNEL_OK) {
        status = entry->handler(req);
        if (from_isr && (status == NXT_KERNEL_SYSBLOCK ||
                         req->state != NXT_SYSCALL_STATE_DONE)) {
            NXT_KERNEL_PANIC(NXT_PANIC_SCHEDULER_ERROR,
                "ISR service attempted deferred completion");
        }
    }

    req->ret = status;
    req->state = status == NXT_KERNEL_SYSBLOCK
        ? NXT_SYSCALL_STATE_BLOCKED
        : NXT_SYSCALL_STATE_DONE;
    nxt_kernel_exit_critical(irq_state);
    return status;
}

/**
 * @brief Enter the common dispatcher from an external IRQ.
 *
 * @param[in,out] req Initialized wrapper-owned request.
 *
 * @return Kernel completion or validation status.
 *
 * @note The memory map check verifies the range, not MSP ownership.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_dispatch_isr(
    nxt_syscall_req_t *req
)
{
    if (!nxt_port_is_kernel_callable_isr()) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    uintptr_t address = (uintptr_t)req;
    if (address % _Alignof(nxt_syscall_req_t) != 0U ||
        sizeof(*req) > UINTPTR_MAX - address ||
        !nxt_port_memory_is_valid(req, sizeof(*req), true)) {
        return NXT_KERNEL_INVALID_PTR;
    }

    return nxt_syscall_dispatch(req, true, 0U);
}

/* =========================================================
 * KERNEL DISPATCHER
 * =========================================================
 *
 * Executes inside SVC handler.
 * Routes syscall requests to kernel services.
 */
/**
 * @brief Decode and handle an SVC exception.
 *
 * @param[in,out] stack_frame Hardware exception frame; stacked R0 carries the
 *                            request pointer and stacked PC identifies the SVC.
 * @param[in] exec_return ARM exception-return token captured by the port stub.
 * @warning @p stack_frame must reference a valid basic exception frame. The
 * implementation does not account for alternate/extended frame layouts here.
 */
NXT_SECTION_SYSCALL
void nxt_svc_handler_c(uint32_t *stack_frame, uint32_t exec_return)
{
    if ((exec_return & (1U << 3)) == 0U ||
        !nxt_syscall_stack_contains(
            stack_frame,
            8U * sizeof(*stack_frame))) {
        return;
    }

    /* Extract return address (PC) */
    uint32_t ret_pc = stack_frame[6];
    if (ret_pc < sizeof(uint16_t) ||
        !nxt_port_code_is_valid(
            (const void *)(uintptr_t)(ret_pc - sizeof(uint16_t)),
            sizeof(uint16_t))) {
        return;
    }

    /* In Thumb encoding, the SVC immediate is the byte two bytes before PC. */
    uintptr_t instruction_address = (uintptr_t)ret_pc - sizeof(uint16_t);
    if ((instruction_address & 1U) != 0U) {
        NXT_KERNEL_PANIC(NXT_PANIC_INVALID_SVC, "Misaligned SVC instruction");
    }
    uint16_t instruction = *(const uint16_t *)instruction_address;
    if ((instruction & 0xFF00U) != 0xDF00U) {
        NXT_KERNEL_PANIC(NXT_PANIC_INVALID_SVC, "Invalid Thumb SVC instruction");
    }
    uint8_t svc_number = (uint8_t)instruction;

    switch (svc_number)
    {
        case NXT_SVC_START_BOOTSTRAP:
            if (nxt_kernel_get_state() != NXT_KERNEL_STARTED ||
                (exec_return & (1U << 2)) != 0U) {
                NXT_KERNEL_PANIC(NXT_PANIC_INVALID_STATE,
                    "Bootstrap requires STARTED state and Thread MSP");
            }

            /* Select a current task before the port restores its context. */
            nxt_scheduler_start();

            if (nxt_scheduler_get_current() == NULL) {
                NXT_KERNEL_PANIC(NXT_PANIC_SCHEDULER_ERROR,
                    "Bootstrap found no runnable task");
            }
            
            nxt_kernel_set_running();
            nxt_port_start_first_task();
            break;

        case NXT_SVC_SYSCALL:
        {
            nxt_syscall_req_t *req =
                (nxt_syscall_req_t *)(uintptr_t)stack_frame[0];

            if (!nxt_syscall_stack_contains(req, sizeof(*req))) {
                stack_frame[0] = NXT_KERNEL_INVALID_PTR;
                break;
            }

            (void)nxt_syscall_dispatch(req, false, exec_return);

            // if (((nxt_syscall_req_t *)stack_frame[0])->ret == NXT_KERNEL_SYSBLOCK) {
            //     /* Request a PendSV-based context switch after the SVC returns */
            //     nxt_scheduler_schedule();
            // }
            break;
        }

        default:
            NXT_KERNEL_PANIC(
                NXT_PANIC_INVALID_SVC,
                "Unsupported SVC operation number");
    }
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
