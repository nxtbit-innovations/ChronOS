
/******************************************************************************
 * @file    nxt_trace_internal.h
 * @brief   Internal trace interface for ChronOS kernel components.
 *
 * @details
 * This header provides the kernel-facing interface for emitting trace events.
 *
 * It defines:
 *   - Trace event identifiers.
 *   - The fixed-size trace event structure.
 *   - The internal trace event function declaration.
 *   - Kernel trace convenience macros.
 *
 * The NxtTrace module provides the actual event-recording implementation.
 * When trace recording is disabled at compile time, trace macros generate
 * no code and do not evaluate their arguments.
 *
 * @note
 * This is a private ChronOS kernel header. Applications should use the
 * public NxtTrace module interface when runtime trace control is required.
 *
 * @copyright
 * Copyright (c) 2027 NxtBits Innovations.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TRACE_INTERNAL_H
#define NXT_TRACE_INTERNAL_H


#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ============================================================================
 */

#include <stdint.h>

#include "nxt_config_internal.h"
#include "nxt_object.h"


/* ============================================================================
 * Trace Event Identifiers
 * ============================================================================
 *
 * Event identifiers are grouped into numeric ranges to allow host-side
 * tools to categorize trace records.
 */

typedef enum
{
    /* ------------------------------------------------------------------------
     * Kernel Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_BOOT = 0x0000,
    NXT_TRACE_EVENT_TICK,
    NXT_TRACE_EVENT_KERNEL_INIT,
    NXT_TRACE_EVENT_KERNEL_START,
    NXT_TRACE_EVENT_KERNEL_STOP,
    NXT_TRACE_EVENT_PANIC,


    /* ------------------------------------------------------------------------
     * Scheduler and Task Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_TASK_CREATE = 0x0100,
    NXT_TRACE_EVENT_TASK_DELETE,
    NXT_TRACE_EVENT_TASK_READY,
    NXT_TRACE_EVENT_TASK_BLOCK,
    NXT_TRACE_EVENT_TASK_SUSPEND,
    NXT_TRACE_EVENT_TASK_RESUME,
    NXT_TRACE_EVENT_TASK_SWITCH,
    NXT_TRACE_EVENT_TASK_ROTATE,
    NXT_TRACE_EVENT_TASK_DELAY,


    /* ------------------------------------------------------------------------
     * Synchronization Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_MUTEX_CREATE = 0x0200,
    NXT_TRACE_EVENT_MUTEX_DELETE,
    NXT_TRACE_EVENT_MUTEX_LOCK,
    NXT_TRACE_EVENT_MUTEX_UNLOCK,
    NXT_TRACE_EVENT_MUTEX_TIMEOUT,

    NXT_TRACE_EVENT_MUTEX_WAIT = 0x020F,

    NXT_TRACE_EVENT_SEMAPHORE_TAKE,
    NXT_TRACE_EVENT_SEMAPHORE_GIVE,

    NXT_TRACE_EVENT_EVENT_FLAGS_CREATE,
    NXT_TRACE_EVENT_EVENT_FLAGS_DELETE,
    NXT_TRACE_EVENT_EVENT_FLAGS_SET,
    NXT_TRACE_EVENT_EVENT_FLAGS_GET,
    NXT_TRACE_EVENT_EVENT_FLAGS_CLEAR,
    NXT_TRACE_EVENT_EVENT_FLAGS_WAIT,
    NXT_TRACE_EVENT_EVENT_FLAGS_TIMEOUT,
    NXT_TRACE_EVENT_EVENT_FLAGS_WAKE,

    NXT_TRACE_EVENT_SEMAPHORE_CREATE = 0x021A,
    NXT_TRACE_EVENT_SEMAPHORE_RESET,
    NXT_TRACE_EVENT_SEMAPHORE_DESTROY,


    /* ------------------------------------------------------------------------
     * Interprocess Communication Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_MAILBOX_CREATE = 0x0220,
    NXT_TRACE_EVENT_MAILBOX_SEND,
    NXT_TRACE_EVENT_MAILBOX_RECEIVE,
    NXT_TRACE_EVENT_MAILBOX_PEEK,
    NXT_TRACE_EVENT_MAILBOX_CLEAR,

    NXT_TRACE_EVENT_QUEUE_CREATE = 0x0230,
    NXT_TRACE_EVENT_QUEUE_DESTROY,
    NXT_TRACE_EVENT_QUEUE_SEND,
    NXT_TRACE_EVENT_QUEUE_RECEIVE,
    NXT_TRACE_EVENT_QUEUE_PEEK,
    NXT_TRACE_EVENT_QUEUE_RESET,

    NXT_TRACE_EVENT_STREAM_BUFFER_INIT = 0x0240,
    NXT_TRACE_EVENT_STREAM_BUFFER_RESET,
    NXT_TRACE_EVENT_STREAM_BUFFER_SEND,
    NXT_TRACE_EVENT_STREAM_BUFFER_RECEIVE,

    NXT_TRACE_EVENT_MEMPOOL_CREATE = 0x0250,
    NXT_TRACE_EVENT_MEMPOOL_DESTROY,
    NXT_TRACE_EVENT_MEMPOOL_ALLOC,
    NXT_TRACE_EVENT_MEMPOOL_FREE,


    /* ------------------------------------------------------------------------
     * Timer Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_TIMER_CREATE = 0x0300,
    NXT_TRACE_EVENT_TIMER_DELETE,
    NXT_TRACE_EVENT_TIMER_START,
    NXT_TRACE_EVENT_TIMER_RESTART,
    NXT_TRACE_EVENT_TIMER_STOP,
    NXT_TRACE_EVENT_TIMER_EXPIRE,
    NXT_TRACE_EVENT_TIMER_CALLBACK,


    /* ------------------------------------------------------------------------
     * Interrupt Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_ISR_ENTER = 0x0400,
    NXT_TRACE_EVENT_ISR_EXIT,


    /* ------------------------------------------------------------------------
     * User Application Events
     * ------------------------------------------------------------------------
     */

    NXT_TRACE_EVENT_USER = 0x8000

} nxt_trace_event_id_t;


