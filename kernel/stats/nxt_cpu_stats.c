/******************************************************************************
 * @file    nxt_cpu_stats.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Cortex-M DWT-based CPU statistics implementation.
 *
 * @details
 * Records per-task execution deltas at scheduler switch boundaries and updates
 * aggregate counters from task switch-out and idle-loop notifications. System
 * utilization is derived on demand rather than stored continuously.
 *
 * Unsigned 32-bit subtraction handles one DWT counter wrap between samples.
 * Per-task totals use 64-bit accumulation, but individual measured slices are
 * limited to the counter's 32-bit modulo range.
 *
 * @note
 * The DWT cycle counter is shared with the port trace timestamp provider.
 *
 * @warning
 * CPU accounting includes interrupt time charged to the interrupted task.
 * Samples must occur within one DWT wrap; the kernel samples each tick.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_cpu_stats.h"
#include "nxt_tcb.h"
#include "nxt_kernel.h"
#include "nxt_idle_task.h"
#include "stm32f401xe.h"
#include "core_cm4.h"

/*==============================================================================
 *                          PRIVATE VARIABLES
 *============================================================================*/

/** @brief Aggregate counters updated without locking or atomic snapshots. */
static volatile nxt_system_cpu_stats_t g_sys_stats;

/** @brief Shared DWT baseline for task, tick, idle and query samples. */
static uint32_t g_last_cycle = 0;
static nxt_tcb_t *g_accounted_task;
static uint64_t g_slice_cycles;

/* Sample at least once per tick, including long uninterrupted task runs. */
static void nxt_cpu_stats_account(void)
{
    uint32_t now = DWT->CYCCNT;
    uint32_t delta = now - g_last_cycle;
    g_last_cycle = now;
    if (g_accounted_task != NULL) {
        g_accounted_task->cpu_stats.runtime_cycles += delta;
        g_slice_cycles += delta;
        g_sys_stats.total_cycles += delta;
        if (g_accounted_task == nxt_idle_task_get_tcb()) {
            g_sys_stats.idle_cycles += delta;
        }
    }
}

/*==============================================================================
 *                          PRIVATE FUNCTIONS
 *============================================================================*/

/**
 * @brief Reads the Cortex-M DWT cycle counter directly.
 * @return Current 32-bit CYCCNT value.
 * @pre DWT access must be enabled by nxt_cpu_stats_init() or another subsystem.
 */
static inline uint32_t cpu_get_cycles(void)
{
    return DWT->CYCCNT;
}

/*==============================================================================
 *                          PUBLIC FUNCTIONS
 *============================================================================*/

/* Reset the shared DWT counter and all module-owned aggregate state. */
void nxt_cpu_stats_init(void)
{
    /* CoreSight trace access gates the DWT register block. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    g_last_cycle = 0;
    g_accounted_task = NULL;
    g_slice_cycles = 0;

    g_sys_stats.total_cycles = 0;
    g_sys_stats.idle_cycles = 0;
    g_sys_stats.context_switches = 0;
    g_sys_stats.cpu_usage_permille = 0;
}

/* Accumulate one modulo-2^32 task execution slice. */
void nxt_cpu_stats_task_switch_out(struct nxt_tcb *tcb)
{
    if (!tcb) return;

    nxt_cpu_stats_account();
    uint32_t delta = g_slice_cycles > UINT32_MAX ? UINT32_MAX : (uint32_t)g_slice_cycles;
    if (delta > tcb->cpu_stats.max_slice_cycles)
        tcb->cpu_stats.max_slice_cycles = delta;
    if (tcb->cpu_stats.min_slice_cycles == 0U || delta < tcb->cpu_stats.min_slice_cycles)
        tcb->cpu_stats.min_slice_cycles = delta;
    g_accounted_task = NULL;
}

/* Establish the task slice baseline and count this dispatch. */
void nxt_cpu_stats_task_switch_in(struct nxt_tcb *tcb)
{
    if (!tcb) return;

    nxt_cpu_stats_account();
    g_accounted_task = tcb;
    g_slice_cycles = 0U;
    tcb->cpu_stats.last_start_cycle = cpu_get_cycles();
    tcb->cpu_stats.context_switch_count++;

    g_sys_stats.context_switches++;
}

/* Sample the current task from the idle hook or kernel tick without overlap. */
void nxt_cpu_stats_idle_tick(void)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_cpu_stats_account();
    nxt_kernel_exit_critical(irq_state);
}

/* Copy aggregate state and derive utilization only in the caller's snapshot. */
void nxt_cpu_stats_get_system(nxt_system_cpu_stats_t *out)
{
    if (!out) return;

    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_cpu_stats_account();
    *out = g_sys_stats;
    nxt_kernel_exit_critical(irq_state);

    /* Preserve zero after initialization until at least one interval exists. */
    if (out->total_cycles > 0)
    {
        uint64_t active = out->total_cycles - out->idle_cycles;

        out->cpu_usage_permille =
            (uint32_t)((active * 1000ULL) / out->total_cycles);
    }
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
