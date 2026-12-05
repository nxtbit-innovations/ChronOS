/******************************************************************************
 * @file    nxt_trace.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 * @brief   Public interface for the NxtCore-SRT runtime trace framework.
 *
 * @details
 * NxTrace records fixed-size kernel events directly through NxtChannel and
 * services host commands through the control channel. It uses no dynamic
 * allocation and can compile event calls out when tracing is disabled.
 *
 * Event recording is enabled at run time with nxt_trace_enable(). When
 * CONFIG_NXT_TRACE_ENABLE is false, the NXTRACE_EVENT family evaluates none
 * of its arguments and emits no code.
 *
 * @note
 * nxt_trace_init() leaves recording disabled. The selected NxtChannel backend
 * determines buffering, atomicity, and whether calls are safe in interrupt
 * context.
 *
 * @warning
 * The implementation uses unsynchronized global state and does not verify
 * complete channel writes. nxt_trace_read() is declared but currently has no
 * implementation in this component.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/


#ifndef NXT_TRACE_H
#define NXT_TRACE_H


#ifdef __cplusplus
extern "C" {
#endif


#include <stdint.h>
#include <stdbool.h>

#include "nxt_config_internal.h"
#include "nxt_object.h"


/*
 * ============================================================================
 * Trace Enable Configuration
 * ============================================================================
 * Controlled from nxt_config.h
 *
 * Example:
 * #define NXT_CONFIG_TRACE_ENABLE 1
 */


/*
 * ============================================================================
 * Trace Event Types
 * ============================================================================
 * Every trace record contains an event type.
 *
 * Event groups are separated by ranges.
 */


/**
 * @brief Identifiers encoded in trace event packets.
 *
 * Event families occupy separate numeric ranges so a host can categorize
 * records without additional metadata.
 */
