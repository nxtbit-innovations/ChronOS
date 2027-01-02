
/******************************************************************************
 * @file    nxt_port_panic.c
 * @author  ChronOS
 * @date    2027-01-02
 * @version 0.1.0
 * @brief   ARM Cortex-M4 panic diagnostic capture.
 *
 * @details
 * Implements Cortex-M4-specific panic diagnostic capture and fault exception
 * handling.
 *
 * The module retains one static diagnostic record containing the interrupted
 * processor context and SCB fault-status registers.
 *
 * The generic ChronOS panic subsystem accesses this record through the
 * architecture-independent nxt_port_panic_capture() interface.
 *
 * @note
 * This module is private to the Cortex-M4 architecture port.
 *
 * @copyright
 * Copyright (c) 2027 NxtBits Innovations.
 * All rights reserved.
 ******************************************************************************/

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// #include "core_cm4.h"
#include "stm32f401xe.h"

#include "nxt_panic.h"
#include "nxt_port_panic.h"
#include "nxt_port_panic_arch.h"


/*==============================================================================
 *                         MODULE-PRIVATE DATA
 *============================================================================*/

/**
 * @brief Retained Cortex-M4 panic diagnostic record.
 *
 * @note
 * Static storage ensures that the record remains available after panic
 * capture returns.
 */
static nxt_port_m4_panic_diagnostics_t g_port_panic_diagnostics;


/*==============================================================================
 *                         INTERNAL HELPERS
 *============================================================================*/

/**
 * @brief Captures Cortex-M4 processor special registers.
 *
 * @param[out] context Destination processor context.
 *
 * @details
 * Captures the current MSP, PSP, CONTROL, PRIMASK, BASEPRI and FAULTMASK
 * register values.
 *
 * @note
 * These values describe the processor state at diagnostic-capture time.
 * They are not necessarily the values that existed before exception entry.
 */
static void nxt_port_panic_capture_special_registers(
    nxt_port_m4_cpu_context_t *context)
{
    context->msp      = __get_MSP();
    context->psp      = __get_PSP();
    context->control  = __get_CONTROL();
    context->primask  = __get_PRIMASK();
    context->basepri  = __get_BASEPRI();
    context->faultmask = __get_FAULTMASK();
}


/**
 * @brief Captures Cortex-M4 SCB fault-status registers.
 *
 * @param[out] fault Destination fault-register snapshot.
 *
 * @details
 * Captures the configurable fault status, HardFault status, fault-address
 * registers and system-handler control and state register.
 *
 * @note
 * MMFAR and BFAR are meaningful only when their corresponding validity
 * bits are set in CFSR:
 *
 * - CFSR bit 7: MMARVALID.
 * - CFSR bit 15: BFARVALID.
 */
static void nxt_port_panic_capture_fault_registers(
    nxt_port_m4_fault_regs_t *fault)
{
    fault->cfsr  = SCB->CFSR;
    fault->hfsr  = SCB->HFSR;
    fault->mmfar = SCB->MMFAR;
    fault->bfar  = SCB->BFAR;
    fault->shcsr = SCB->SHCSR;
}


/**
 * @brief Extracts the core exception frame.
 *
 * @param[in]  exception_context Cortex-M4 exception context.
 * @param[out] cpu               Destination processor context.
 *
 * @return true when a core exception frame was available; otherwise false.
 *
 * @details
 * EXC_RETURN bit 4 identifies the hardware exception frame format:
 *
 * - Bit 4 = 1: Basic frame.
 * - Bit 4 = 0: Extended floating-point frame.
 *
 * For an extended frame, the core register frame follows the 18-word
 * floating-point portion.
 *
 * The optional alignment word indicated by stacked xPSR bit 9 is located
 * after the core frame and does not alter the core-register offset.
 *
 * @warning
 * The supplied stack frame must be readable. This function does not attempt
 * to recover from a corrupted or inaccessible exception stack.
 */
static bool nxt_port_panic_capture_exception_frame(
    const nxt_port_m4_exception_context_t *exception_context,
    nxt_port_m4_cpu_context_t *cpu)
{
    const uint32_t *core_frame;
    uint32_t core_frame_offset = 0U;

    if ((exception_context == NULL) ||
        (exception_context->stack_frame == NULL))
    {
        return false;
    }

    /* Extended floating-point frame: 18 words precede the core frame. */
    if ((exception_context->exc_return & (1UL << 4U)) == 0U)
    {
        core_frame_offset = 18U;
    }

    core_frame = &exception_context->stack_frame[core_frame_offset];

    /* Capture hardware-stacked core registers. */
    cpu->r0   = core_frame[0];
    cpu->r1   = core_frame[1];
    cpu->r2   = core_frame[2];
    cpu->r3   = core_frame[3];
    cpu->r12  = core_frame[4];
    cpu->lr   = core_frame[5];
    cpu->pc   = core_frame[6];
    cpu->xpsr = core_frame[7];

    cpu->exc_return = exception_context->exc_return;

    return true;
}


