/******************************************************************************
 * @file    nxt_cpu_stats.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Cortex-M task-runtime and system-load accounting interface.
 *
 * @details
 * Defines per-task counters embedded in each TCB and a global system snapshot.
 * Scheduler switch hooks accumulate execution slices from the 32-bit DWT cycle
 * counter, while the idle-loop hook separately accumulates idle intervals.
 * Storage is entirely static and no dynamic allocation is used.
 *
 * @note
 * Cycle deltas use modulo-2^32 subtraction. They measure a single interval
 * correctly only when fewer than 2^32 processor cycles elapse between samples.
 *
 * @warning
 * Statistics updates and 64-bit snapshots are unsynchronized on the 32-bit
 * target. Concurrent readers can observe torn or internally inconsistent data.
 * The current idle baseline can also include non-idle time, so system CPU usage
 * is an estimate rather than an exact utilization measurement.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_CPU_STATS_H
#define NXT_CPU_STATS_H

#include <stdint.h>
#include <stdbool.h>

/*==============================================================================
 *                         PUBLIC TYPE DEFINITIONS
 *============================================================================*/

/** @brief Forward declaration of the task control block. */
struct nxt_tcb;

/** @brief Runtime counters embedded in one task control block. */
typedef struct nxt_task_cpu_stats_t
{
    uint64_t runtime_cycles; /**< Sum of recorded switch-in/out slice deltas. */
    uint32_t last_start_cycle; /**< DWT value captured on the latest switch-in. */
    uint32_t context_switch_count; /**< Number of recorded switch-ins. */
    uint32_t max_slice_cycles; /**< Largest recorded switch-out delta. */
    uint32_t min_slice_cycles; /**< Smallest recorded delta; zero is unset. */

} nxt_task_cpu_stats_t;

/**
 * @brief Aggregate CPU accounting snapshot.
 *
 * @note total_cycles is an accumulator of reported task slices and idle-hook
 * intervals, not a direct elapsed-time reading from boot.
 */
typedef struct nxt_system_cpu_stats_t
{
    uint64_t total_cycles; /**< Sum of intervals reported to system accounting. */

    uint64_t idle_cycles; /**< Sum of deltas reported by the idle-loop hook. */

    uint32_t context_switches; /**< Number of task switch-in notifications. */

    /* CPU usage percentage (0–1000 = 0.0%–100.0%) */
    uint32_t cpu_usage_permille; /**< Derived active fraction: 0 through 1000. */

} nxt_system_cpu_stats_t;

/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Enables and resets the Cortex-M DWT cycle counter and statistics.
 *
 * @details Enables CoreSight trace access, clears CYCCNT, enables cycle
 * counting, and zeros all module-owned aggregate state.
 *
 * @note Per-task statistics embedded in existing TCBs are not cleared.
 * @warning Resetting CYCCNT also resets timestamps observed by trace or other
 * subsystems sharing the DWT counter.
 */
void nxt_cpu_stats_init(void);

/**
 * @brief Records the beginning of a task execution slice.
 * @param[in,out] tcb Task being switched in, or NULL.
 * @note NULL is ignored. Otherwise the current DWT value is saved and both the
 * task and system switch-in counters are incremented.
 */
void nxt_cpu_stats_task_switch_in(struct nxt_tcb *tcb);

/**
 * @brief Accumulates the execution slice of a task being switched out.
 * @param[in,out] tcb Task being switched out, or NULL.
 * @note NULL is ignored. The modulo-2^32 delta from last_start_cycle updates
 * task runtime, minimum/maximum slice values, and system total_cycles.
 * @pre A matching switch-in must have established last_start_cycle.
 */
void nxt_cpu_stats_task_switch_out(struct nxt_tcb *tcb);

/**
 * @brief Accumulates cycles since the previous idle-hook invocation.
 *
 * @details Adds the DWT delta to both idle_cycles and total_cycles, then moves
 * the idle baseline to the current counter value.
 *
 * @warning The baseline is not reset when the idle task is switched in. The
 * first call, and the first call after active execution, can count non-idle
 * cycles as idle.
 */
void nxt_cpu_stats_idle_tick(void);

/**
 * @brief Copies aggregate counters and derives estimated active utilization.
 * @param[out] out Destination snapshot, or NULL.
 *
 * @details When total_cycles is nonzero, the returned cpu_usage_permille is
 * computed as `(total_cycles - idle_cycles) * 1000 / total_cycles`. The derived
 * value is written only to @p out, not back to the global accumulator.
 *
 * @note NULL is ignored without reporting an error.
 * @warning The snapshot is not atomic and the multiplication can eventually
 * overflow after sufficiently long cumulative operation.
 */
void nxt_cpu_stats_get_system(nxt_system_cpu_stats_t *out);

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
