/******************************************************************************
 * @file    nxt_port_context.S
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   ARM Cortex-M4 task context management.
 *
 * @details
 * Implements task context saving, context restoration, PendSV context
 * switching, and first-task startup for the NxtCore-SRT kernel.
 *
 * The Cortex-M4 automatically saves the hardware exception frame containing
 * R0-R3, R12, LR, PC, and xPSR. The port saves and restores the remaining
 * software-managed registers R4-R11.
 *
 * Context switching is performed through PendSV. The scheduler selects
 * the next task and updates the current task pointer.
 *
 * @note
 * This implementation supports the integer-only context model.
 * Floating-point context preservation is not implemented.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

.syntax unified
.cpu    cortex-m4
.thumb

#include "nxt_port_asm.h"
#include "chronos_config.h"

/* ============================================================================
 * Configuration validation
 * ========================================================================== */

#if (NXT_PORT_FPU_CONTEXT_SUPPORT != 0) && (NXT_PORT_FPU_CONTEXT_SUPPORT != 1)
#error "NXT_PORT_FPU_CONTEXT_SUPPORT must be 0 or 1."
#endif

#if NXT_PORT_FPU_CONTEXT_SUPPORT
#if (NXT_PORT_ARCH_FPU_PRESENT != 1)
#error "FPU context support requires an FPU-equipped architecture."
#endif
.fpu    fpv4-sp-d16
#endif

/* ============================================================================
 * External symbols
 * ========================================================================== */

/* Current task TCB. */
.extern nxt_current_tcb

/* Scheduler context-switch commit. */
.extern nxt_scheduler_pendsv_commit
.extern nxt_port_check_context_save


/* ============================================================================
 * Context Save
 * ========================================================================== */
/**
 * @brief Save the outgoing task context.
 *
 * @details
 * Saves the optional floating-point callee-saved registers, followed by
 * R4-R11 and EXC_RETURN.
 *
 * The resulting stack pointer is stored in the outgoing task's TCB.
 *
 * Register usage:
 * - R0: Outgoing task PSP.
 * - R2: Outgoing task TCB.
 * - LR: Outgoing task EXC_RETURN.
 */

.macro NXT_CONTEXT_SAVE

    /* Obtain the current task TCB pointer. */
    ldr     r1, =nxt_current_tcb
    ldr     r2, [r1]

    /* A running task must have a valid TCB. */
    cbz     r2, .Lnxt_context_fault

    /* Obtain the outgoing task's PSP. */
    mrs     r0, psp

    /* Check stack bounds on MSP before writing the software context. */
    push    {r0, r2, r3, lr}
    mov     r1, r0
    mov     r0, r2
    mov     r2, lr
    bl      nxt_port_check_context_save
    pop     {r0, r2, r3, lr}

#if NXT_PORT_FPU_CONTEXT_SUPPORT

    /*
     * Check EXC_RETURN bit 4.
     *
     * 1 = Basic exception frame.
     * 0 = Extended floating-point exception frame.
     *
     * Save S16-S31 only when an extended FP context is active.
     */
    tst     lr, #NXT_PORT_EXC_RETURN_BASIC_FRAME

    it      eq
    vstmdbeq r0!, {s16-s31}

