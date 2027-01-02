/******************************************************************************
 * @file    nxt_port.c
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   Cortex-M4 processor port implementation.
 *
 * @details
 * Implements the processor-dependent services required by the NxtCore-SRT
 * kernel using the ARM CMSIS Cortex-M4 core interface.
 *
 * This module provides processor-level functionality including interrupt
 * management, exception priority configuration, critical sections,
 * context-switch triggering, and processor synchronization operations.
 *
 * Device-specific clock configuration, peripheral initialization, and
 * memory-map configuration are responsibilities of the platform layer.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_port.h"
#include "nxt_port_arch.h"
#include "chronos_config.h"
#include "nxt_tcb.h"
#include "nxt_panic.h"

// #include "core_cm4.h"
#include "stm32f401xe.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Check PSP bounds before PendSV saves software context.
 *
 * @param[in] task Outgoing task whose stack contains the hardware frame.
 * @param[in] psp Address of the stacked hardware frame.
 * @param[in] exc_return Exception return token describing the frame.
 *
 * @note Returns when the frame and software save fit in task storage.
 *
 * @note Runs on MSP before the first software write to the task stack.
 */
void nxt_port_check_context_save(
    const nxt_tcb_t *task,
    uintptr_t psp,
    uint32_t exc_return
)
{
    uintptr_t base   = (uintptr_t)task->stack_base;
    bool basic_frame = (exc_return & (1U << 4)) != 0U;

    uint32_t hardware_words = NXT_PORT_HW_FRAME_WORDS + (basic_frame ? 0U : 18U);
    uint32_t software_words = NXT_PORT_SW_FRAME_WORDS + 1U +
        (basic_frame ? 0U : 16U);

    if (base != 0U && (psp % sizeof(uint32_t)) == 0U &&
        task->stack_size <= (UINTPTR_MAX - base) / sizeof(uint32_t)) {
        uintptr_t end = base + task->stack_size * sizeof(uint32_t);
        if (psp >= base && psp <= end &&
            psp - base >= (software_words + 1U) * sizeof(uint32_t) &&
            end - psp >= hardware_words * sizeof(uint32_t)) {
            return;
        }
    }

    NXT_KERNEL_PANIC(NXT_PANIC_STACK_OVERFLOW,
        "PendSV software context does not fit task stack");
}

/* ============================================================================
 * Configuration
 * ========================================================================== */

/**
 * @brief Cortex-M4 FPU automatic state preservation enable bit.
 */
#define NXT_PORT_FPCCR_ASPEN       (1UL << 31U)

/**
 * @brief Cortex-M4 FPU lazy state preservation enable bit.
 */
#define NXT_PORT_FPCCR_LSPEN       (1UL << 30U)

/**
 * @brief DWT cycle counter enable bit.
 */
#define NXT_PORT_DWT_CYCCNTENA     (1UL << 0U)

/**
 * @brief DWT trace enable bit.
 */
#define NXT_PORT_DEMCR_TRCENA      (1UL << 24U)

/* ============================================================================
 * Private Functions
 * ========================================================================== */

#if (NXT_PORT_FPU_CONTEXT_SUPPORT == 1U)

/**
 * @brief Initialize the Cortex-M4 floating-point unit.
 *
 * @details
 * Enables full access to the FPU and configures automatic and lazy
 * floating-point context preservation.
 *
 * The context-switch implementation must preserve S16-S31 in software.
 * The hardware exception mechanism handles the remaining floating-point
 * exception frame.
 */
static void nxt_port_fpu_init(void)
{
#if (NXT_PORT_ARCH_FPU_PRESENT == 1U)

    /* Enable full access to the floating-point coprocessor. */
    SCB->CPACR |= (0xFUL << 20U);

    __DSB();
    __ISB();

    /* Enable automatic and lazy floating-point state preservation. */
    FPU->FPCCR |=
        NXT_PORT_FPCCR_ASPEN |
        NXT_PORT_FPCCR_LSPEN;

    __DSB();
    __ISB();

#else
#error "FPU context support enabled without hardware FPU."
#endif

}

#endif

/**
 * @brief Initialize the Cortex-M4 DWT cycle counter.
 *
 * @details
 * Enables CoreSight trace access and starts the 32-bit DWT cycle counter.
 *
 * The counter is shared by CPU statistics and trace timestamp consumers.
 */
