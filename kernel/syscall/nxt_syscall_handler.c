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
 * A handler result equal to NXT_KERNEL_SYSBLOCK leaves req->ret
 * unchanged for later wakeup completion.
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
 * @brief Validate and dispatch one generic syscall request.
 *
 * @param[in,out] req Request obtained from stacked R0.
 * @param[in] exec_return ARM exception-return token for context validation.
 *
 * @note Validation errors are written immediately to req->ret. A blocked
 * handler leaves the field unchanged for deferred completion.
 */
NXT_SECTION_SYSCALL
static void nxt_syscall_dispatch(nxt_syscall_req_t *req, uint32_t exec_return)
{
    nxt_kernel_status_t status;

    if (!nxt_syscall_stack_contains(req, sizeof(*req))) {
        return;
    }

    /* The ID is read before entry lookup but only trusted after validation. */
    uint32_t id = req->id;

    /* Fetch handler */
    const nxt_syscall_entry_t* sys_entry = nxt_syscall_get_entry(id);

    /* No privileged service runs until all implemented gates succeed. */
    status = nxt_syscall_validate( req, sys_entry, exec_return);
    if(status != NXT_KERNEL_OK) {
        req->ret = status;
        req->state = NXT_SYSCALL_STATE_DONE;
        return;
    }

    /* Defensive check; validation has already rejected a NULL table entry. */
    if (sys_entry == NULL){
        req->ret = NXT_KERNEL_UNSUPPORTED;
        return;
    }

    /* =====================================================
     * FAST EXECUTION PATH
     * ===================================================== */
    uint32_t irq_state = nxt_kernel_enter_critical();
    status = sys_entry->handler(req);
    nxt_kernel_exit_critical(irq_state);

    /* Store result in request (ABI contract)  - Immediate completion */
    if (status != NXT_KERNEL_SYSBLOCK) {
        req->ret = status;
        req->state = NXT_SYSCALL_STATE_DONE;
    } else {
        req->ret = NXT_KERNEL_SYSBLOCK;
        req->state = NXT_SYSCALL_STATE_BLOCKED;
    }

    /*
     * Deferred completion
     *
     * req->ret will be written later when the
     * task wakes.
     */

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
    if (!nxt_syscall_stack_contains(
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
    uint8_t svc_number = ((uint8_t *)ret_pc)[-2];

    switch (svc_number)
    {
        case NXT_SVC_START_BOOTSTRAP:
            if(nxt_kernel_get_state() == NXT_KERNEL_RUNNING){
                while(1){
                   /* Kernel panic: double bootstrap */
                }
            }
            nxt_kernel_set_running();

            /* Select a current task before the port restores its context. */
            nxt_scheduler_start();

            if (nxt_scheduler_get_current() == NULL){
                  while(1){
                   /* Kernel panic: no current task seected */
                }
            }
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

            nxt_syscall_dispatch(req, exec_return);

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
