/******************************************************************************
 * @file    nxt_idle_task.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal kernel idle-task implementation.
 *
 * @details
 * Owns the idle task's static TCB and stack. The task continuously accounts
 * idle cycles, invokes the weak user hook, and flushes trace output when trace
 * support is enabled.
 *
 * @note
 * The low-power wait instruction and other prospective background services are
 * intentionally left as future work in the existing loop.
 *
 * @warning
 * Creation failure is not observable because nxt_idle_task_create() discards
 * the status returned by __nxt_internal_task_create().
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_idle_task.h"

#include "nxt_task.h"
#include "nxt_cpu_stats.h"
#include "nxt_api.h"
#include "nxt_trace_internal.h"
#include "nxt_port.h"

/*----------------------------------------------------------------------------
 * Internal Kernel Objects
 *---------------------------------------------------------------------------*/

/**
 * @brief Statically allocated idle-task control block.
 */
static nxt_tcb_t g_idle_tcb;

/**
 * @brief Statically allocated idle-task stack in 32-bit words.
 */
static uint32_t g_idle_stack[NXT_IDLE_STACK_SIZE];

/*----------------------------------------------------------------------------
 * Internal Idle Task
 *---------------------------------------------------------------------------*/

/**
 * @brief Kernel idle thread.
 *
 * This task never blocks and is always ready.
 * It executes whenever no other task is runnable.
 *
 * @param[in] arg Unused task argument supplied as NULL during creation.
 * @warning The loop has no delay or WFI and therefore runs continuously while
 * selected.
 */
static void nxt_idle_task(void *arg)
{
    (void)arg;

    while (1)
    {
        /*--------------------------------------------------------------
         * CPU runtime statistics
         *-------------------------------------------------------------*/
        nxt_cpu_stats_idle_tick();

        /*--------------------------------------------------------------
         * Optional user hook
         *-------------------------------------------------------------*/
        nxt_idle_hook();

        /*--------------------------------------------------------------
         * Event Trace
         *-------------------------------------------------------------*/
#if CONFIG_NXT_TRACE_ENABLE
        nxt_trace_flush();
#endif

        /*--------------------------------------------------------------
         * Future extensions
         *-------------------------------------------------------------*/

        // nxt_port_wfi();
        /*
         * Deferred task cleanup
         * Deferred ISR processing
         * Background memory cleanup
         * Watchdog service
         * Background diagnostics
         */
    }
}

/*----------------------------------------------------------------------------
 * Create Idle Task
 *---------------------------------------------------------------------------*/

nxt_kernel_status_t nxt_idle_task_create(void)
{
    return __nxt_internal_task_create(
        &g_idle_tcb,
        nxt_idle_task,
        NULL,
        (const uint8_t *)"Idle Task",
        g_idle_stack,
        NXT_IDLE_STACK_SIZE,
        NXT_IDLE_PRIORITY,
        NXT_PRIV_KERNEL,
        NXT_PERM_ALL
    );
}

/*----------------------------------------------------------------------------
 * Get Idle Task
 *---------------------------------------------------------------------------*/
nxt_tcb_t *
nxt_idle_task_get_tcb(void)
{
    return &g_idle_tcb;
}

/*----------------------------------------------------------------------------
 * Weak User Hook
 *---------------------------------------------------------------------------*/

__attribute__((weak))
/* Default no-op hook; applications may provide a strong definition. */
void nxt_idle_hook(void)
{
    /*
     * User may override.
     */
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
