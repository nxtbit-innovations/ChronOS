/******************************************************************************
 * @file    nxt_panic.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Kernel panic diagnostics and Cortex-M fault-entry interface.
 *
 * @details
 * Defines panic reasons, the retained diagnostic record, assertion and panic
 * convenience macros, the weak user notification hook, and the C entry point
 * used by the Cortex-M HardFault assembly wrapper.
 *
 * Panic entry disables maskable interrupts, captures the information available
 * to the selected path, optionally emits diagnostics, and then remains in an
 * infinite halt loop. Panic records contain borrowed file and message pointers;
 * the pointed-to storage must therefore remain valid for post-mortem use.
 *
 * @note
 * The current architecture port routes HardFault through this component.
 * MemManage, BusFault, and UsageFault reason values are available for callers,
 * but dedicated exception wrappers are not provided here.
 *
 * @warning
 * Panic APIs do not return. They disable interrupts and permanently stop normal
 * task scheduling on the executing processor.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PANIC_H
#define NXT_PANIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/** @brief Enable attempted stack-word inspection on exception panic entry. */
#ifndef NXT_PANIC_ENABLE_STACK_DUMP
#define NXT_PANIC_ENABLE_STACK_DUMP 1
#endif

/** @brief Number of stack words reserved in each panic information record. */
#ifndef NXT_PANIC_STACK_DUMP_SIZE
#define NXT_PANIC_STACK_DUMP_SIZE   10
#endif

/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/** @brief Non-recoverable condition recorded by the panic subsystem. */
typedef enum
{
    NXT_PANIC_UNKNOWN = 0,       /**< Unclassified panic condition. */
    NXT_PANIC_OS_INIT,           /**< Kernel initialization failure. */
    NXT_PANIC_NULL_POINTER,      /**< Unexpected null-pointer condition. */
    NXT_PANIC_STACK_OVERFLOW,    /**< Task stack-overflow detection. */
    NXT_PANIC_HEAP_CORRUPTION,   /**< Heap-integrity failure. */
    NXT_PANIC_INVALID_STATE,     /**< Invalid kernel or object state. */
    NXT_PANIC_INVALID_PRIORITY,  /**< Invalid task priority. */
    NXT_PANIC_LIST_CORRUPTION,   /**< Intrusive-list integrity failure. */
    NXT_PANIC_SCHEDULER_ERROR,   /**< Scheduler failure. */
    NXT_PANIC_CONTEXT_SWITCH,    /**< Context-switch failure. */
    NXT_PANIC_ASSERT,            /**< Failed NXT_ASSERT() expression. */
    NXT_PANIC_HARDFAULT,         /**< Cortex-M HardFault exception. */
    NXT_PANIC_MEMFAULT,          /**< Cortex-M memory-management fault. */
    NXT_PANIC_BUSFAULT,          /**< Cortex-M bus fault. */
    NXT_PANIC_USAGEFAULT,        /**< Cortex-M usage fault. */
    NXT_PANIC_USER               /**< Application-selected panic reason. */
} nxt_panic_reason_t;

/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Cortex-M processor state captured during exception panic entry.
 *
 * @details r0-r3, r12, lr, pc, and xpsr come from the hardware exception
 * frame. MSP, PSP, and the special mask/control registers are sampled by the
 * C fault handler. @p sp identifies the exception frame selected by EXC_RETURN.
 */
typedef struct
{
    uint32_t r0;        /**< Stacked general-purpose register R0. */
    uint32_t r1;        /**< Stacked general-purpose register R1. */
    uint32_t r2;        /**< Stacked general-purpose register R2. */
    uint32_t r3;        /**< Stacked general-purpose register R3. */
    uint32_t r12;       /**< Stacked general-purpose register R12. */

    uint32_t lr;        /**< Stacked link register. */
    uint32_t pc;        /**< Stacked program counter at the fault. */
    uint32_t sp;        /**< Address of the basic exception stack frame. */
    uint32_t xpsr;      /**< Stacked program status register. */

    uint32_t msp;       /**< Main stack pointer sampled in the handler. */
    uint32_t psp;       /**< Process stack pointer sampled in the handler. */

    uint32_t control;   /**< CONTROL register sampled in the handler. */
    uint32_t primask;   /**< PRIMASK register sampled after IRQ masking. */
    uint32_t basepri;   /**< BASEPRI register sampled in the handler. */
    uint32_t faultmask; /**< FAULTMASK register sampled in the handler. */
} nxt_cpu_context_t;

/** @brief Snapshot of Cortex-M system fault status registers. */
typedef struct
{
    uint32_t cfsr;  /**< Configurable Fault Status Register value. */
    uint32_t hfsr;  /**< HardFault Status Register value. */
    uint32_t mmfar; /**< Memory Manage Fault Address Register value. */
    uint32_t bfar;  /**< Bus Fault Address Register value. */
    uint32_t shcsr; /**< System Handler Control and State Register value. */
} nxt_fault_regs_t;

/**
 * @brief Retained diagnostic information for the most recent panic entry.
 *
 * @note Fields unavailable to a panic path remain at their previous or
 * zero-initialized values. The ordinary kernel-panic path fills source, tick,
 * task, and fault data; the exception path fills reason, task, CPU, and fault
 * data.
 */