static void nxt_port_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    __DSB();
    __ISB();
}

/* ============================================================================
 * Port Initialization
 * ========================================================================== */

/**
 * @brief Initialize the Cortex-M4 processor port.
 *
 * @details
 * Configures exception priorities and initializes optional processor
 * features required by the kernel.
 *
 * SVC receives the highest configurable priority, while PendSV and SysTick
 * receive the lowest configurable priority.
 *
 * Clock configuration and SysTick reload configuration are platform
 * responsibilities.
 */
void nxt_port_init(void)
{
    /* Use all implemented priority bits for preemption priority. */
    NVIC_SetPriorityGrouping(0U);

    /* Configure system exception priorities. */
    NVIC_SetPriority(SVCall_IRQn,  0U);
    NVIC_SetPriority(PendSV_IRQn,  (1UL << __NVIC_PRIO_BITS) - 1UL);
    NVIC_SetPriority(SysTick_IRQn, (1UL << __NVIC_PRIO_BITS) - 1UL);

    nxt_port_dwt_init();
    
#if (NXT_PORT_FPU_CONTEXT_SUPPORT == 1U)

    nxt_port_fpu_init();

#endif

}

/* ============================================================================
 * Context Switching
 * ========================================================================== */

/**
 * @brief Request a PendSV context switch.
 *
 * @details
 * Sets the PendSV pending bit. The processor executes PendSV when no
 * higher-priority exception is active.
 */
void nxt_trigger_context_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;

    __DSB();
    __ISB();
}

/* ============================================================================
 * Interrupt Control
 * ========================================================================== */

/**
 * @brief Disable maskable interrupts.
 *
 * @details
 * Sets PRIMASK, preventing activation of configurable-priority exceptions.
 */
void nxt_port_disable_interrupts(void)
{
    __disable_irq();
}

/**
 * @brief Enable maskable interrupts.
 *
 * @details
 * Clears PRIMASK.
 *
 * @warning
 * This function unconditionally enables interrupts. Use the critical-section
 * API when the previous interrupt state must be preserved.
 */
void nxt_port_enable_interrupts(void)
{
    __enable_irq();
}

/**
 * @brief Identify an external IRQ eligible for direct kernel service.
 *
 * @return True in an external IRQ under the trusted-driver PRIMASK policy.
 */
bool nxt_port_is_kernel_callable_isr(void)
{
    return __get_IPSR() >= 16U;
}

/**
 * @brief Determine whether execution is inside an interrupt handler.
 *
 * @return true if executing in Handler mode; otherwise false.
 */
bool nxt_port_is_in_isr(void)
{
    return (__get_IPSR() != 0U);
}

/* ============================================================================
 * Critical Sections
 * ========================================================================== */

/**
 * @brief Read PRIMASK without changing the caller's interrupt state.
 * @return Current PRIMASK value.
 */
uint32_t nxt_port_get_interrupt_mask(void)
{
    return __get_PRIMASK();
}

/**
 * @brief Enter a critical section.
 *
 * @details
 * Saves the current PRIMASK state and disables maskable interrupts.
 *
 * Nested critical sections are supported when entered and exited in
 * last-in-first-out order.
 *
 * @return Previous PRIMASK state.
 */
uint32_t nxt_port_enter_critical(void)
{
    uint32_t state;

    state = __get_PRIMASK();

    __disable_irq();

#if CONFIG_NXT_BENCH_KERNEL_PROBES
    if (state == 0U) {
        GPIOB->BSRR = 1UL << 13U;
    }
#endif

    __DMB();

    return state;
}

/*
 * Exit a critical section.
 *
 *
 * Restores the interrupt mask state captured by
 * nxt_port_enter_critical().
 *
 * state: Previous PRIMASK state.
 */
void nxt_port_exit_critical(uint32_t state)
{
    __DMB();

// remove this in the future
#if CONFIG_NXT_BENCH_KERNEL_PROBES
    if (state == 0U) {
        GPIOB->BSRR = 1UL << 29U;
    }
#endif
    __set_PRIMASK(state);
}

/* ============================================================================
 * Memory Validation
 * ========================================================================== */

/*
 * Validate access to a memory region.
 *
 *
 * Performs an overflow-safe range check against the configured SRAM range and,
 * for read-only access, the configured flash range.
 *
 * This check does not validate per-task MPU permissions or ownership.
 *
 * address: Starting address of the memory region.
 * size: Requested region size in bytes.
 * write_access: Indicates whether write access is requested.
 *
 * Returns: true if the complete region is in an allowed memory range;
 *         otherwise false. An unset platform memory map fails closed.
 */
