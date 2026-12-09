
/******************************************************************************
 * @file    nxt_port.h
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   Processor port interface.
 *
 * @details
 * Defines the processor-dependent services required by the NxtCore-SRT
 * kernel. The port layer provides an abstraction between the portable
 * kernel and the underlying processor architecture.
 *
 * The interface covers processor initialization, task context management,
 * interrupt control, critical sections, system call invocation, memory
 * access validation, processor information and synchronization.
 *
 * Architecture-specific implementation details must remain inside the
 * selected port implementation.
 *
 * @warning
 * The implementation must maintain the context layout and calling
 * conventions expected by the corresponding task and scheduler components.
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
 * @brief Initialize processor services required by the kernel.
 *
 * @details
 * Configures the processor facilities required for kernel operation,
 * including exception priorities, context-switch support, and other
 * architecture-dependent initialization.
 *
 * Hardware-specific initialization that belongs to the platform or board
 * integration must be performed separately.
 *
 * @note
 * This function must be called before starting the kernel scheduler.
 */
void nxt_port_init(void);


/* ============================================================================
 * Task Context Initialization
 * ========================================================================== */

/**
 * @brief Task entry function type.
 *
 * @param[in] arg User-supplied task argument.
 */
typedef void (*nxt_port_task_entry_t)(void *arg);

/**
 * @brief Task termination function type.
 *
 * @details
 * Represents the function invoked when a task entry function returns.
 * The implementation must ensure that task termination does not return
 * to the completed task.
 */
typedef void (*nxt_port_task_exit_t)(void);

/**
 * @brief Construct the initial processor context for a task.
 *
 * @details
 * Initializes the stack with the register and execution context required
 * to start a newly created task.
 *
 * The resulting stack layout must match the context restoration mechanism
 * implemented by the selected architecture port.
 *
 * The returned stack pointer is stored in the task control block and is
 * subsequently used by the context-switch mechanism.
 *
 * @param[in] stack_base  Base address of the caller-owned stack memory.
 * @param[in] stack_words Capacity of the stack in 32-bit words.
 * @param[in] entry       Task entry function.
 * @param[in] arg         Argument passed to the task entry function.
 * @param[in] task_exit   Task termination function invoked if the task
 *                        entry function returns.
 *
 * @return
 * Initial saved stack pointer on success.
 * NULL if the supplied parameters or stack capacity are invalid.
 *
 * @pre
 * The caller must provide valid, writable stack memory that remains
 * allocated for the lifetime of the task.
 *
 * @note
 * The returned stack pointer is architecture-dependent and must not be
 * modified directly by portable kernel code.
 */
uint32_t *nxt_port_stack_init(
    uint32_t *stack_base,
    uint32_t  stack_words,
    nxt_port_task_entry_t entry,
    void     *arg,
    nxt_port_task_exit_t  task_exit
);


/* ============================================================================
 * Context Switching
 * ========================================================================== */

/**
 * @brief Request a deferred task-context switch.
 *
 * @details
 * Requests the processor to perform a context switch at the next
 * appropriate scheduling point.
 *
 * This function does not select the next task or perform the scheduler's
 * scheduling decision. Task selection remains the responsibility of the
 * kernel scheduler.
 *
 * @note
 * The context switch may occur asynchronously after this function returns.
 */
void nxt_trigger_context_switch(void);

/**
 * @brief Restore the first task and transfer execution to task context.
 *
 * @details
 * Restores the execution context of the first scheduled task and transfers
 * processor execution from the startup context to the task context.
 *
 * The initial task must have a valid context constructed by
 * nxt_port_stack_init().
 *
 * @pre
 * The scheduler must have selected and initialized a valid first task.
 *
 * @warning
 * This function does not return to its caller.
 */
void nxt_port_start_first_task(void);


/* ============================================================================
 * Interrupt Control
 * ========================================================================== */

/**
 * @brief Disable processor interrupts.
 *
 * @details
 * Disables the interrupt sources covered by the port's interrupt-control
 * mechanism.
 *
 * This operation does not preserve the previous interrupt state.
 *
 * @warning
 * Use the critical-section interface when interrupt state must be
 * preserved across nested operations.
 */
void nxt_port_disable_interrupts(void);

/**
 * @brief Enable processor interrupts.
 *
 * @details
 * Enables the interrupt sources controlled by the corresponding
 * interrupt-disable operation.
 *
 * @warning
 * This function does not restore a previously saved interrupt state.
 * It must not be used as a substitute for nxt_port_exit_critical().
 */
void nxt_port_enable_interrupts(void);


/**
 * @brief Determine whether the processor is executing in interrupt context.
 *
 * @details
 * Checks the current processor execution context to determine whether
 * execution is taking place inside an interrupt or exception handler.
 *
 * This function can be used by the kernel to distinguish between task
 * context and interrupt context when validating kernel API operations.
 *
 * @return
 * true if executing in interrupt context.
 * false if executing in task context.
 */
bool nxt_port_is_in_isr(void);

/**
 * @brief Identify an external IRQ eligible for direct kernel service.
 *
 * @return True in an external IRQ under the trusted-driver PRIMASK policy.
 */
bool nxt_port_is_kernel_callable_isr(void);

/* ============================================================================
 * Memory Access Validation
 * ========================================================================== */

/**
 * @brief Validate access to a memory region.
 *
 * @details
 * Determines whether the specified memory region can be accessed with
 * the requested permission.
 *
 * The implementation may use the target memory map, memory protection
 * facilities, or platform-defined access policies.
 *
 * The complete requested region must be validated. Checking only the
 * starting address is insufficient.
 *
 * @param[in] address      Starting address of the memory region.
 * @param[in] size         Size of the requested region in bytes.
 * @param[in] write_access true to validate write access, false to validate
 *                         read access.
 *
 * @return
 * true if the complete region is accessible with the requested permission.
 * false if the region is invalid or access is not permitted.
 *
 * @note
 * A zero-length region and a NULL address must follow the memory-validation
 * policy defined by the kernel.
 */