typedef struct
{
    nxt_panic_reason_t reason; /**< Recorded panic classification. */

    const char *file;    /**< Borrowed source-file string, when supplied. */
    uint32_t line;       /**< Source line, or zero when unavailable. */
    const char *message; /**< Borrowed diagnostic string, when supplied. */

    uint32_t tick; /**< Kernel tick captured by ordinary panic entry. */

    void *task; /**< Current task pointer, or NULL before a task is current. */

    nxt_cpu_context_t cpu; /**< Exception CPU context, when supplied. */

    nxt_fault_regs_t fault; /**< Cortex-M fault-register snapshot. */

#if NXT_PANIC_ENABLE_STACK_DUMP
    uint32_t stack[NXT_PANIC_STACK_DUMP_SIZE]; /**< Reserved stack snapshot. */
    uint32_t stack_size; /**< Number of valid words in @p stack. */
#endif

} nxt_panic_info_t;

/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Records a software-detected kernel panic and halts execution.
 *
 * @param[in] reason  Panic classification to record.
 * @param[in] file    Persistent source-file string, or NULL.
 * @param[in] line    Source line associated with the panic.
 * @param[in] message Persistent diagnostic string, or NULL.
 *
 * @details Disables maskable interrupts, records the kernel tick and current
 * task, captures fault registers, optionally emits a debug event, invokes
 * nxt_panic_user_hook(), and then spins forever.
 *
 * @warning This function never returns. The current software-panic path does
 * not set its recursion guard, so recursive entry from the user hook is not
 * suppressed by that guard.
 */
void nxt_kernel_panic(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t    line,
    const char *message);

/**
 * @brief Returns the retained panic record.
 *
 * @return Pointer to the module-owned panic information record.
 *
 * @note The record is initialized to zero before any panic and is updated
 * without synchronization during panic entry. Callers must not modify it.
 */
const nxt_panic_info_t *nxt_panic_get_info(void);

/**
 * @brief Records an exception-derived panic and halts execution.
 *
 * @param[in] reason Exception classification to record.
 * @param[in] ctx    Captured CPU context, or NULL when unavailable.
 *
 * @details Disables maskable interrupts, rejects recursive exception panic
 * entry, records the current task and fault registers, emits a trace event and
 * optional debug event, and then repeatedly executes a breakpoint instruction.
 *
 * @warning This function never returns. When @p ctx is non-NULL it must point
 * to readable context storage for the duration of the call.
 */
void nxt_panic_from_exception(nxt_panic_reason_t reason,
                              nxt_cpu_context_t *ctx);

/* Repeated declaration retained for source compatibility. */
const nxt_panic_info_t *nxt_panic_get_info(void);

__attribute__((weak))
/**
 * @brief Receives the completed software-panic record before the final halt.
 *
 * @param[in] info Pointer to the module-owned panic record.
 *
 * @details Applications may provide a strong definition to replace the weak
 * no-op implementation. The hook is called only by nxt_kernel_panic(); the
 * exception panic path does not invoke it.
 *
 * @warning Interrupts are disabled. The hook must not block, return through an
 * RTOS wait, attempt recovery, or recursively enter the software panic path.
 */
void nxt_panic_user_hook(const nxt_panic_info_t *info);

/**
 * @brief Converts a Cortex-M HardFault stack frame into a panic record.
 *
 * @param[in] stack_frame Pointer to the eight-word basic exception frame
 *                        selected by the assembly HardFault wrapper.
 *
 * @details Captures the stacked core registers and current special registers,
 * records @p stack_frame as the fault stack pointer, and enters
 * nxt_panic_from_exception() with NXT_PANIC_HARDFAULT.
 *
 * @warning This exception-context function never returns. @p stack_frame must
 * be non-NULL and reference a readable basic Cortex-M exception frame.
 */
void nxt_panic_hardfault_handler_c(uint32_t *stack_frame);

/*==============================================================================
 *                          ASSERTION MACROS
 *============================================================================*/

/**
 * @brief Halts with NXT_PANIC_ASSERT when an expression evaluates false.
 * @param[in] expr Expression evaluated exactly once.
 * @warning A failed assertion does not return and disables interrupts.
 */
#define NXT_ASSERT(expr)                         \
    do                                           \
    {                                            \
        if (!(expr))                             \
        {                                        \
            nxt_kernel_panic(                    \
                NXT_PANIC_ASSERT,                \
                __FILE__,                        \
                __LINE__,                        \
                #expr);                          \
        }                                        \
    } while (0)

/**
 * @brief Halts with a caller-selected panic reason and message.
 * @param[in] reason  Value from nxt_panic_reason_t.
 * @param[in] message Persistent diagnostic string, or NULL.
 * @warning The arguments are evaluated once and a call never returns.
 */
#define NXT_KERNEL_PANIC(reason, message)        \
    do                                           \
    {                                            \
        nxt_kernel_panic(                        \
            reason,                              \
            __FILE__,                            \
            __LINE__,                            \
            message);                            \
    } while(0)      

#ifdef __cplusplus
}
#endif

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
