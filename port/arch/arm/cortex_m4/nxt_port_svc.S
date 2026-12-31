
/******************************************************************************
 * @file    nxt_port_svc.S
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   ARM Cortex-M4 supervisor call interface.
 *
 * @details
 * Implements the architecture-specific Supervisor Call (SVC) mechanism
 * used by the NxtCore-SRT kernel.
 *
 * The SVC interface provides controlled entry into privileged Handler
 * mode for kernel services and system call processing.
 *
 * The implementation provides:
 *
 * - SVC exception handling.
 * - Exception stack frame selection.
 * - Invocation of the C-level SVC dispatcher.
 * - System call invocation from the port interface.
 *
 * SVC identifiers distinguish kernel bootstrap operations from
 * normal system call requests.
 *
 * @warning
 * The C-level SVC dispatcher is responsible for validating the SVC
 * instruction, exception frame, request structure and caller permissions.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

.syntax unified
.cpu    cortex-m4
.thumb

#include "nxt_port_asm.h"

/* ============================================================================
 * External Symbols
 * ========================================================================== */

/**
 * @brief Handles SVC requests in the kernel.
 *
 * @details
 * Receives the hardware exception frame and the original EXC_RETURN value.
 *
 * @param[in] r0 Pointer to the exception stack frame.
 * @param[in] r1 Original EXC_RETURN value.
 */
.extern nxt_svc_handler_c
.extern nxt_syscall_invalid_svc

/* ============================================================================
 * Public Symbols
 * ========================================================================== */

.global SVC_Handler
.type   SVC_Handler, %function

.global nxt_port_syscall
.type   nxt_port_syscall, %function

/* ============================================================================
 * SVC Exception Handler
 * ========================================================================== */

/**
 * @brief Handles Supervisor Call exceptions.
 *
 * @details
 * Determines which stack pointer contains the exception frame and
 * passes the frame address and original EXC_RETURN value to the
 * C-level SVC dispatcher.
 *
 * The processor automatically stacks the interrupted context when
 * entering the SVC exception handler.
 *
 * EXC_RETURN bit 2 determines the stack used by the interrupted context:
 *
 * - 0: Main Stack Pointer (MSP).
 * - 1: Process Stack Pointer (PSP).
 *
 * @note
 * The exception frame address is captured before modifying MSP.
 *
 * @note
 * The interrupted R4 register and EXC_RETURN value are preserved
 * across the C function call.
 *
 * @note
 * The C-level dispatcher is responsible for identifying and processing
 * the requested SVC operation.
 */
.thumb_func
SVC_Handler:

    /* ------------------------------------------------------------------------
     * 1. Preserve the original exception return value.
     * --------------------------------------------------------------------- */
    mov     r1, lr

    /* ------------------------------------------------------------------------
     * 2. Identify the stack containing the exception frame.
     * --------------------------------------------------------------------- */

    /*
     * EXC_RETURN bit 2:
     *
     * 0 = Exception frame is on MSP.
     * 1 = Exception frame is on PSP.
     */
    tst     lr, #NXT_PORT_EXC_RETURN_STACK_PSP

    ite     eq

    mrseq   r0, msp
    mrsne   r0, psp

    /*
     * R0 now contains the exception frame address.
     * R1 contains the original EXC_RETURN value.
     */

    /* ------------------------------------------------------------------------
     * 3. Preserve the interrupted context across the C call.
     * --------------------------------------------------------------------- */

    /*
     * Handler mode executes using MSP.
     *
     * Saving two registers preserves 8-byte stack alignment.
     * R4 is preserved because it belongs to the interrupted context.
     */
    push    {r4, lr}

    /* ------------------------------------------------------------------------
     * 4. Invoke the C-level SVC dispatcher.
     * --------------------------------------------------------------------- */
    bl      nxt_svc_handler_c

    /* ------------------------------------------------------------------------
     * 5. Restore the interrupted context.
     * --------------------------------------------------------------------- */
    pop     {r4, lr}

    /* ------------------------------------------------------------------------
     * 6. Return from the SVC exception.
     * --------------------------------------------------------------------- */
    bx      lr

.size SVC_Handler, .-SVC_Handler

/* ============================================================================
 * Supervisor Call Interface
 * ========================================================================== */

/**
 * @brief Invoke the architecture-specific Supervisor Call mechanism.
 *
 * @details
 * Selects and executes the appropriate SVC instruction based on the
 * supplied SVC number.
 *
 * Supported operations:
 *   - NXT_SVC_START_BOOTSTRAP: Start the kernel scheduler.
 *   - NXT_SVC_SYSCALL: Dispatch a normal system call request.
 *
 * The optional request pointer is placed in R0 before entering
 * Handler mode. The processor automatically saves R0 in the exception
 * stack frame when the SVC exception is taken.
 *
 * @note
 * The SVC immediate is encoded at assembly time and cannot be supplied
 * dynamically as a processor register value. Therefore, each supported
 * SVC operation requires its own SVC instruction.
 *
 * @param[in] R0 SVC operation number.
 * @param[in] R1 Optional system call request pointer.
 *
 * @return Returns to the caller if the SVC handler performs a normal
 *         exception return. Scheduler bootstrap is expected not to return.
 */
.thumb_func
nxt_port_syscall:

    /* ------------------------------------------------------------------------
     * 1. Preserve the SVC number and prepare the request argument.
     * --------------------------------------------------------------------- */
    mov     r2, r0              /* Preserve the SVC number. */
    mov     r0, r1              /* Place request pointer in stacked R0. */

    /* ------------------------------------------------------------------------
     * 2. Select the requested SVC operation.
     * --------------------------------------------------------------------- */
    cmp     r2, #NXT_SVC_START_BOOTSTRAP
    beq     1f

    cmp     r2, #NXT_SVC_SYSCALL
    beq     2f

    /* Unsupported SVC number: enter the kernel fatal-error handler. */
    b       nxt_syscall_invalid_svc

    /* ------------------------------------------------------------------------
     * 3. Kernel bootstrap entry.
     * --------------------------------------------------------------------- */
1:
    svc     #NXT_SVC_START_BOOTSTRAP
    bx      lr

    /* ------------------------------------------------------------------------
     * 4. Normal system call entry.
     * --------------------------------------------------------------------- */
2:
    svc     #NXT_SVC_SYSCALL
    bx      lr

.size nxt_port_syscall, .-nxt_port_syscall
