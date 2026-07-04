#include "nxt_port.h"
#include "nxt_scheduler.h"

#include "stm32f401xe.h"
#include "core_cm4.h"
#include "nxt_debug.h"




static void nxt_debug_hw_init(void)
{
    /* Enable DWT cycle counter */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    /* Enable DWT cycle counter */
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* Configure SW0 (NRZ/Async Mode) */
    TPI->SPPR = 2u;

    /* SW0 = 2 MHz */
    TPI->ACPR = (SystemCoreClock/ 2000000U) - 1u;

    /* Disable formatter */
    TPI->FFCR = 0x00000100U;
}

/* =========================================================
 * PORT INIT (CMSIS way)
 * ========================================================= */

void nxt_port_init(void)
{
    /* Set PendSV to lowest priority */
    NVIC_SetPriority(PendSV_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

    /* Ensure SysTick lower than PendSV if used */
    NVIC_SetPriority(SysTick_IRQn, 0xFE);

    nxt_debug_hw_init();
    nxt_debug_init();
}

/* =========================================================
 * TRIGGER CONTEXT SWITCH (PendSV)
 * ========================================================= */

void nxt_trigger_context_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
}

/* =========================================================
 * START FIRST TASK
 * =========================================================
 * Restores PSP and returns to thread mode
 * ========================================================= */

__attribute__((naked)) void nxt_start_first_task(void)
{
    __asm volatile(
        /* -----------------------------------------------------
         * Load current TCB pointer
         * ----------------------------------------------------- */
        "ldr r0, =nxt_current_tcb\n"
        "ldr r0, [r0]\n"

        /* -----------------------------------------------------
         * Load SP from TCB->sp (offset 0)
         * ----------------------------------------------------- */
        "ldr r1, [r0]\n"          /* r1 = tcb->sp */

        /* -----------------------------------------------------
         * Restore R4-R11 from task stack
         * ----------------------------------------------------- */
        "ldmia r1!, {r4-r11}\n"

        /* -----------------------------------------------------
         * Update PSP
         * ----------------------------------------------------- */
        "msr psp, r1\n"

        /* -----------------------------------------------------
         * Switch to PSP (thread mode)
         * ----------------------------------------------------- */
        "movs r2, #2\n"
        "msr control, r2\n"
        "isb\n"

        /* -----------------------------------------------------
         * Return to thread mode (EXC_RETURN)
         * ----------------------------------------------------- */
        "ldr lr, =0xFFFFFFFD\n"
        "bx lr\n"
    );
}

