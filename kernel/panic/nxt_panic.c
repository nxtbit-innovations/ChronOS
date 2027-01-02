/******************************************************************************
 * @file    nxt_panic.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Kernel panic capture and Cortex-M HardFault processing.
 *
 * @details
 * Implements terminal software and exception panic paths.
 *
 * The module maintains one static panic information record containing
 * architecture-independent kernel diagnostic information and an opaque
 * reference to the architecture-specific diagnostic record.
 *
 * Processor-specific diagnostic capture is delegated to the selected
 * architecture port through the generic port panic interface.
 *
 * @note
 * The retained panic record uses ordinary static storage. It is not placed
 * in a reset-persistent or no-initialize memory section.
 *
 * @note
 * Architecture-specific diagnostic storage must remain valid for post-mortem
 * inspection after panic entry.
 *
 * @warning
 * Panic entry disables maskable interrupts and permanently stops normal
 * kernel execution. Panic functions never return.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include <stdbool.h>
#include <stdint.h>

#include "nxt_panic.h"
#include "nxt_port_panic.h"
#include "nxt_kernel.h"
#include "nxt_scheduler.h"

#include "nxt_port.h"
#include "nxt_port_panic.h"

#include "nxt_trace_internal.h"


/*==============================================================================
 *                         MODULE-PRIVATE DATA
 *============================================================================*/

/**
 * @brief Module-owned diagnostic record for the most recent panic entry.
 *
 * @note
 * The record is retained in static memory and is available through
 * nxt_panic_get_info().
 */
static volatile nxt_panic_info_t g_panic;


/**
 * @brief Prevents recursive panic processing.
 *
 * @details
 * Set immediately after interrupts are disabled and before any diagnostic
 * capture or callback is performed.
 *
 * @note
 * Once panic handling begins, this flag is never cleared.
 */
static volatile bool g_panic_active = false;


/*==============================================================================
 *                         INTERNAL HELPERS
 *============================================================================*/

/**
 * @brief Initializes the generic panic record.
 *
 * @param[in] reason  Panic classification.
 * @param[in] file    Source-file string, or NULL.
 * @param[in] line    Source line, or zero.
 * @param[in] message Diagnostic message, or NULL.
 *
 * @details
 * Records generic panic information and clears the architecture-specific
 * diagnostic reference before capturing new processor diagnostics.
 *
 * @note
 * Must only be called after recursive panic entry has been rejected.
 */
static void nxt_panic_initialize_record(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t    line,
    const char *message)
{
    g_panic.reason = reason;

    g_panic.file = file;
    g_panic.line = line;
    g_panic.message = message;

    g_panic.tick = nxt_kernel_get_tick();
    g_panic.task = nxt_scheduler_get_current();

    g_panic.port_diagnostics = NULL;
    g_panic.port_diagnostics_size = 0U;
}


/**
 * @brief Captures architecture-specific processor diagnostics.
 *
 * @param[in] exception_context Opaque exception context, or NULL for a
 *                              software-detected panic.
 *
 * @details
 * Delegates processor-specific capture to the selected architecture port.
 * The returned diagnostic record is owned by the port and must remain valid
 * for post-mortem inspection.
 *
 * @note
 * The port must use static or otherwise permanently retained storage.
 */
static void nxt_panic_capture_port_diagnostics(
    const void *exception_context)
{
    uint32_t diagnostics_size = 0U;

    const void *diagnostics = nxt_port_panic_capture(
        exception_context,
        &diagnostics_size);

    g_panic.port_diagnostics = diagnostics;
    g_panic.port_diagnostics_size = diagnostics_size;
}


/**
 * @brief Rejects recursive panic entry.
 *
 * @details
 * Disables maskable interrupts and checks the panic recursion guard.
 *
 * @return true if another panic is already being processed; false otherwise.
 *
 * @note
 * The first panic entry permanently sets the recursion guard.
 */
static bool nxt_panic_enter(void)
{
    nxt_port_disable_interrupts();

    if (g_panic_active)
    {
        return true;
    }

    g_panic_active = true;

    return false;
}