typedef enum
{
    /* ------------------------------------------------------------------------
     * Kernel Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_BOOT = 0x0000, /**< Kernel boot event. */
    NXT_TRACE_EVENT_TICK, /**< Periodic kernel tick event. */
    NXT_TRACE_EVENT_KERNEL_INIT, /**< Kernel initialization event. */
    NXT_TRACE_EVENT_KERNEL_START, /**< Kernel start event. */
    NXT_TRACE_EVENT_KERNEL_STOP, /**< Kernel stop event. */
    NXT_TRACE_EVENT_PANIC, /**< Kernel panic event. */

    /* ------------------------------------------------------------------------
     * Scheduler Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_TASK_CREATE = 0x0100, /**< Task creation event. */
    NXT_TRACE_EVENT_TASK_DELETE, /**< Task deletion event. */
    NXT_TRACE_EVENT_TASK_READY, /**< Task transition to ready state. */
    NXT_TRACE_EVENT_TASK_BLOCK, /**< Task blocking event. */
    NXT_TRACE_EVENT_TASK_SUSPEND, /**< Task suspension event. */
    NXT_TRACE_EVENT_TASK_RESUME, /**< Task resumption event. */
    NXT_TRACE_EVENT_TASK_SWITCH, /**< Scheduler context-switch event. */
    NXT_TRACE_EVENT_TASK_ROTATE, /**< Ready-queue rotation event. */
    NXT_TRACE_EVENT_TASK_DELAY, /**< Task delay event. */

    /* ------------------------------------------------------------------------
     * Synchronization Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_MUTEX_CREATE = 0x0200, /**< Mutex creation event. */
    NXT_TRACE_EVENT_MUTEX_DELETE, /**< Mutex deletion event. */
    NXT_TRACE_EVENT_MUTEX_LOCK, /**< Successful mutex lock event. */
    NXT_TRACE_EVENT_MUTEX_UNLOCK, /**< Successful mutex unlock event. */
    NXT_TRACE_EVENT_MUTEX_TIMEOUT, /**< Mutex wait timeout event. */
    NXT_TRACE_EVENT_MUTEX_WAIT = 0x020F, /**< Task queued while waiting for a mutex. */
    NXT_TRACE_EVENT_SEMAPHORE_TAKE, /**< Semaphore take event. */
    NXT_TRACE_EVENT_SEMAPHORE_GIVE, /**< Semaphore give event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_CREATE, /**< Event-flags creation event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_DELETE, /**< Event-flags deletion event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_SET, /**< Event-flags set event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_GET, /**< Event-flags query event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_CLEAR, /**< Event-flags clear event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_WAIT, /**< Event-flags wait event. */
    NXT_TRACE_EVENT_EVENT_FLAGS_TIMEOUT, /**< Event-flags wait timeout. */
    NXT_TRACE_EVENT_EVENT_FLAGS_WAKE, /**< Event-flags waiter released. */
    NXT_TRACE_EVENT_SEMAPHORE_CREATE = 0x021A, /**< Semaphore creation event. */
    NXT_TRACE_EVENT_SEMAPHORE_RESET, /**< Semaphore reset event. */
    NXT_TRACE_EVENT_SEMAPHORE_DESTROY, /**< Semaphore destruction event. */

    /* ------------------------------------------------------------------------
     * Interprocess Communication Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_MAILBOX_CREATE = 0x0220, /**< Mailbox creation event. */
    NXT_TRACE_EVENT_MAILBOX_SEND, /**< Mailbox send operation. */
    NXT_TRACE_EVENT_MAILBOX_RECEIVE, /**< Mailbox receive operation. */
    NXT_TRACE_EVENT_MAILBOX_PEEK, /**< Mailbox peek operation. */
    NXT_TRACE_EVENT_MAILBOX_CLEAR, /**< Mailbox clear operation. */

    NXT_TRACE_EVENT_QUEUE_CREATE = 0x0230, /**< Queue creation event. */
    NXT_TRACE_EVENT_QUEUE_DESTROY, /**< Queue destruction event. */
    NXT_TRACE_EVENT_QUEUE_SEND, /**< Queue send operation. */
    NXT_TRACE_EVENT_QUEUE_RECEIVE, /**< Queue receive operation. */
    NXT_TRACE_EVENT_QUEUE_PEEK, /**< Queue peek operation. */
    NXT_TRACE_EVENT_QUEUE_RESET, /**< Queue reset operation. */

    NXT_TRACE_EVENT_STREAM_BUFFER_INIT = 0x0240, /**< Stream-buffer initialization. */
    NXT_TRACE_EVENT_STREAM_BUFFER_RESET, /**< Stream-buffer reset operation. */
    NXT_TRACE_EVENT_STREAM_BUFFER_SEND, /**< Stream-buffer send operation. */
    NXT_TRACE_EVENT_STREAM_BUFFER_RECEIVE, /**< Stream-buffer receive operation. */

    NXT_TRACE_EVENT_MEMPOOL_CREATE = 0x0250, /**< Memory-pool creation event. */
    NXT_TRACE_EVENT_MEMPOOL_DESTROY, /**< Memory-pool destruction event. */
    NXT_TRACE_EVENT_MEMPOOL_ALLOC, /**< Successful memory-pool allocation. */
    NXT_TRACE_EVENT_MEMPOOL_FREE, /**< Successful memory-pool free. */

    /* ------------------------------------------------------------------------
     * Timer Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_TIMER_CREATE = 0x0300, /**< Timer creation event. */
    NXT_TRACE_EVENT_TIMER_DELETE, /**< Timer deletion event. */
    NXT_TRACE_EVENT_TIMER_START, /**< Timer start event. */
    NXT_TRACE_EVENT_TIMER_RESTART, /**< Timer restart event. */
    NXT_TRACE_EVENT_TIMER_STOP, /**< Timer stop event. */
    NXT_TRACE_EVENT_TIMER_EXPIRE, /**< Timer expiration event. */
    NXT_TRACE_EVENT_TIMER_CALLBACK, /**< Timer callback event. */

    /* ------------------------------------------------------------------------
     * Interrupt Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_ISR_ENTER = 0x0400, /**< Interrupt-service entry event. */
    NXT_TRACE_EVENT_ISR_EXIT, /**< Interrupt-service exit event. */

    /* ------------------------------------------------------------------------
     * User Application Events
     * ------------------------------------------------------------------------
     */
    NXT_TRACE_EVENT_USER = 0x8000 /**< Base identifier for application events. */

} nxt_trace_event_id_t;


/*
 * ============================================================================
 * Trace Event Packet
 * ============================================================================
 *
 * Fixed size packet.
 * Keeping packet fixed size provides:
 *      - Fast writing
 *      - Simple decoding
 *      - Deterministic execution time

 */

/**
 * @brief Fixed-size trace record written to the trace channel.
 *
 * @warning The packed layout may place multi-byte fields at unaligned offsets.
 *          Consumers must decode the wire representation accordingly.
 */
typedef struct __attribute__((packed))
{
    /* Event identifier */
    uint16_t event_id; /**< Value from nxt_trace_event_id_t. */

    /* CPU timestamp */
    uint32_t timestamp; /**< DWT/platform timestamp or kernel tick count. */

    /* Processor ID */
    uint16_t cpu_id; /**< Processor identifier; currently always zero. */

    /* Object identifier */
    uint32_t object_id; /**< Associated object ID, or zero without an object. */

    /* Object type */
    uint32_t object_type; /**< Associated object type, or zero without an object. */

    /* Event parameters */
    uint32_t param0; /**< Event-specific first parameter. */
    uint32_t param1; /**< Event-specific second parameter. */

} nxt_trace_event_t;


/*
 * ============================================================================
 * Trace State
 * ============================================================================
 */

/** @brief Runtime recording state. */
typedef enum
{
    NXT_TRACE_DISABLED = 0, /**< Trace event recording is disabled. */
    NXT_TRACE_ENABLED /**< Trace event recording is enabled. */
} nxt_trace_state_t;


