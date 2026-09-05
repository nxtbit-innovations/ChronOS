/**
 * ============================================================================
 * @file    nxt_trace.h
 * @brief   NxtCore-SRT Runtime Trace Framework
 * ============================================================================
 *
 * This file defines the public interface of NxTrace.
 *
 * NxTrace provides:
 *      - Kernel runtime tracing
 *      - Task execution analysis
 *      - Performance profiling
 *      - Debugging without breakpoints
 *      - Production diagnostics
 *
 * Design Goals:
 *      - Zero dynamic allocation
 *      - Low runtime overhead
 *      - Lock-free event recording
 *      - Hardware independent interface
 *      - Multiple transport support
 *
 * Architecture:
 *
 *      Kernel
 *        |
 *      NXTRACE_EVENT()
 *        |
 *      NxTrace Core
 *        |
 *   +----+-------------+
 *   |                  |
 * Ring Buffer       ITM/UART/RTT
 *   |
 * Host Viewer
 *
 * The trace core does not know:
 *      - Transport details
 *      - Viewer implementation
 *      - Hardware architecture
 * ============================================================================
 */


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
     * Scheduler Events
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
    NXT_TRACE_EVENT_SEMAPHORE_TAKE,
    NXT_TRACE_EVENT_SEMAPHORE_GIVE,
    NXT_TRACE_EVENT_EVENT_FLAGS_CREATE,
    NXT_TRACE_EVENT_EVENT_FLAGS_DELETE,
    NXT_TRACE_EVENT_EVENT_FLAGS_SET,
    NXT_TRACE_EVENT_EVENT_FLAGS_GET,
    NXT_TRACE_EVENT_EVENT_FLAGS_CLEAR,
    NXT_TRACE_EVENT_EVENT_FLAGS_WAIT,
    NXT_TRACE_EVENT_EVENT_FLAGS_TIMEOUT,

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

typedef struct __attribute__((packed))
{
    /* Event identifier */
    uint16_t event_id;

    /* CPU timestamp */
    uint32_t timestamp;

    /* Processor ID */
    uint16_t cpu_id;

    /* Object identifier */
    uint32_t object_id;

    /* Object type */
    uint32_t object_type;

    /* Event parameters */
    uint32_t param0;
    uint32_t param1;

} nxt_trace_event_t;


/*
 * ============================================================================
 * Trace State
 * ============================================================================
 */

typedef enum
{
    NXT_TRACE_DISABLED = 0,
    NXT_TRACE_ENABLED
} nxt_trace_state_t;


/*
 * ============================================================================
 * Trace Core API
 * ============================================================================
 */

/**
 * @brief Initialize trace system.
 *
 * Initializes:
 *      - Trace buffer
 *      - Timestamp provider
 *      - Transport backend
 */
void nxt_trace_init(void);


/**
 * @brief Enable trace recording.
 *
 */
void nxt_trace_enable(void);



/**
 * @brief Disable trace recording.
 *
 */
void nxt_trace_disable(void);



/**
 * @brief Check trace status.
 *
 * @return true if trace enabled.
 *
 */
bool nxt_trace_is_enabled(void);



/**
 * @brief Write trace event.
 *
 * This is the lowest level trace API.
 *
 * @param event Event ID
 * @param object Associated object
 * @param p0 Parameter 0
 * @param p1 Parameter 1
 */
void nxt_trace_event(
        nxt_trace_event_id_t event,
  const nxt_object_header_t  *object,
        uint32_t p0,
        uint32_t p1);


/**
 * @brief Flush pending trace data.
 *
 * Used by:
 *      - UART backend
 *      - File logging
 *      - Network streaming
 */
void nxt_trace_flush(void);

/**
 * @brief Trace read
 *
 * Used by: Sender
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


#define NXTRACE_EVENT(id,obj,p0,p1)          \
        nxt_trace_event(id,obj,p0,p1)


#else

/*
 * Trace disabled.
 *
 * Compiles into zero instructions.
 *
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
 * @brief Record simple event without parameters.
 *
 */

#define NXTRACE_EVENT_SIMPLE(id)             \
        NXTRACE_EVENT(id,0,0,0)



/**
 * @brief Record object event.
 *
 */

#define NXTRACE_EVENT_OBJECT(id,obj)         \
        NXTRACE_EVENT(id,obj,0,0)

/**
 * @brief Record object event. on success
 *
 */
#define NXTRACE_OBJECT_SUCCESS(status,event,obj) \
    do {                                         \
        if(status == NXT_KERNEL_OK) {            \
            NXTRACE_EVENT_OBJECT(event,obj);     \
        }                                        \
    } while(0)

/**
 * @brief Record two parameter event.
 *
 */

#define NXTRACE_EVENT_PARAM(id,p0,p1)        \
        NXTRACE_EVENT(id,0,p0,p1)



#ifdef __cplusplus
}
#endif


#endif /* NXT_TRACE_H */