/******************************************************************************
 * @file    nxt_panic.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Kernel panic capture and Cortex-M HardFault processing.
 *
 * @details
 * Implements terminal software and exception panic paths. The module retains
 * one static diagnostic record, samples Cortex-M fault state, records the
 * current task where available, and emits configured trace/debug diagnostics
 * before halting the processor.
 *
 * The assembly HardFault wrapper selects MSP or PSP from EXC_RETURN and passes
 * the resulting basic exception frame to nxt_panic_hardfault_handler_c().
 *
 * @note
 * The retained record uses ordinary static storage; it is not placed in a
 * reset-persistent or no-initialize memory section.
 *
 * @warning
 * The stack-dump helper currently reads configured words only; it does not
 * populate the stack or stack_size fields in the retained panic record.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_panic.h"
#include "nxt_tcb.h"
#include "stm32f401xe.h"
#include "core_cm4.h"
#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_trace.h"
#include "nxt_port.h"

/** @brief Module-owned diagnostic record for the most recent panic entry. */
static volatile nxt_panic_info_t g_panic;

/**
 * @brief Guards the exception panic path against recursive entry.
 * @note The software panic path tests this flag but does not set it.
 */
static volatile bool             g_panic_active = false;

/* =========================================================
 * INTERNAL HELPERS
 * ========================================================= */
/**
 * @brief Captures a Cortex-M basic exception frame and special registers.
 *
 * @param[out] ctx         Destination CPU-context record.
 * @param[in]  stack_frame Readable eight-word hardware exception frame.
 * @param[in]  exc_return  Original EXC_RETURN value.
 *
 * @note PRIMASK is sampled after the caller has disabled interrupts.
 */
static void nxt_panic_capture_cpu(nxt_cpu_context_t *ctx, uint32_t *stack_frame, uint32_t exc_return)
{
    uint32_t core_frame_offset = 0U;

    /* Determine whether the exception frame contains floating-point state. */
    if ((exc_return & 0x04) == 0U) {
        core_frame_offset = 18U;
    }

    /* Locate the core register frame. */
    uint32_t *core_frame = &stack_frame[core_frame_offset];

    ctx->r0  = core_frame[0];
    ctx->r1  = core_frame[1];
    ctx->r2  = core_frame[2];
    ctx->r3  = core_frame[3];
    ctx->r12 = core_frame[4];
    ctx->lr  = core_frame[5];
    ctx->pc  = core_frame[6];
    ctx->xpsr= core_frame[7];

    ctx->msp = __get_MSP();
    ctx->psp = __get_PSP();

    ctx->control   = __get_CONTROL();
    ctx->primask   = __get_PRIMASK();
    ctx->basepri   = __get_BASEPRI();
    ctx->faultmask = __get_FAULTMASK();
}

/**
 * @brief Samples Cortex-M fault status and address registers.
 * @param[out] f Destination fault-register record.
 */
static void capture_fault_registers(nxt_fault_regs_t *f)
{
    f->cfsr  = SCB->CFSR;
    f->hfsr  = SCB->HFSR;
    f->mmfar = SCB->MMFAR;
    f->bfar  = SCB->BFAR;
    f->shcsr = SCB->SHCSR;
}

#if NXT_PANIC_STACK_DUMP_SIZE
/**
 * @brief Reads configured words from an exception stack address.
 *
 * @param[in] sp First stack word to inspect, or NULL.
 *
 * @details The reads preserve the intended observation points for disabled
 * debug-event calls. The current implementation does not store or emit them.
 *
 * @warning A non-NULL pointer must make NXT_PANIC_STACK_DUMP_SIZE consecutive
 * words readable; no stack-boundary validation is performed.
 */
static void nxt_panic_dump_stack(uint32_t *sp)
{
    if (sp == NULL)
        return;

    uint32_t addr = (uint32_t)sp;

    /* Reserved for a future stack-address debug event. */
    // nxt_debug_event(NXT_EVT_DEBUG_MEM_ADDR, addr, DWT->CYCCNT);

    for (int i = 0; i < NXT_PANIC_STACK_DUMP_SIZE; i++)
    {
        uint32_t word = sp[i];

        /* Reading precedes a currently disabled per-word debug event. */
        // nxt_debug_event(
        //     NXT_EVT_DEBUG_MEM_DATA,
        //     i,
        //     word
        // );
    }
}
#endif

/*
 * @brief Captures a software-detected panic and halts with IRQs disabled.
 */
NXT_NORETURN
void nxt_kernel_panic(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t line,
    const char *message)
{
    __disable_irq();

    /* Do not overwrite an exception panic record during recursive entry. */
    if (g_panic_active) while (1); // prevent recursion

    g_panic.reason  = reason;
    g_panic.file    = file;
    g_panic.line    = line;
    g_panic.message = message;

    g_panic.tick = nxt_kernel_get_tick();
    g_panic.task = nxt_scheduler_get_current();

    capture_fault_registers((nxt_fault_regs_t *)&g_panic.fault);

#if NXT_DEBUG_ENABLE
    nxt_debug_event(
        NXT_EVT_DEBUG_EVENT_PANIC,
        reason,
        line);
#endif

    nxt_panic_user_hook((const nxt_panic_info_t *)&g_panic);

    while (1)
    {
        // __BKPT(0);
    }
}

/*==============================================================================
 *                       EXCEPTION PANIC ENTRY
 *============================================================================*/

/*
 * @brief Captures exception diagnostics and halts on breakpoint instructions.
 */
void nxt_panic_from_exception(nxt_panic_reason_t reason,
                              nxt_cpu_context_t *ctx)
{
    __disable_irq();

    if (g_panic_active)
        while (1);

    g_panic_active = true;

    g_panic.reason = reason;
    g_panic.task   = nxt_scheduler_get_current();

    if (ctx)
    {
        g_panic.cpu = *ctx;

#if NXT_PANIC_ENABLE_STACK_DUMP
        nxt_panic_dump_stack((uint32_t *)ctx->sp);
#endif
    }

    capture_fault_registers((nxt_fault_regs_t *)&g_panic.fault);


    NXTRACE_EVENT(
        NXT_TRACE_EVENT_PANIC,
        NULL,
        reason,
        (uint32_t)&g_panic
    );


#if NXT_DEBUG_ENABLE
    nxt_debug_event(NXT_EVT_DEBUG_EVENT_PANIC, reason, ctx ? ctx->pc : 0);
#endif

    while (1)
    {
        __BKPT(0);
    }
}

/*==============================================================================
 *                         DIAGNOSTIC ACCESS
 *============================================================================*/

/* @brief Returns a read-only view of the module-owned panic record. */
const nxt_panic_info_t *nxt_panic_get_info(void)
{
    return (const nxt_panic_info_t *)&g_panic;
}

/*==============================================================================
 *                            USER HOOK
 *============================================================================*/

/*
 * @brief Default no-op software-panic notification hook.
 */
__attribute__((weak))
void nxt_panic_user_hook(const nxt_panic_info_t *info)
{
    (void)info;
}

/*==============================================================================
 *                         HARDFAULT C ENTRY
 *============================================================================*/

/*
 * @brief Captures a basic HardFault exception frame and enters panic handling.
 */
void nxt_panic_fault_handler_c(
    uint32_t *stack_frame,
    uint32_t exc_return,
    uint32_t fault_id)
{
    nxt_cpu_context_t ctx;

    nxt_panic_capture_cpu(&ctx, stack_frame, exc_return);

    ctx.sp = (uint32_t)stack_frame;

    nxt_panic_from_exception(fault_id, &ctx);

    while (1);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