bool nxt_port_memory_is_valid(
    const void *address,
    uint32_t size,
    bool write_access
);

/**
 * @brief Validate that a complete instruction range lies in executable flash.
 *
 * @param[in] address Start of the instruction range, with any Thumb bit cleared.
 * @param[in] size Range size in bytes.
 * @return true if the range is inside the configured flash region.
 */
bool nxt_port_code_is_valid(
    const void *address,
    uint32_t size
);

/* ============================================================================
 * System Call Interface
 * ========================================================================== */

/**
 * @brief Invoke the architecture-specific system call mechanism.
 *
 * @param[in] svc_number SVC exception number.
 * @param[in] request    Optional syscall request pointer.
 *
 * @note
 * The request pointer is required for normal system calls and may be
 * NULL for special operations such as kernel bootstrap.
 */
void nxt_port_syscall(uint32_t svc_number, void *request);


/* ============================================================================
 * Critical Sections
 * ========================================================================== */

/**
 * @brief Read the current mask for configurable-priority interrupts.
 * @return Zero when interrupts are enabled; nonzero when they are masked.
 */
uint32_t nxt_port_get_interrupt_mask(void);

/**
 * @brief Enter a kernel critical section.
 *
 * @details
 * Prevents the relevant interrupt-driven execution from modifying
 * protected kernel data while the caller performs a critical operation.
 *
 * The previous interrupt state is captured and returned so that it can
 * be restored when leaving the critical section.
 *
 * Supports properly nested critical sections when each entry is matched
 * with its corresponding exit.
 *
 * @return
 * Opaque interrupt-state value representing the state before entry.
 *
 * @note
 * The returned value must be preserved and passed unchanged to the
 * corresponding nxt_port_exit_critical() call.
 */
uint32_t nxt_port_enter_critical(void);

/**
 * @brief Exit a kernel critical section.
 *
 * @details
 * Restores the interrupt state captured when entering the corresponding
 * critical section.
 *
 * @param[in] state Opaque state returned by nxt_port_enter_critical().
 *
 * @warning
 * The supplied state must belong to the matching critical-section entry.
 * Critical sections must be exited in reverse order of entry.
 */
void nxt_port_exit_critical(uint32_t state);


/* ============================================================================
 * Timestamp
 * ========================================================================== */

/**
 * @brief Read the processor timestamp counter.
 *
 * @details
 * Returns the current value of the timestamp source provided by the port.
 *
 * The timestamp source may be a processor cycle counter or another
 * hardware counter selected by the implementation.
 *
 * The counter may wrap around. Callers must account for counter width
 * and wraparound when calculating elapsed time.
 *
 * @return Current timestamp counter value.
 *
 * @note
 * Returns zero when timestamp support is disabled or unavailable.
 */
uint32_t nxt_port_get_timestamp(void);

/* ============================================================================
 * Processor Information
 * ========================================================================== */

/**
 * @brief Get the identifier of the executing processor.
 *
 * @details
 * Returns the identifier assigned to the processor currently executing
 * the calling code.
 *
 * Single-core implementations may always return zero.
 *
 * @return Processor identifier.
 */
uint32_t nxt_port_get_cpu_id(void);


/* ============================================================================
 * Synchronization Barriers
 * ========================================================================== */

/**
 * @brief Execute a data synchronization barrier.
 *
 * @details
 * Ensures that explicit memory accesses preceding the barrier have
 * completed before subsequent instructions are allowed to proceed,
 * according to the processor architecture's memory-ordering rules.
 */
void nxt_port_dsb(void);

/**
 * @brief Execute an instruction synchronization barrier.
 *
 * @details
 * Ensures that subsequent instruction execution observes relevant
 * changes to processor state and instruction execution context.
 */
void nxt_port_isb(void);


/* ============================================================================
 * Low-Power Support
 * ========================================================================== */

/**
 * @brief Enter a processor low-power wait state.
 *
 * @details
 * Requests the processor to enter an appropriate low-power waiting state
 * until an event or interrupt allows execution to continue.
 *
 * This operation does not modify scheduler state or perform task
 * scheduling.
 *
 * @note
 * The exact wake-up conditions depend on the processor architecture
 * and platform configuration.
 */
void nxt_port_wfi(void);


/**
 * @brief Initialize the initial stack context for a task.
 *
 * @details
 * Constructs the initial software-saved context and simulated hardware
 * exception frame required to start a task on the target processor.
 *
 * The returned stack pointer is stored in the task control block and is
 * compatible with the architecture-specific context restoration routine.
 *
 * @param[in] stack_base Base address of the task stack.
 * @param[in] stack_words Stack capacity in 32-bit words.
 * @param[in] entry Task entry function.
 * @param[in] arg Argument passed to the task entry function.
 * @param[in] task_exit Task termination handler used if the entry function
 *                      returns.
 *
 * @return Initial stack pointer on success; NULL if the parameters are
 *         invalid or the stack is too small.
 *
 * @note The stack memory must remain valid for the lifetime of the task.
 * @note The stack grows towards lower memory addresses.
 */
uint32_t *nxt_port_stack_init(
    uint32_t *stack_base,
    uint32_t stack_words,
    nxt_port_task_entry_t entry,
    void *arg,
    nxt_port_task_exit_t task_exit
);

#ifdef __cplusplus
}
#endif

#endif /* NXT_PORT_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
