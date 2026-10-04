/******************************************************************************
 * @file    nxt_port.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Cortex-M4 port services for the NxtCore-SRT kernel.
 *
 * @details
 * Implements the C portion of the STM32F401RE architecture port, including
 * kernel exception priorities, PendSV requests, CoreSight trace setup,
 * timestamp access, processor identification, barriers, and low-power wait.
 *
 * Context save/restore and the SVC, PendSV, and HardFault exception entry
 * points reside in the assembly port supplied by the board or application.
 * The scheduler owns the task-state transition and publishes the current and
 * next TCB pointers before this module pends PendSV.
 *
 * Trace support is compile-time optional. When enabled, the DWT counter is a
 * free-running 32-bit cycle source and ITM output uses stimulus port zero.
 *
 * @note Context save and restore depend on the Cortex-M assembly port and the
 *       scheduler's task-control-block stack-pointer layout.
 *
 * @warning The current ITM writer is synchronous, emits a fixed marker byte,
 *          and does not terminate its poll when the timeout counter expires.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_port.h"
#include "nxt_config.h"

#include "stm32f401xe.h"
#include "core_cm4.h"

#include <stddef.h>

#include <stddef.h>

/* ============================================================================
 * Configuration
 * ========================================================================== */

/** @brief Requested asynchronous SWO bit rate in bits per second. */
#define NXT_PORT_SWO_BAUDRATE            (20000000UL)

/** @brief ITM stimulus-port index reserved for NxtCore trace output. */
#define NXT_PORT_TRACE_ITM_PORT          (0U)

/* ============================================================================
 * Port Initialization
 * ========================================================================== */

/*
 * @brief Configure exception priorities used by the kernel.
 *
 * @details
 * SVCall receives the highest configurable priority. PendSV and SysTick both
 * receive the lowest implemented priority, allowing ordinary interrupts and
 * SVC dispatch to complete before deferred scheduling work executes.
 */
void nxt_port_init(void)
{
    /* SVC dispatch must run above deferred scheduling exceptions. */
    NVIC_SetPriority(SVCall_IRQn, 0);

    /* Context switching is deferred until no higher-priority ISR is active. */
    NVIC_SetPriority(PendSV_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

    /* SysTick shares the lowest implemented priority with PendSV. */
    NVIC_SetPriority(SysTick_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

}

/* ============================================================================
 * Trigger Context Switch
 * ========================================================================== */

/*
 * @brief Request a PendSV-based context switch.
 *
 * @details
 * The barriers ensure the exception request and all preceding scheduler state
 * writes are observed before execution proceeds beyond this sequence.
 */
void nxt_trigger_context_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;

    __DSB();
    __ISB();
}

/* ============================================================================
 * Trace Hardware Initialization
 * ========================================================================== */

/*
 * @brief Configure the optional DWT timestamp and ITM/SWO trace path.
 *
 * @details
 * The trace block is touched only when global tracing is enabled. DWT setup is
 * independently controlled by CONFIG_NXT_TRACE_TIMESTAMP_DWT. ITM setup is
 * guarded by the port's NXT_CONFIG_TRACE_ITM symbol.
 */
void nxt_port_trace_init(void)
{
#if CONFIG_NXT_TRACE_ENABLE

    SystemCoreClockUpdate();

    /* Enable access to the CoreSight trace and debug blocks. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

#if CONFIG_NXT_TRACE_TIMESTAMP_DWT

    /* Begin timestamping from a known cycle count. */
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

#endif

#if NXT_CONFIG_TRACE_ITM

    /* Select asynchronous NRZ/UART encoding for the SWO pin. */
    TPI->SPPR = 2U;

    /* Derive the prescaler from the refreshed processor clock. */
    TPI->ACPR = (SystemCoreClock / NXT_PORT_SWO_BAUDRATE) - 1U;

    /* Disable continuous formatter operation. */
    TPI->FFCR = 0x00000100U;

    /* Unlock the ITM register bank before configuration. */
    ITM->LAR = 0xC5ACCE55U;


    /* Enable the ITM, local timestamps, and SWO forwarding. */
    ITM->TCR =
          ITM_TCR_ITMENA_Msk
        | ITM_TCR_TSENA_Msk
        | ITM_TCR_SWOENA_Msk;

    /* Make the trace channel visible through stimulus port zero. */
    ITM->TER |=
        (1UL << NXT_PORT_TRACE_ITM_PORT);

#endif

#endif
}

/* ============================================================================
 * Trace Write
 * ========================================================================== */

/*
 * @brief Perform polling writes to ITM stimulus port zero.
 *
 * @param[in] data   Source-buffer address used for null validation.
 * @param[in] length Number of marker writes to attempt.
 *
 * @details
 * The compiled ITM path validates the buffer address and ITM enable state,
 * then polls before each byte-sized write. The present implementation emits a
 * fixed marker byte rather than reading the caller's buffer. Its timeout
 * counter also wraps instead of exiting the polling loop when it reaches zero.
 */
void nxt_port_trace_write(
        const uint8_t *data,
        uint32_t length)
{

#if CONFIG_NXT_TRACE_ITM

    uint32_t timeout;;

    if(data == NULL)
        return;

    /* Skip output unless an attached debugger or firmware enabled the ITM. */
    if((ITM->TCR & ITM_TCR_ITMENA_Msk) == 0U)
        return;

    for(uint32_t i = 0; i < length; i++)
    {
        timeout = NXT_CONFIG_TRACE_ITM_TIMEOUT;

        /* Polling is synchronous; no scheduler blocking or wakeup is used. */
        while(ITM->PORT[NXT_PORT_TRACE_ITM_PORT].u32 == 0U) {
            timeout--;
            if(timeout == 0U)
                continue; /* Rechecks the same port after the counter wraps. */
        }

        /* The current implementation emits a marker, not data[i]. */
        ITM->PORT[NXT_PORT_TRACE_ITM_PORT].u8 = 'A';
    }

#else

    (void)data;
    (void)length;

#endif
}

/* ============================================================================
 * Timestamp Provider
 * ========================================================================== */

/*
 * @brief Read the configured high-resolution timestamp source.
 *
 * @return Current 32-bit DWT cycle count when enabled; otherwise 0U.
 */
uint32_t nxt_port_get_timestamp(void)
{
#if CONFIG_NXT_TRACE_TIMESTAMP_DWT

    return DWT->CYCCNT;

#else

    return 0U;

#endif
}

/* ============================================================================
 * CPU Identifier
 * ========================================================================== */

/*
 * @brief Report the processor index for this single-core port.
 *
 * @return Always 0U.
 */
uint32_t nxt_port_get_cpu_id(void)
{
    /* STM32F401RE provides one Cortex-M4 processor. */
    return 0U;
}

/* ============================================================================
 * Wait For Interrupt
 * ========================================================================== */

/*
 * @brief Execute the Cortex-M wait-for-interrupt instruction.
 */
void nxt_port_wfi(void)
{
    __WFI();
}

/* ============================================================================
 * Barrier Instructions
 * ========================================================================== */

/*
 * @brief Execute a data synchronization barrier.
 */
void nxt_port_dsb(void)
{
    __DSB();
}

/*
 * @brief Execute an instruction synchronization barrier.
 */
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

/* ============================================================================
 * Debug Exception State
 * ========================================================================== */

/*
 * @brief Reserved hook for future exception-state trace output.
 *
 * @param[in] location Caller description; currently ignored.
 *
 * @details
 * This placeholder deliberately has no observable behavior. The retained TODO
 * identifies the processor state intended for a future NxTrace implementation.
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
