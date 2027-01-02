
/******************************************************************************
 * @file    nxt_port_panic_arch.h
 * @author  ChronOS
 * @date    2027-01-02
 * @version 0.1.0
 * @brief   ARM Cortex-M4 panic diagnostic definitions.
 *
 * @details
 * Defines Cortex-M4-specific exception context, processor register snapshots,
 * fault-status information and diagnostic capture interfaces.
 *
 * These definitions are private to the Cortex-M4 architecture port.
 *
 * @note
 * This header must not be included by architecture-independent kernel modules.
 *
 * @copyright
 * Copyright (c) 2027 NxtBits Innovations.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PORT_PANIC_ARCH_H
#define NXT_PORT_PANIC_ARCH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif


/*==============================================================================
 *                         CORTEX-M4 FAULT IDENTIFIERS
 *============================================================================*/

/**
 * @brief Cortex-M4 fault exception identifiers.
 *
 * @note
 * Values correspond to the Cortex-M4 exception numbers.
 */
typedef enum
{
    NXT_PORT_FAULT_HARD      = 11U,
    NXT_PORT_FAULT_MEMMANAGE = 12U,
    NXT_PORT_FAULT_BUS       = 13U,
    NXT_PORT_FAULT_USAGE     = 14U

} nxt_port_fault_id_t;


/*==============================================================================
 *                         EXCEPTION CONTEXT
 *============================================================================*/

/**
 * @brief Cortex-M4 exception context supplied by the fault entry handler.
 *
 * @details
 * Contains the information required to interpret the hardware exception
 * stack frame.
 *
 * stack_frame points to the raw hardware exception frame selected by the
 * assembly fault entry handler.
 *
 * exc_return contains the original EXC_RETURN value from LR.
 *
 * The stack frame may contain either a basic or extended floating-point
 * exception frame.
 *
 * @note
 * The structure does not own the memory referenced by stack_frame.
 * Its lifetime is limited to the active exception handler.
 */
typedef struct
{
    /**
     * @brief Pointer to the raw hardware exception stack frame.
     */
    const uint32_t *stack_frame;

    /**
     * @brief Original EXC_RETURN value.
     */
    uint32_t exc_return;

    /**
     * @brief Cortex-M4 fault exception identifier.
     */
    uint32_t fault_id;

} nxt_port_m4_exception_context_t;


/*==============================================================================
 *                         CPU CONTEXT SNAPSHOT
 *============================================================================*/

/**
 * @brief Cortex-M4 processor register snapshot.
 *
 * @details
 * Stores the interrupted core register state and relevant special
 * processor registers.
 *
 * The core registers R0-R3, R12, LR, PC and xPSR are extracted from
 * the hardware exception stack frame.
 *
 * Other processor registers are sampled directly by the port.
 *
 * @note
 * Values represent the processor state available during diagnostic capture.
 */
typedef struct
{
    /* Hardware-stacked core registers. */

    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;

    uint32_t lr;
    uint32_t pc;
    uint32_t xpsr;

    /* Stack pointer snapshots. */

    uint32_t msp;
    uint32_t psp;

    /* Processor control and interrupt state. */

    uint32_t control;
    uint32_t primask;
    uint32_t basepri;
    uint32_t faultmask;

    /* Original exception return value. */

    uint32_t exc_return;

} nxt_port_m4_cpu_context_t;


/*==============================================================================
 *                         FAULT STATUS SNAPSHOT
 *============================================================================*/

/**
 * @brief Cortex-M4 system fault-status register snapshot.
 *
 * @details
 * Stores the relevant System Control Block fault-status registers.
 *
 * These registers provide information about memory-management,
 * bus and usage faults, as well as escalated HardFault conditions.
 */
typedef struct
{
    uint32_t cfsr;
    uint32_t hfsr;

    uint32_t mmfar;
    uint32_t bfar;

    uint32_t shcsr;

} nxt_port_m4_fault_regs_t;


/*==============================================================================
 *                         PANIC DIAGNOSTIC RECORD
 *============================================================================*/

/**
 * @brief Complete Cortex-M4 panic diagnostic record.
 *
 * @details
 * Combines the captured processor context, fault-status registers and
 * exception metadata into one architecture-specific diagnostic record.
 *
 * This structure is owned by the Cortex-M4 port and is exposed to the
 * generic kernel through the opaque diagnostic pointer.
 *
 * @note
 * The record should have static storage duration.
 */
typedef struct
{
    /**
     * @brief Captured processor context.
     */
    nxt_port_m4_cpu_context_t cpu;

    /**
     * @brief Captured fault-status registers.
     */
    nxt_port_m4_fault_regs_t fault;

    /**
     * @brief Fault exception identifier.
     */
    uint32_t fault_id;

    /**
     * @brief Indicates whether a valid hardware exception frame was captured.
     */
    uint32_t exception_frame_valid;

} nxt_port_m4_panic_diagnostics_t;


/*==============================================================================
 *                         CORTEX-M4 FAULT ENTRY
 *============================================================================*/

/**
 * @brief Cortex-M4 C fault exception entry handler.
 *
 * @param[in] stack_frame Pointer to the raw hardware exception stack frame.
 * @param[in] exc_return  Original EXC_RETURN value.
 * @param[in] fault_id    Cortex-M4 fault exception identifier.
 *
 * @note
 * Called directly by nxt_port_fault.S.
 *
 * @note
 * This function must not return.
 */
void nxt_port_fault_handler_c(
    uint32_t *stack_frame,
    uint32_t exc_return,
    uint32_t fault_id);


#ifdef __cplusplus
}
#endif

#endif /* NXT_PORT_PANIC_ARCH_H */
