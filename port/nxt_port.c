/**
 * ============================================================================
 * @file    nxt_port.c
 * @brief   NxtCore-SRT Cortex-M4 Architecture Port
 * ============================================================================
 * Architecture:
 *      ARM Cortex-M4
 *
 * Current Target:
 *      STM32F401RE
 * 
 * Responsibilities
 * ----------------------------------------------------------------------------
 *  • Processor initialization
 *  • Trace initialization
 *  • Timestamp provider
 *  • PendSV trigger
 *  • CPU information
 *  • Low-power support
 *
 * This module intentionally does NOT implement:
 *
 *      • Context switch assembly
 *      • SVC handler
 *      • PendSV handler
 *
 * Those are implemented in:
 *
 *      nxt_port_asm.s
 *
 * ============================================================================
 */

#include "nxt_port.h"
#include "nxt_config.h"

#include "stm32f401xe.h"
#include "core_cm4.h"

#include <stddef.h>

/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */

/*
 * SWO output frequency.
 */
#define NXT_PORT_SWO_BAUDRATE            (20000000UL)

/*
 * ITM stimulus port used by NxTrace.
 */
#define NXT_PORT_TRACE_ITM_PORT          (0U)

/*
 * ============================================================================
 * Port Initialization
 * ============================================================================
 */

void nxt_port_init(void)
{
    /* Set SVCall priority */
    NVIC_SetPriority(SVCall_IRQn, 0);

    /* Set PendSV to lowest priority */
    NVIC_SetPriority(PendSV_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

    /* Ensure SysTick lower than PendSV if used */
    NVIC_SetPriority(SysTick_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

}

/*
 * ============================================================================
 * Trigger Context Switch
 * ============================================================================
 */

void nxt_trigger_context_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;

    __DSB();
    __ISB();
}

/*
 * ============================================================================
 * Trace Hardware Initialization
 * ============================================================================
 */

void nxt_port_trace_init(void)
{
// #if NXT_CONFIG_TRACE_ENABLE
#if CONFIG_NXT_TRACE_ENABLE

    SystemCoreClockUpdate();

    /*
     * Enable CoreSight trace subsystem.
     */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

#if CONFIG_NXT_TRACE_TIMESTAMP_DWT

    /*
     * Enable DWT cycle counter.
     */
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

#endif

#if NXT_CONFIG_TRACE_ITM

    /*
     * Configure SWO protocol.
     *
     * NRZ / UART mode.
     */
    TPI->SPPR = 2U;

    /*
     * Configure SWO baudrate.
     */
    TPI->ACPR = (SystemCoreClock / NXT_PORT_SWO_BAUDRATE) - 1U;

    /*
     * Disable formatter.
     */
    TPI->FFCR = 0x00000100U;

    /*
     * Unlock ITM.
     */
    ITM->LAR = 0xC5ACCE55U;


    /*
     * Enable ITM.
     */
    ITM->TCR =
          ITM_TCR_ITMENA_Msk
        | ITM_TCR_TSENA_Msk
        | ITM_TCR_SWOENA_Msk;

    /*
     * Enable stimulus port.
     */
    ITM->TER |=
        (1UL << NXT_PORT_TRACE_ITM_PORT);

#endif

#endif
}

/*
 * ============================================================================
 * Trace Write
 * ============================================================================
 *
 * Sends binary data over ITM stimulus port.
 *
 * The trace core remains hardware independent.
 *
 * ============================================================================
 */

void nxt_port_trace_write(
        const uint8_t *data,
        uint32_t length)
{

#if CONFIG_NXT_TRACE_ITM

    uint32_t timeout;;

    if(data == NULL)
        return;

    /* Only transmit if ITM is enabled. */
    if((ITM->TCR & ITM_TCR_ITMENA_Msk) == 0U)
        return;

    for(uint32_t i = 0; i < length; i++)
    {
        timeout = NXT_CONFIG_TRACE_ITM_TIMEOUT;

        /* Wait until stimulus port becomes ready. */
        while(ITM->PORT[NXT_PORT_TRACE_ITM_PORT].u32 == 0U) {
            timeout--;
            if(timeout == 0U)
                continue; /* Drop the byte */
        }

        /* Write byte */
        ITM->PORT[NXT_PORT_TRACE_ITM_PORT].u8 = 'A';//data[i];
    }

#else

    (void)data;
    (void)length;

#endif
}

/*
 * ============================================================================
 * Timestamp Provider
 * ============================================================================
 *
 * Returns a high-resolution processor timestamp.
 *
 * Current implementation:
 *
 *      Cortex-M4
 *          DWT Cycle Counter
 *
 * ============================================================================
 */

uint32_t nxt_port_get_timestamp(void)
{
#if CONFIG_NXT_TRACE_TIMESTAMP_DWT

    return DWT->CYCCNT;

#else

    return 0U;

#endif
}

/*
 * ============================================================================
 * CPU Identifier
 * ============================================================================
 */

uint32_t nxt_port_get_cpu_id(void)
{
    /*
     * Cortex-M4
     *
     * Single-core processor.
     */
    return 0U;
}

/*
 * ============================================================================
 * Wait For Interrupt
 * ============================================================================
 */

void nxt_port_wfi(void)
{
    __WFI();
}

/*
 * ============================================================================
 * Barrier Instructions
 * ============================================================================
 */

void nxt_port_dsb(void)
{
    __DSB();
}

void nxt_port_isb(void)
{
    __ISB();
}

bool nxt_port_memory_is_valid(
        const void *address,
        uint32_t size,
        bool write_access)
{
    const uintptr_t ram_start = 0x20000000UL;
    const uintptr_t ram_end = 0x20018000UL;
    uintptr_t start;
    uintptr_t end;

    (void)write_access;

    if (address == NULL || size == 0U)
        return false;

    start = (uintptr_t)address;
    if (start < ram_start || start >= ram_end)
        return false;

    end = start + (uintptr_t)size;
    if (end < start || end > ram_end)
        return false;

    return (start & 0x3UL) == 0U;
}

/*
 * ============================================================================
 * Debug Exception State
 * ============================================================================
 */

void nxt_debug_exception_state(const char *location)
{
    (void)location;

    /*
     * TODO
     *
     * Dump:
     *
     *      IPSR
     *      MSP
     *      PSP
     *      CONTROL
     *      LR
     *      PC
     *      xPSR
     *
     * through NxTrace.
     */
}