/*
 * ============================================================================
 * Trace Core API
 * ============================================================================
 */

/**
 * @brief Initializes the trace subsystem and its control channel.
 *
 * Recording remains disabled regardless of channel initialization success.
 * Channel failure is not returned to the caller.
 *
 * @note This function does not initialize the command subsystem explicitly.
 */
void nxt_trace_init(void);


/**
 * @brief Enables subsequent trace event writes.
 *
 * @note This only updates the global state; it does not validate the channel.
 */
void nxt_trace_enable(void);



/**
 * @brief Disables subsequent trace event writes.
 */
void nxt_trace_disable(void);



/**
 * @brief Reports whether trace event recording is enabled.
 *
 * @retval true Recording is enabled.
 * @retval false Recording is disabled.
 */
bool nxt_trace_is_enabled(void);



/**
 * @brief Constructs and writes one fixed-size trace event.
 *
 * If recording is disabled, the function returns without using any arguments.
 * When @p object is NULL, the object ID and type remain zero. A short or failed
 * backend write silently drops all or part of the event.
 *
 * @param[in] event Event identifier to encode.
 * @param[in] object Associated kernel object header, or NULL.
 * @param[in] p0 Event-specific first parameter.
 * @param[in] p1 Event-specific second parameter.
 *
 * @warning No locking or critical section protects concurrent writers. Call
 *          context and atomic-write guarantees depend on the channel backend.
 */
void nxt_trace_event(
        nxt_trace_event_id_t event,
  const nxt_object_header_t  *object,
        uint32_t p0,
        uint32_t p1);


/**
 * @brief Services one pending control command.
 *
 * Reads exactly one command-sized block from the control channel, dispatches
 * it, and publishes the generic result through nxt_channel_response(). A read
 * of any other size is discarded for this invocation.
 *
 * @note The idle task calls this function periodically.
 * @warning Command processing may run tests synchronously and can block.
 */
void nxt_trace_flush(void);

/**
 * @brief Reads a pending trace event.
 *
 * @param[out] event Destination for the event.
 * @retval true An event was returned.
 * @retval false No event was returned.
 *
 * @warning This API is declared but is not implemented by the current module.
 */
bool nxt_trace_read(nxt_trace_event_t *event);


/*
 * ============================================================================
 * Common Trace Macro
 * ============================================================================
 *
 * This macro should be used by kernel modules.
 *
 * Example:
 *
 * NXTRACE_EVENT(
 *      NXT_TRACE_EVENT_TASK_SWITCH,
 *      old_task,
 *      new_task,
 *      0);
 *
 */

#if CONFIG_NXT_TRACE_ENABLE


/**
 * @brief Records an event when trace support is compiled in.
 * @param[in] id Event identifier.
 * @param[in] obj Associated object pointer, or zero.
 * @param[in] p0 First event parameter.
 * @param[in] p1 Second event parameter.
 */
#define NXTRACE_EVENT(id,obj,p0,p1)          \
        nxt_trace_event(id,obj,p0,p1)


#else

/*
 * Trace disabled.
 *
 * Compiles into zero instructions.
 *
 */

/**
 * @brief Compiles a trace event out when trace support is disabled.
 * @note None of the macro arguments are evaluated.
 */
#define NXTRACE_EVENT(id,obj,p0,p1)          \
        do{}while(0)



#endif



/*
 * ============================================================================
 * Trace Utility Macros
 * ============================================================================
 */


/**
 * @brief Records an event without an object or parameters.
 * @param[in] id Event identifier.
 */

#define NXTRACE_EVENT_SIMPLE(id)             \
        NXTRACE_EVENT(id,0,0,0)



/**
 * @brief Records an event associated with a kernel object.
 * @param[in] id Event identifier.
 * @param[in] obj Associated object pointer.
 */

#define NXTRACE_EVENT_OBJECT(id,obj)         \
        NXTRACE_EVENT(id,obj,0,0)

/**
 * @brief Records an object event only when an operation succeeds.
 * @param[in] status Kernel status to test against NXT_KERNEL_OK.
 * @param[in] event Event identifier.
 * @param[in] obj Associated object pointer.
 * @note Each macro argument is evaluated at most once when tracing is enabled.
 */
#define NXTRACE_OBJECT_SUCCESS(status,event,obj) \
    do {                                         \
        if(status == NXT_KERNEL_OK) {            \
            NXTRACE_EVENT_OBJECT(event,obj);     \
        }                                        \
    } while(0)

/**
 * @brief Records an event with two parameters and no associated object.
 * @param[in] id Event identifier.
 * @param[in] p0 First event parameter.
 * @param[in] p1 Second event parameter.
 */

#define NXTRACE_EVENT_PARAM(id,p0,p1)        \
        NXTRACE_EVENT(id,0,p0,p1)



#ifdef __cplusplus
}
#endif


#endif /* NXT_TRACE_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