#endif
    /*
     * Save R4-R11 and EXC_RETURN.
     *
     * EXC_RETURN is stored as part of the task's software context.
     */
    stmdb   r0!, {r4-r11, lr}

    /* Update the outgoing task's saved stack pointer. */
    str     r0, [r2, #NXT_PORT_TCB_SP_OFFSET]

.endm


/* ============================================================================
 * Context Restore
 * ========================================================================== */
/**
 * @brief Restore the selected task context.
 *
 * @details
 * Restores R4-R11 and EXC_RETURN from the selected task's saved stack.
 *
 * When floating-point context support is enabled, S16-S31 are restored
 * when the selected task has an extended floating-point exception frame.
 *
 * Register usage:
 * - R0: Selected task TCB.
 * - R1: Selected task saved stack pointer.
 * - LR: Selected task EXC_RETURN.
 */
.macro NXT_CONTEXT_RESTORE

    /* Load the selected task's saved stack pointer. */
    ldr     r1, [r0, #NXT_PORT_TCB_SP_OFFSET]

    /* Validate the saved stack pointer. */
    cbz     r1, .Lnxt_context_fault

    /* Restore R4-R11 and EXC_RETURN. */
    ldmia   r1!, {r4-r11, lr}

#if NXT_PORT_FPU_CONTEXT_SUPPORT

    /*
     * Restore S16-S31 for an extended FP context.
     * S0-S15 and FPSCR are restored by hardware on exception return.
     */
    tst     lr, #NXT_PORT_EXC_RETURN_BASIC_FRAME

    it      eq
    vldmiaeq r1!, {s16-s31}

#endif

    /* Install the selected task's process stack pointer. */
    msr     psp, r1

.endm


/* ============================================================================
 * PendSV Handler
 * ========================================================================== */

.global PendSV_Handler
.type   PendSV_Handler, %function
.thumb_func
/**
 * @brief Handle task context switching.
 *
 * @details
 * Saves the outgoing task context, invokes the scheduler commit operation,
 * restores the selected task context, and returns from the exception.
 *
 * The scheduler is responsible for selecting the next task and updating
 * nxt_current_tcb.
 *
 * @note
 * PendSV must be configured at the lowest configurable exception priority.
 */
PendSV_Handler:
#if CONFIG_NXT_BENCH_KERNEL_PROBES
    /* GPIOB BSRR, PB12. Both scratch registers are hardware-stacked. */
    ldr     r3, =0x40020418
    mov.w   r12, #(1 << 12)
    str     r12, [r3]
#endif

    /* ------------------------------------------------------------------------
     * Save outgoing task context.
     * ---------------------------------------------------------------------- */
    NXT_CONTEXT_SAVE

    /* ------------------------------------------------------------------------
     * Invoke scheduler.
     * ---------------------------------------------------------------------- */
    /*
     * Preserve handler registers and maintain 8-byte MSP alignment.
     *
     * R3 is preserved because it is used by the exception handler context.
     * LR contains the PendSV exception return value and must survive the
     * scheduler function call.
     */
    push    {r3, lr}

    /*
     * Select the next task.
     *
     * Expected return:
     * R0 = pointer to the selected task TCB.
     *
     * The scheduler must also update nxt_current_tcb.
     */
    bl      nxt_scheduler_pendsv_commit

    /* Restore handler state. R0 retains the selected TCB pointer. */
    pop     {r3, lr}

    /* Validate the selected task TCB. */
    cbz     r0, .Lnxt_context_fault

    /* ------------------------------------------------------------------------
     * Restore incoming task context.
     * ---------------------------------------------------------------------- */
    NXT_CONTEXT_RESTORE

    /* Ensure context restoration completes before exception return. */
    dsb
    isb

// remove this in the future
#if CONFIG_NXT_BENCH_KERNEL_PROBES
    ldr     r3, =0x40020418
    mov.w   r12, #(1 << 28)
    str     r12, [r3]
#endif
    /* Return to the selected task using its saved EXC_RETURN. */
    bx      lr


.size PendSV_Handler, .-PendSV_Handler


/* ============================================================================
 * First Task Startup
 * ========================================================================== */

.global nxt_port_start_first_task
.type   nxt_port_start_first_task, %function
.thumb_func
/**
 * @brief Restore and start the first scheduled task.
 *
 * @details
 * Loads the initial task context from the current TCB, restores its
 * software-managed registers, configures PSP for Thread mode, and performs
 * exception return into the task.
 *
 * @note
 * This function must execute in Handler mode, normally through the
 * bootstrap SVC handling path. EXC_RETURN must not be used as an exception
 * return value from ordinary Thread mode.
 *
 * @note
 * The initial task context must be constructed by nxt_port_stack_init().
 */
nxt_port_start_first_task:

    /* Obtain the current task TCB pointer. */
    ldr     r0, =nxt_current_tcb
    ldr     r0, [r0]

    /* Validate the current task TCB. */
    cbz     r0, .Lnxt_context_fault

    /* Restore the initial task software context. */
    NXT_CONTEXT_RESTORE

    /*
     * Configure Thread mode to use PSP.
     *
     * CONTROL = 0x02:
     * - Privileged Thread mode.
     * - Process Stack Pointer selected.
     */
    movs    r2, #NXT_PORT_CONTROL_SPSEL
    msr     control, r2

    /* Ensure the CONTROL update takes effect before exception return. */
    isb

    /* Return to the first task using its initial EXC_RETURN. */
    bx      lr

.size nxt_port_start_first_task, .-nxt_port_start_first_task

/* ============================================================================
 * Context-Switch Failure
 * ========================================================================== */

/**
 * @brief Handle an invalid context-switch state.
 *
 * @details
 * An invalid current TCB, selected TCB, or saved stack pointer indicates
 * a fatal kernel context-switch error.
 *
 * The undefined instruction raises a UsageFault, which escalates to
 * HardFault when UsageFault handling is disabled.
 */
.Lnxt_context_fault:

    udf     #0

    /* Prevent execution from continuing if the fault unexpectedly returns. */
    b       .Lnxt_context_fault


/* ============================================================================
 * End of File
 * ========================================================================== */
