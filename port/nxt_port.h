/**
 * ============================================================================
 * @file    nxt_port.h
 * @brief   NxtCore-SRT Architecture Port Interface
 * ============================================================================
 *
 * This module provides the architecture-dependent interface between the
 * portable NxtCore-SRT kernel and the target processor.
 *
 * Responsibilities:
 *
 *      • CPU initialization
 *      • Context switching
 *      • Interrupt control
 *      • Timestamp generation
 *      • Trace hardware support
 *      • Low-level debug support
 *
 * The scheduler, kernel, mutexes, timers and other kernel modules must
 * access processor-specific functionality only through this interface.
 *
 * ============================================================================
 */

#ifndef NXT_PORT_H
#define NXT_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/*
 * ============================================================================
 * Port Initialization
 * ============================================================================
 */

/**
 * @brief Initialize architecture-specific hardware.
 *
 * Performs processor-specific initialization required by the kernel.
 *
 * Typical responsibilities:
 *
 *      • Enable CPU features
 *      • Configure trace hardware
 *      • Initialize timestamp source
 *      • Configure exception priorities
 */
void nxt_port_init(void);

/*
 * ============================================================================
 * Context Switching
 * ============================================================================
 */

/**
 * @brief Trigger a PendSV context switch.
 *
 * Requests a deferred context switch.
 */
void nxt_trigger_context_switch(void);

/**
 * @brief Restore the first task context.
 *
 * Starts the scheduler by restoring the first task context.
 *
 * This function never returns.
 */
__attribute__((naked))
void nxt_start_first_task(void);

/*
 * ============================================================================
 * Interrupt Control
 * ============================================================================
 */

/**
 * @brief Disable interrupts.
 */
void nxt_port_disable_interrupts(void);

/**
 * @brief Enable interrupts.
 */
void nxt_port_enable_interrupts(void);

bool nxt_port_memory_is_valid(
    const void *address,
    uint32_t size,
    bool write_access);

/**
 * @brief Enter a critical section.
 *
 * @return Previous interrupt state.
 */
uint32_t nxt_port_enter_critical(void);

/**
 * @brief Exit a critical section.
 *
 * @param state Previous interrupt state returned by
 *              nxt_port_enter_critical().
 */
void nxt_port_exit_critical(uint32_t state);

/*
 * ============================================================================
 * Timestamp
 * ============================================================================
 */

/**
 * @brief Return current high-resolution timestamp.
 *
 * Typically:
 *
 *      Cortex-M
 *          DWT->CYCCNT
 *
 *      Cortex-A
 *          Generic Timer
 *
 * @return Timestamp value.
 */
uint32_t nxt_port_get_timestamp(void);

/*
 * ============================================================================
 * Trace Support
 * ============================================================================
 */

/**
 * @brief Initialize trace hardware.
 */
void nxt_port_trace_init(void);

/**
 * @brief Write trace bytes.
 *
 * @param data   Buffer to transmit.
 * @param length Number of bytes.
 */
void nxt_port_trace_write(
    const uint8_t *data,
    uint32_t length);

/*
 * ============================================================================
 * Debug Support
 * ============================================================================
 */

/**
 * @brief Dump processor exception state.
 *
 * @param location Caller description.
 */
void nxt_debug_exception_state(const char *location);

/*
 * ============================================================================
 * CPU Information
 * ============================================================================
 */

/**
 * @brief Get current processor ID.
 *
 * Returns:
 *
 *      Cortex-M : 0
 *      SMP      : CPU number
 *
 * @return CPU identifier.
 */
uint32_t nxt_port_get_cpu_id(void);

/*
 * ============================================================================
 * Barrier Instructions
 * ============================================================================
 */

/**
 * @brief Data Synchronization Barrier.
 */
void nxt_port_dsb(void);

/**
 * @brief Instruction Synchronization Barrier.
 */
void nxt_port_isb(void);

/*
 * ============================================================================
 * Low Power Support
 * ============================================================================
 */

/**
 * @brief Enter low-power wait state.
 *
 * Executes the processor's idle instruction.
 */
void nxt_port_wfi(void);

/**
 * @brief Restore the first task context and start the scheduler.
 *
 * This function restores the initial task context from its stack and
 * transfers execution to Thread mode. It never returns.
 */
void nxt_start_first_task(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_PORT_H */