bool nxt_port_memory_is_valid(
    const void *address,
    uint32_t size,
    bool write_access)
{
#if defined(NXT_PORT_MEMORY_START) && defined(NXT_PORT_MEMORY_END)

    uintptr_t start;
    uintptr_t end;
    uintptr_t memory_start;
    uintptr_t memory_end;

    if ((address == NULL) || (size == 0U))
    {
        return false;
    }

    start = (uintptr_t)address;

    if (size > (UINTPTR_MAX - start))
    {
        return false;
    }

    end = start + size;

    memory_start = (uintptr_t)NXT_PORT_MEMORY_START;
    memory_end = (uintptr_t)NXT_PORT_MEMORY_END;

    if (memory_start >= memory_end)
    {
        return false;
    }

    if ((start >= memory_start) && (end <= memory_end))
    {
        return true;
    }

#if defined(NXT_PORT_FLASH_START) && defined(NXT_PORT_FLASH_END)
    if (!write_access)
    {
        uintptr_t flash_start = (uintptr_t)NXT_PORT_FLASH_START;
        uintptr_t flash_end = (uintptr_t)NXT_PORT_FLASH_END;

        if ((flash_start < flash_end) &&
            (start >= flash_start) &&
            (end <= flash_end))
        {
            return true;
        }
    }
#endif

    return false;

#else

    (void)address;
    (void)size;
    (void)write_access;

    /* Fail closed when the platform has not supplied a memory map. */
    return false;

#endif
}

bool nxt_port_code_is_valid(const void *address, uint32_t size)
{
#if defined(NXT_PORT_FLASH_START) && defined(NXT_PORT_FLASH_END)
    uintptr_t start;
    uintptr_t end;
    uintptr_t flash_start = (uintptr_t)NXT_PORT_FLASH_START;
    uintptr_t flash_end = (uintptr_t)NXT_PORT_FLASH_END;

    if (address == NULL || size == 0U ||
        size > UINTPTR_MAX - (uintptr_t)address ||
        flash_start >= flash_end) {
        return false;
    }

    start = (uintptr_t)address;
    end = start + size;

    return start >= flash_start && end <= flash_end;
#else
    (void)address;
    (void)size;
    return false;
#endif
}

/* ============================================================================
 * Timestamp
 * ========================================================================== */

/**
 * @brief Get the current processor cycle counter.
 *
 * @details
 * Returns the DWT cycle counter when timestamp support is enabled.
 *
 * @return Current DWT cycle count, or zero when unavailable.
 */
uint32_t nxt_port_get_timestamp(void)
{
#if defined(CONFIG_NXT_TRACE_ENABLE) && \
    defined(CONFIG_NXT_TRACE_TIMESTAMP_DWT)

#if (CONFIG_NXT_TRACE_ENABLE == 1U) && \
    (CONFIG_NXT_TRACE_TIMESTAMP_DWT == 1U)

    return DWT->CYCCNT;

#else

    return 0U;

#endif

#else

    return 0U;

#endif
}

/* ============================================================================
 * Processor Information
 * ========================================================================== */

/**
 * @brief Get the processor identifier.
 *
 * @details
 * Returns zero for a single-core processor.
 *
 * @return Processor identifier.
 */
uint32_t nxt_port_get_cpu_id(void)
{
    return 0U;
}

/* ============================================================================
 * Memory Barriers
 * ========================================================================== */

/**
 * @brief Execute a data synchronization barrier.
 *
 * @details
 * Ensures that prior explicit memory accesses have completed before
 * subsequent instructions execute.
 */
void nxt_port_dsb(void)
{
    __DSB();
}

/**
 * @brief Execute an instruction synchronization barrier.
 *
 * @details
 * Flushes the processor instruction pipeline and ensures subsequent
 * instructions observe relevant system configuration changes.
 */
void nxt_port_isb(void)
{
    __ISB();
}

/* ============================================================================
 * Low-Power Support
 * ========================================================================== */

/**
 * @brief Enter processor wait-for-interrupt state.
 *
 * @details
 * Executes the Cortex-M WFI instruction.
 */
void nxt_port_wfi(void)
{
    __WFI();
}

