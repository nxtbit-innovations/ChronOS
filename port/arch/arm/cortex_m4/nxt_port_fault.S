
/******************************************************************************
 * @file    nxt_port_fault.S
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   ARM Cortex-M4 fault exception handlers.
 *
 * @details
 * Implements the processor-specific entry handlers for Cortex-M4 fault
 * exceptions.
 *
 * Each handler identifies the stack pointer used by the interrupted context,
 * captures the exception return value, and transfers control to the common
 * NxtCore-SRT fault handler.
 *
 * The common C handler is responsible for interpreting the exception frame,
 * examining processor fault-status registers, recording diagnostic
 * information, and applying the kernel fault policy.
 *
 * The exception frame may be a basic or floating-point extended frame.
 * The original EXC_RETURN value is passed to the C handler to identify
 * the frame format.
 *
 * @note
 * Fault handling is expected to be non-returning. The common C handler
 * must not return to the faulting execution context.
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
 * @brief Common C fault handler.
 *
 * @param r0 Pointer to the raw exception stack frame.
 * @param r1 Original EXC_RETURN value.
 * @param r2 Fault exception identifier.
 *
 * @note
 * This function must not return.
 */
.extern nxt_panic_fault_handler_c


/* ============================================================================
 * Fault Identifiers
 * ========================================================================== */

.equ NXT_PORT_FAULT_HARD,       11
.equ NXT_PORT_FAULT_MEMMANAGE,  12
.equ NXT_PORT_FAULT_BUS,        13
.equ NXT_PORT_FAULT_USAGE,      14


/* ============================================================================
 * Common Fault Entry
 * ========================================================================== */

/**
 * @brief Capture the faulting context and enter the common fault handler.
 *
 * @details
 * Selects the stack pointer used by the interrupted context based on
 * EXC_RETURN bit 2.
 *
 * - Bit 2 = 0: Main Stack Pointer (MSP).
 * - Bit 2 = 1: Process Stack Pointer (PSP).
 *
 * The original EXC_RETURN value is preserved and passed to the C handler.
 *
 * Register usage:
 * - R0: Exception stack-frame pointer.
 * - R1: Original EXC_RETURN value.
 * - R2: Fault identifier.
 *
 * @param[in] fault_id Fault exception identifier.
 */
.macro NXT_FAULT_ENTRY fault_id

    /* Capture the original exception return value. */
    mov     r1, lr

    /* Select the stack used by the interrupted context. */
    tst     lr, #4
    ite     eq
    mrseq   r0, msp
    mrsne   r0, psp

    /* Supply the fault exception identifier. */
    movs    r2, #\fault_id

    /* Transfer control to the common C fault handler. */
    b       nxt_panic_fault_handler_c

.endm


/* ============================================================================
 * HardFault Handler
 * ========================================================================== */

.global HardFault_Handler
.type   HardFault_Handler, %function
.thumb_func

/**
 * @brief Handle a HardFault exception.
 *
 * @details
 * Handles escalated faults and other conditions that generate a HardFault
 * exception.
 */
.global nxt_port_fault_entry
nxt_port_fault_entry:
HardFault_Handler:

    NXT_FAULT_ENTRY NXT_PORT_FAULT_HARD

.size HardFault_Handler, .-HardFault_Handler


/* ============================================================================
 * Memory Management Fault Handler
 * ========================================================================== */

.global MemManage_Handler
.type   MemManage_Handler, %function
.thumb_func

/**
 * @brief Handle a Memory Management fault.
 *
 * @details
 * Handles memory protection violations, including MPU access violations
 * when memory protection is enabled.
 */
MemManage_Handler:

    NXT_FAULT_ENTRY NXT_PORT_FAULT_MEMMANAGE

.size MemManage_Handler, .-MemManage_Handler


/* ============================================================================
 * BusFault Handler
 * ========================================================================== */

.global BusFault_Handler
.type   BusFault_Handler, %function
.thumb_func

/**
 * @brief Handle a BusFault exception.
 *
 * @details
 * Handles bus-related access errors, including precise and imprecise
 * data access faults.
 */
BusFault_Handler:

    NXT_FAULT_ENTRY NXT_PORT_FAULT_BUS

.size BusFault_Handler, .-BusFault_Handler


/* ============================================================================
 * UsageFault Handler
 * ========================================================================== */

.global UsageFault_Handler
.type   UsageFault_Handler, %function
.thumb_func

/**
 * @brief Handle a UsageFault exception.
 *
 * @details
 * Handles processor usage errors, including undefined instructions,
 * invalid state transitions, and disabled coprocessor access.
 */
UsageFault_Handler:

    NXT_FAULT_ENTRY NXT_PORT_FAULT_USAGE

.size UsageFault_Handler, .-UsageFault_Handler


/* ============================================================================
 * End of File
 * ========================================================================== */
