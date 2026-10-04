/******************************************************************************
 * @file    nxt_port.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Architecture-port interface for the NxtCore-SRT kernel.
 *
 * @details
 * This header defines the processor-dependent services used by the portable
 * kernel: exception-priority initialization, deferred context switching,
 * interrupt control, timestamp acquisition, trace output, barriers, and
 * low-power waiting.
 *
 * The implementation in this component targets an ARM Cortex-M4. Context
 * restore and exception handlers are supplied in assembly by the selected
 * board or application target.
 *
 * @note
 * The interrupt-control entry points are part of the port contract, but this
 * component does not provide their definitions. A platform integration that
 * uses them must supply compatible implementations.
 *
 * @warning Context-switch assembly assumes that the saved stack pointer is
 *          stored at offset zero of each task control block and that task
 *          stacks contain the expected Cortex-M exception-frame layout.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PORT_H
#define NXT_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * Port Initialization
 * ========================================================================== */

/**
 * @brief Configure kernel exception priorities for the Cortex-M port.
 *
 * @details
 * Sets SVCall to priority zero and sets both PendSV and SysTick to the lowest
 * priority representable by the implemented NVIC priority bits. This keeps
 * system-call dispatch above the deferred context-switch mechanism.
 *
 * Trace and timestamp hardware are initialized separately by
 * nxt_port_trace_init().
 *
 * @pre CMSIS device and core register definitions must match the target MCU.
 */
void nxt_port_init(void);

/* ============================================================================
 * Context Switching
 * ========================================================================== */

/**
 * @brief Pend a deferred task-context switch.
 *
 * @details
 * Sets the Cortex-M PendSV pending bit, then executes data and instruction
 * synchronization barriers. The scheduler must populate nxt_current_tcb and
 * nxt_next_tcb before making this request.
 *
 * The switch occurs asynchronously when PendSV can run; this function does
 * not select the next task.
 */
void nxt_trigger_context_switch(void);

/**
 * @brief Restore the first task and transfer execution to Thread mode.
 *
 * @details
 * Loads the stack pointer stored at offset zero of nxt_current_tcb, restores
 * R4-R11, selects the process stack pointer (PSP), and performs an exception
 * return to Thread mode using the PSP.
 *
 * @pre Must be called from exception context after nxt_current_tcb has been
 *      set to a valid task whose stack contains the software-saved registers
 *      followed by a Cortex-M hardware exception frame.
 *
 * @warning This function does not return to its caller.
 */
__attribute__((naked))
void nxt_start_first_task(void);

/* ============================================================================
 * Interrupt Control
 * ========================================================================== */

/**
 * @brief Disable interrupts through the platform port.
 *
 * @note No definition is provided by this component.
 */
void nxt_port_disable_interrupts(void);

/**
 * @brief Enable interrupts through the platform port.
 *
 * @note No definition is provided by this component.
 */
void nxt_port_enable_interrupts(void);

bool nxt_port_memory_is_valid(
    const void *address,
    uint32_t size,
    bool write_access);

/**
 * @brief Enter a platform critical section and preserve interrupt state.
 *
 * @note No definition is provided by this component.
 *
 * @return An opaque representation of the interrupt state before entry.
 */
uint32_t nxt_port_enter_critical(void);

/**
 * @brief Restore the interrupt state saved on critical-section entry.
 *
 * @param[in] state Opaque state returned by the matching call to
 *                  nxt_port_enter_critical(). Pass it back unchanged.
 *
 * @note No definition is provided by this component.
 */
void nxt_port_exit_critical(uint32_t state);

/* ============================================================================
 * Timestamp
 * ========================================================================== */

/**
 * @brief Read the port's high-resolution timestamp source.
 *
 * @details
 * Returns the Cortex-M DWT cycle counter when
 * CONFIG_NXT_TRACE_TIMESTAMP_DWT is enabled. The counter is initialized by
 * nxt_port_trace_init(), wraps modulo 2^32, and advances in processor cycles.
 * When DWT timestamps are disabled, this function returns zero.
 *
 * @return Current DWT cycle count, or zero when DWT timestamps are disabled.
 */
uint32_t nxt_port_get_timestamp(void);

/* ============================================================================
 * Trace Support
 * ========================================================================== */

/**
 * @brief Initialize the configured Cortex-M trace hardware.
 *
 * @details
 * When tracing is enabled, refreshes SystemCoreClock and optionally resets and
 * enables the DWT cycle counter. If ITM support is selected by the port build,
 * the function also configures SWO for NRZ/UART operation and enables stimulus
 * port zero.
 *
 * @note This function does nothing when CONFIG_NXT_TRACE_ENABLE is disabled.
 */
void nxt_port_trace_init(void);

/**
 * @brief Submit bytes to the configured ITM stimulus port.
 *
 * @param[in] data   Address of the source buffer. A null pointer causes an
 *                   immediate return when the ITM path is compiled in.
 * @param[in] length Number of stimulus-port writes to attempt.
 *
 * @details
 * The function returns without output when CONFIG_NXT_TRACE_ITM is disabled
 * or when the ITM itself is not enabled. The enabled path polls stimulus port
 * zero before each write.
 *
 * @warning The current implementation writes the literal character `A` for
 *          every requested byte; it does not transmit the contents of data.
 * @warning The current timeout counter does not terminate a stalled poll. If
 *          the port remains unavailable, the call continues waiting.
 */
void nxt_port_trace_write(
    const uint8_t *data,
    uint32_t length);

/* ============================================================================
 * Debug Support
 * ========================================================================== */

/**
 * @brief Placeholder for reporting processor exception state.
 *
 * @param[in] location Optional caller description. The current implementation
 *                     ignores this value.
 *
 * @details
 * No exception registers are currently captured or emitted.
 */
void nxt_debug_exception_state(const char *location);

/* ============================================================================
 * CPU Information
 * ========================================================================== */

/**
 * @brief Get the current processor identifier.
 *
 * @details
 * This Cortex-M4 port is single-core and therefore always reports processor
 * zero.
 *
 * @return Always 0U.
 */
uint32_t nxt_port_get_cpu_id(void);

/* ============================================================================
 * Barrier Instructions
 * ========================================================================== */

/**
 * @brief Execute a Cortex-M data synchronization barrier.
 *
 * @details
 * Blocks subsequent instruction execution until outstanding explicit memory
 * accesses have completed as defined by the architecture.
 */
void nxt_port_dsb(void);

/**
 * @brief Execute a Cortex-M instruction synchronization barrier.
 *
 * @details
 * Flushes the processor pipeline so subsequent instructions are fetched after
 * preceding context-changing operations take effect.
 */
void nxt_port_isb(void);

/* ============================================================================
 * Low-Power Support
 * ========================================================================== */

/**
 * @brief Wait for an interrupt using the Cortex-M WFI instruction.
 *
 * @details
 * The function resumes and returns after the processor completes the WFI
 * instruction. It does not alter scheduler state or interrupt masks.
 */
void nxt_port_wfi(void);

/*
 * Repeated declaration retained for source compatibility. The complete API
 * contract is documented with the naked declaration above.
 */
void nxt_start_first_task(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_PORT_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
