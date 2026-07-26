/**
 * =========================================================
 * NxtCore-SRT
 * Kernel Panic
 * ========================================================= */

#include "nxt_panic.h"
#include "nxt_tcb.h"
#include "stm32f401xe.h"
#include "core_cm4.h"
#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_trace.h"

static volatile nxt_panic_info_t g_panic;
static volatile bool             g_panic_active = false;

/* =========================================================
 * INTERNAL HELPERS
 * ========================================================= */
static void nxt_panic_capture_cpu(nxt_cpu_context_t *ctx, uint32_t *stack_frame)
{
    ctx->r0  = stack_frame[0];
    ctx->r1  = stack_frame[1];
    ctx->r2  = stack_frame[2];
    ctx->r3  = stack_frame[3];
    ctx->r12 = stack_frame[4];

    ctx->lr  = stack_frame[5];
    ctx->pc  = stack_frame[6];
    ctx->xpsr= stack_frame[7];

    ctx->msp = __get_MSP();
    ctx->psp = __get_PSP();

    ctx->control   = __get_CONTROL();
    ctx->primask   = __get_PRIMASK();
    ctx->basepri   = __get_BASEPRI();
    ctx->faultmask = __get_FAULTMASK();
}

static void capture_fault_registers(nxt_fault_regs_t *f)
{
    f->cfsr  = SCB->CFSR;
    f->hfsr  = SCB->HFSR;
    f->mmfar = SCB->MMFAR;
    f->bfar  = SCB->BFAR;
    f->shcsr = SCB->SHCSR;
}

#if NXT_PANIC_STACK_DUMP_SIZE
static void nxt_panic_dump_stack(uint32_t *sp)
{
    if (sp == NULL)
        return;

    uint32_t addr = (uint32_t)sp;

    // nxt_debug_event(NXT_EVT_DEBUG_MEM_ADDR, addr, DWT->CYCCNT);

    for (int i = 0; i < NXT_PANIC_STACK_DUMP_SIZE; i++)
    {
        uint32_t word = sp[i];

        // nxt_debug_event(
        //     NXT_EVT_DEBUG_MEM_DATA,
        //     i,
        //     word
        // );
    }
}
#endif

void nxt_kernel_panic(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t line,
    const char *message)
{
    __disable_irq();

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

/* =========================================================
 * FROM EXCEPTION HANDLER
 * ========================================================= */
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

/* =========================================================
 * GET INFO
 * ========================================================= */
const nxt_panic_info_t *nxt_panic_get_info(void)
{
    return (const nxt_panic_info_t *)&g_panic;
}

/* =========================================================
 * USER HOOK
 * ========================================================= */
__attribute__((weak))
void nxt_panic_user_hook(const nxt_panic_info_t *info)
{
    (void)info;
}

/* =========================================================
 * HARDFAULT HANDLER
 * ========================================================= */
void nxt_panic_hardfault_handler_c(uint32_t *stack_frame)
{
    nxt_cpu_context_t ctx;

    nxt_panic_capture_cpu(&ctx, stack_frame);

    ctx.sp = (uint32_t)stack_frame;

    nxt_panic_from_exception(NXT_PANIC_HARDFAULT, &ctx);

    while (1);
}