/* ============================================================================
 * Task Stack Initialization
 * ========================================================================== */

/*
 * Initialize the initial stack context for a task.
 *
 *
 * Constructs the initial software-saved context and simulated hardware
 * exception frame required to start a task on the target processor.
 *
 * The returned stack pointer is stored in the task control block and is
 * compatible with the architecture-specific context restoration routine.
 *
 * Initial stack layout (Cortex-M4):
 *
 * Offset   Register    Description
 * ------   --------    --------------------------------
 *  0x00    R4          Software-saved register
 *  0x04    R5          Software-saved register
 *  0x08    R6          Software-saved register
 *  0x0C    R7          Software-saved register
 *  0x10    R8          Software-saved register
 *  0x14    R9          Software-saved register
 *  0x18    R10         Software-saved register
 *  0x1C    R11         Software-saved register
 *  0x20    EXC_RETURN  Thread mode, PSP, basic frame
 *  0x24    R0          Task argument
 *  0x28    R1          Initial value: 0
 *  0x2C    R2          Initial value: 0
 *  0x30    R3          Initial value: 0
 *  0x34    R12         Initial value: 0
 *  0x38    LR          Task exit handler
 *  0x3C    PC          Task entry function
 *  0x40    xPSR        Initial Thumb state
 *
 * Total initial context: 17 words (68 bytes).
 *
 * Returns: Initial stack pointer on success; NULL if the parameters are
 *         invalid or the stack is too small.
 *
 * Note: The stack memory must remain valid for the lifetime of the task.
 * Note: The stack grows towards lower memory addresses.
 * Note: The hardware exception frame must be 8-byte aligned.
 */
uint32_t *nxt_port_stack_init(
    uint32_t *stack_base,
    uint32_t stack_words,
    nxt_port_task_entry_t entry,
    void *arg,
    nxt_port_task_exit_t task_exit
)
{
    uintptr_t stack_start;
    uintptr_t stack_end;
    uintptr_t aligned_top;
    uint32_t *sp;

    /* Validate the supplied task stack and entry functions. */
    if ((stack_base == NULL) ||
        (stack_words == 0U) ||
        (entry == NULL) ||
        (task_exit == NULL))
    {
        return NULL;
    }

    /* Calculate the exclusive upper boundary of the task stack. */
    stack_start = (uintptr_t)stack_base;

    if ((uintptr_t)stack_words >
        ((UINTPTR_MAX - stack_start) / sizeof(uint32_t)))
    {
        return NULL;
    }

    stack_end = stack_start +
                ((uintptr_t)stack_words * sizeof(uint32_t));

    /* Align the initial stack top to the ARM EABI requirement. */
    aligned_top = stack_end & ~(uintptr_t)0x7U;

    /*
     * Validate the available space for the initial context.
     *
     * Required context:
     * - Eight software-saved registers.
     * - One EXC_RETURN value.
     * - Eight hardware-stacked registers.
     *
     * Context: 17 words (68 bytes), plus one bottom guard word.
     */
    if ((aligned_top < stack_start) ||
        ((aligned_top - stack_start) <
         ((NXT_PORT_INITIAL_CONTEXT_WORDS + 1U) * sizeof(uint32_t))))
    {
        return NULL;
    }

    sp = (uint32_t *)aligned_top;

    /* ------------------------------------------------------------------------
     * Construct the hardware exception frame.
     * ---------------------------------------------------------------------- */

    *(--sp) = NXT_PORT_INITIAL_XPSR;
    *(--sp) = (uint32_t)(uintptr_t)entry;
    *(--sp) = (uint32_t)(uintptr_t)task_exit;
    *(--sp) = 0U;                       /* R12 */
    *(--sp) = 0U;                       /* R3 */
    *(--sp) = 0U;                       /* R2 */
    *(--sp) = 0U;                       /* R1 */
    *(--sp) = (uint32_t)(uintptr_t)arg; /* R0 */

    /* ------------------------------------------------------------------------
     * Construct the software-saved context.
     * ---------------------------------------------------------------------- */

    /* Initialize the initial exception return value. */
    *(--sp) = NXT_PORT_EXC_RETURN_THREAD_PSP;

    /* Initialize R4-R11 to a known initial value. */
    for (uint32_t i = 0U; i < 8U; i++)
    {
        *(--sp) = 0U;
    }

    return sp;
}