/*==============================================================================
 *                         SOFTWARE PANIC ENTRY
 *============================================================================*/

/**
 * @brief Records a software-detected panic and permanently halts execution.
 *
 * @param[in] reason  Panic classification.
 * @param[in] file    Source-file string, or NULL.
 * @param[in] line    Source line.
 * @param[in] message Diagnostic message, or NULL.
 *
 * @details
 * Disables interrupts, rejects recursive panic entry, records generic
 * diagnostic information, captures processor diagnostics, optionally emits
 * a debug event, invokes the application panic hook, and halts execution.
 */
NXT_NORETURN
void nxt_kernel_panic(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t line,
    const char *message)
{
    /* Prevent recursive panic processing. */
    if (nxt_panic_enter())
    {
        while (1)
        {
            /* Original panic record must remain untouched. */
        }
    }

    /* Record generic panic information. */
    nxt_panic_initialize_record(
        reason,
        file,
        line,
        message);

    /* Capture processor-specific diagnostics. */
    nxt_panic_capture_port_diagnostics(NULL);

#if NXT_DEBUG_ENABLE
    nxt_debug_event(
        NXT_EVT_DEBUG_EVENT_PANIC,
        reason,
        line);
#endif

    /* Notify the application through the panic hook. */
    nxt_panic_user_hook(
        (const nxt_panic_info_t *)&g_panic);

    /* Software panic is terminal. */
    while (1)
    {
        /* Intentionally halt. */
    }
}


/*==============================================================================
 *                       EXCEPTION PANIC ENTRY
 *============================================================================*/

/**
 * @brief Records an exception-derived panic and permanently halts execution.
 *
 * @param[in] reason Exception classification.
 * @param[in] exception_context Opaque architecture-specific exception context.
 *
 * @details
 * Disables interrupts, rejects recursive panic entry, records generic
 * diagnostic information, delegates exception and processor-state capture
 * to the architecture port, emits configured diagnostics, and halts execution.
 *
 * @note
 * The exception context is interpreted exclusively by the selected port.
 * A NULL pointer indicates that no exception frame is available.
 */
NXT_NORETURN
void nxt_panic_from_exception(
    nxt_panic_reason_t reason,
    const void *exception_context)
{
    /* Prevent recursive panic processing. */
    if (nxt_panic_enter())
    {
        while (1)
        {
            /* Original panic record must remain untouched. */
        }
    }

    /* Record generic panic information. */
    nxt_panic_initialize_record(
        reason,
        NULL,
        0U,
        NULL);

    /* Capture processor-specific exception and fault diagnostics. */
    nxt_panic_capture_port_diagnostics(exception_context);

    /* Emit the configured panic trace event. */
    NXTRACE_EVENT(
        NXT_TRACE_EVENT_PANIC,
        NULL,
        reason,
        (uint32_t)(uintptr_t)&g_panic
    );

#if NXT_DEBUG_ENABLE
    nxt_debug_event(
        NXT_EVT_DEBUG_EVENT_PANIC,
        reason,
        0U);
#endif

    /* Exception panic is terminal. */
    while (1)
    {
        /* Intentionally halt. */
    }
}


/*==============================================================================
 *                         DIAGNOSTIC ACCESS
 *============================================================================*/

/**
 * @brief Returns a read-only view of the retained panic record.
 *
 * @return Pointer to the module-owned panic information record.
 *
 * @note
 * The returned record must not be modified by the caller.
 */
const nxt_panic_info_t *nxt_panic_get_info(void)
{
    return (const nxt_panic_info_t *)&g_panic;
}


/*==============================================================================
 *                            USER HOOK
 *============================================================================*/

/**
 * @brief Default no-op software-panic notification hook.
 *
 * @param[in] info Pointer to the retained panic information record.
 *
 * @details
 * Applications may provide a strong definition to replace this weak
 * implementation.
 *
 * @note
 * The hook is invoked only for software-detected kernel panic entry.
 */
NXT_WEAK
void nxt_panic_user_hook(const nxt_panic_info_t *info)
{
    (void)info;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
