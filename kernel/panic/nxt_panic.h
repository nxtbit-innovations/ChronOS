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
#include "nxt_api_section.h"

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

/**
 * @brief Non-recoverable condition recorded by the panic subsystem.
 *
 * @note
 * Architecture-specific exception conditions may be mapped to the
 * corresponding panic reason by the architecture port.
 */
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

    NXT_PANIC_HARDFAULT,         /**< HardFault or equivalent processor fault. */
    NXT_PANIC_MEMFAULT,          /**< Memory-management fault. */
    NXT_PANIC_BUSFAULT,          /**< Bus fault. */
    NXT_PANIC_USAGEFAULT,        /**< Invalid processor operation or usage fault. */

    NXT_PANIC_USER,              /**< Application-selected panic reason. */
    NXT_PANIC_INVALID_SVC        /**< Unsupported system-call operation number. */

} nxt_panic_reason_t;


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Retained diagnostic information for the most recent panic entry.
 *
 * @details
 * Contains architecture-independent kernel panic information and an
 * opaque reference to the processor-specific diagnostic record.
 *
 * The architecture port owns the diagnostic record and determines its
 * internal representation.
 *
 * @note
 * Fields unavailable to a particular panic path remain zero or NULL.
 *
 * @note
 * The diagnostic pointer is borrowed. Its storage must remain valid
 * throughout post-mortem inspection.
 */
typedef struct
{
    nxt_panic_reason_t reason; /**< Recorded panic classification. */

    const char *file;          /**< Borrowed source-file string, when supplied. */
    uint32_t line;             /**< Source line, or zero when unavailable. */
    const char *message;       /**< Borrowed diagnostic string, when supplied. */

    uint32_t tick;             /**< Kernel tick captured during panic entry. */

    void *task;                /**< Current task, or NULL when unavailable. */

    /**
     * @brief Architecture-specific diagnostic record.
     *
     * @details
     * Points to a port-owned diagnostic structure. Its layout must only
     * be interpreted using the matching architecture-port definitions.
     */
    const void *port_diagnostics;

    /**
     * @brief Size of the architecture-specific diagnostic record in bytes.
     */
    uint32_t port_diagnostics_size;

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
 * @details
 * Disables maskable interrupts, records the kernel tick and current task,
 * captures available processor diagnostics through the architecture port,
 * optionally emits a debug event, invokes nxt_panic_user_hook(), and
 * permanently halts execution.
 *
 * @warning
 * This function never returns.
 */
NXT_NORETURN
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
 * @note
 * The record is initialized before panic entry and updated without
 * synchronization during panic handling. Callers must not modify it.
 */
const nxt_panic_info_t *nxt_panic_get_info(void);


/**
 * @brief Records an exception-derived panic and halts execution.
 *
 * @param[in] reason            Panic classification associated with the exception.
 * @param[in] exception_context Opaque architecture-specific exception context.
 *
 * @details
 * Records generic kernel diagnostic information and delegates processor-
 * specific exception capture to the selected architecture port.
 *
 * The exception context is interpreted exclusively by the architecture port.
 * Pass NULL when no exception context is available.
 *
 * @warning
 * This function never returns.
 */
NXT_NORETURN
void nxt_panic_from_exception(
    nxt_panic_reason_t reason,
    const void *exception_context);

/**
 * @brief Receives the completed panic record before the final halt.
 *
 * @param[in] info Pointer to the module-owned panic record.
 *
 * @details
 * Applications may provide a strong definition to replace the weak
 * no-op implementation.
 *
 * @warning
 * Interrupts are disabled. The hook must not block, attempt recovery,
 * wait on RTOS objects, or recursively enter the panic subsystem.
 */
__attribute__((weak))
void nxt_panic_user_hook(const nxt_panic_info_t *info);


/*==============================================================================
 *                          ASSERTION MACROS
 *============================================================================*/

/**
 * @brief Halts with NXT_PANIC_ASSERT when an expression evaluates false.
 *
 * @param[in] expr Expression evaluated exactly once.
 *
 * @warning
 * A failed assertion does not return and disables maskable interrupts.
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
 *
 * @param[in] reason  Value from nxt_panic_reason_t.
 * @param[in] message Persistent diagnostic string, or NULL.
 *
 * @warning
 * The arguments are evaluated once and the call never returns.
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

#endif /* NXT_PANIC_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