/* ============================================================================
 * Trace Event Structure
 * ============================================================================
 *
 * Fixed-size trace record.
 *
 * The packed layout is retained for compatibility with the existing
 * NxtTrace event format.
 */

typedef struct __attribute__((packed))
{
    uint16_t event_id;
    uint32_t timestamp;
    uint16_t cpu_id;
    uint32_t object_id;
    uint32_t object_type;
    uint32_t param0;
    uint32_t param1;

} nxt_trace_event_t;


/* ============================================================================
 * Internal Trace Event Interface
 * ============================================================================
 *
 * Implemented by the NxtTrace module when trace support is enabled.
 *
 * Kernel components must use the NXTRACE_EVENT macro family rather than
 * calling this function directly.
 */

void nxt_trace_event(
        nxt_trace_event_id_t       event,
        const nxt_object_header_t *object,
        uint32_t                   p0,
        uint32_t                   p1);

/* ============================================================================
 * Internal Trace Lifecycle Interface
 * ============================================================================
 *
 * These functions are called by the ChronOS kernel during initialization
 * and startup. Their implementations are provided by the NxtTrace module
 * or by the kernel trace stub when the module is disabled.
 */

void nxt_trace_init(void);
void nxt_trace_enable(void);
void nxt_trace_flush(void);

/* ============================================================================
 * Trace Event Macros
 * ============================================================================
 *
 * These macros are intended for use inside ChronOS kernel components.
 *
 * When CONFIG_NXT_TRACE_ENABLE is disabled:
 *   - No trace function is called.
 *   - No macro argument is evaluated.
 *   - No trace-related runtime overhead is introduced.
 */

#if defined(CONFIG_NXT_TRACE_ENABLE) && (CONFIG_NXT_TRACE_ENABLE)


/**
 * @brief Records a trace event.
 *
 * @param id  Trace event identifier.
 * @param obj Associated kernel object, or NULL.
 * @param p0  First event parameter.
 * @param p1  Second event parameter.
 */
#define NXTRACE_EVENT(id, obj, p0, p1)       \
    nxt_trace_event((id), (obj), (p0), (p1))


#else


/**
 * @brief Compiles a trace event out when tracing is disabled.
 *
 * @note None of the arguments are evaluated.
 */
#define NXTRACE_EVENT(id, obj, p0, p1)       \
    do {                                     \
    } while (0)


#endif /* CONFIG_NXT_TRACE_ENABLE */


/* ============================================================================
 * Trace Convenience Macros
 * ============================================================================
 */


/**
 * @brief Records an event without an object or parameters.
 *
 * @param id Trace event identifier.
 */
#define NXTRACE_EVENT_SIMPLE(id)             \
    NXTRACE_EVENT((id), NULL, 0U, 0U)


/**
 * @brief Records an event associated with a kernel object.
 *
 * @param id  Trace event identifier.
 * @param obj Associated kernel object.
 */
#define NXTRACE_EVENT_OBJECT(id, obj)        \
    NXTRACE_EVENT((id), (obj), 0U, 0U)


/**
 * @brief Records an object event only when an operation succeeds.
 *
 * @param status Operation status.
 * @param event  Trace event identifier.
 * @param obj    Associated kernel object.
 *
 * @note Each argument is evaluated at most once.
 */
#define NXTRACE_OBJECT_SUCCESS(status, event, obj) \
    do {                                            \
        if ((status) == NXT_KERNEL_OK) {            \
            NXTRACE_EVENT_OBJECT((event), (obj));   \
        }                                           \
    } while (0)


/**
 * @brief Records an event with two parameters and no object.
 *
 * @param id Trace event identifier.
 * @param p0 First event parameter.
 * @param p1 Second event parameter.
 */
#define NXTRACE_EVENT_PARAM(id, p0, p1)      \
    NXTRACE_EVENT((id), NULL, (p0), (p1))


#ifdef __cplusplus
}
#endif


#endif /* NXT_TRACE_INTERNAL_H */


/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