/**
 * @brief Maps a Cortex-M4 fault identifier to a generic panic reason.
 *
 * @param[in] fault_id Cortex-M4 exception number.
 *
 * @return Corresponding generic ChronOS panic reason.
 */
static nxt_panic_reason_t nxt_port_panic_map_fault_reason(
    uint32_t fault_id)
{
    switch (fault_id)
    {
        case NXT_PORT_FAULT_HARD:
            return NXT_PANIC_HARDFAULT;

        case NXT_PORT_FAULT_MEMMANAGE:
            return NXT_PANIC_MEMFAULT;

        case NXT_PORT_FAULT_BUS:
            return NXT_PANIC_BUSFAULT;

        case NXT_PORT_FAULT_USAGE:
            return NXT_PANIC_USAGEFAULT;

        default:
            return NXT_PANIC_UNKNOWN;
    }
}


/*==============================================================================
 *                         GENERIC PORT INTERFACE
 *============================================================================*/

/**
 * @brief Captures Cortex-M4-specific panic diagnostics.
 *
 * @param[in]  exception_context Opaque Cortex-M4 exception context, or NULL.
 * @param[out] diagnostics_size  Receives diagnostic-record size in bytes.
 *
 * @return Pointer to the retained Cortex-M4 diagnostic record.
 *
 * @details
 * Captures processor special registers and SCB fault registers. When an
 * exception context is provided, also extracts the hardware-stacked core
 * registers and records the fault identifier.
 *
 * @note
 * The returned record has static storage duration.
 */
const void *nxt_port_panic_capture(
    const void *exception_context,
    uint32_t *diagnostics_size)
{
    const nxt_port_m4_exception_context_t *m4_context =
        (const nxt_port_m4_exception_context_t *)exception_context;

    /* Initialize the retained record for this panic capture. */
    g_port_panic_diagnostics =
        (nxt_port_m4_panic_diagnostics_t){0};

    /* Capture current processor special registers. */
    nxt_port_panic_capture_special_registers(
        &g_port_panic_diagnostics.cpu);

    /* Capture system fault-status registers. */
    nxt_port_panic_capture_fault_registers(
        &g_port_panic_diagnostics.fault);

    if (m4_context != NULL)
    {
        g_port_panic_diagnostics.fault_id = m4_context->fault_id;

        g_port_panic_diagnostics.exception_frame_valid =
            (uint32_t)nxt_port_panic_capture_exception_frame(
                m4_context,
                &g_port_panic_diagnostics.cpu);
    }

    if (diagnostics_size != NULL)
    {
        *diagnostics_size =
            (uint32_t)sizeof(g_port_panic_diagnostics);
    }

    return &g_port_panic_diagnostics;
}


/*==============================================================================
 *                         CORTEX-M4 FAULT ENTRY
 *============================================================================*/

/**
 * @brief Cortex-M4 fault exception C entry handler.
 *
 * @param[in] stack_frame Pointer to the raw hardware exception stack frame.
 * @param[in] exc_return  Original EXC_RETURN value.
 * @param[in] fault_id    Cortex-M4 exception number.
 *
 * @details
 * Constructs an architecture-specific exception context and transfers
 * control to the generic ChronOS panic subsystem.
 *
 * @warning
 * This function must not return.
 */
NXT_NORETURN
void nxt_port_fault_handler_c(
    uint32_t *stack_frame,
    uint32_t exc_return,
    uint32_t fault_id)
{
    const nxt_port_m4_exception_context_t exception_context =
    {
        .stack_frame = stack_frame,
        .exc_return  = exc_return,
        .fault_id    = fault_id
    };

    const nxt_panic_reason_t reason =
        nxt_port_panic_map_fault_reason(fault_id);

    nxt_panic_from_exception(
        reason,
        &exception_context);

    /* Defensive fallback if the panic implementation unexpectedly returns. */
    while (1)
    {
        /* Intentionally halt. */
    }
}


/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
