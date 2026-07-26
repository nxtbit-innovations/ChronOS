/**
 * ============================================================================
 * @file    nxt_trace_backend.h
 *
 * @brief   NxTrace Backend Interface
 *
 * ============================================================================
 *
 * This file defines the interface between the NxTrace core engine and
 * trace transport backends.
 *
 * The trace core is responsible for:
 *      - Event generation
 *      - Timestamping
 *      - Buffer management
 *      - Event formatting
 *
 * The backend is responsible for:
 *      - Transport initialization
 *      - Sending bytes
 *      - Transport specific handling
 *
 * Supported backends:
 *      - ITM / SWO
 *      - SEGGER RTT
 *      - UART
 *      - USB
 *      - Custom debug channels
 *
 * Design principles:
 *      - No dynamic allocation
 *      - Deterministic execution
 *      - Runtime backend switching possible
 *      - Hardware independent trace core
 * ============================================================================
 */

#ifndef NXT_TRACE_BACKEND_H
#define NXT_TRACE_BACKEND_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include <stdbool.h>

#define NXT_TRACE_BACKEND_ITM 1u
#define NXT_TRACE_BACKEND_RTT 2u


/**
 * ============================================================================
 * Trace Backend Capability Flags
 * ============================================================================
 *
 * Each backend advertises its features.
 *
 * The trace core or host tools can use these flags to understand
 * backend behaviour.
 *
 */

#define NXT_TRACE_CAP_NONE              (0U)

/* Backend does not block while sending data. */
#define NXT_TRACE_CAP_NON_BLOCKING      (1UL << 0)

/* Backend supports binary packets. */
#define NXT_TRACE_CAP_BINARY            (1UL << 1)

/* Backend supports streaming data. */
#define NXT_TRACE_CAP_STREAMING         (1UL << 2)

/* Backend provides hardware timestamp support. */
#define NXT_TRACE_CAP_HW_TIMESTAMP      (1UL << 3)

/* Backend can work without external pins. */
#define NXT_TRACE_CAP_NO_EXTERNAL_IO    (1UL << 4)

/* Backend requires debugger connection. */
#define NXT_TRACE_CAP_DEBUGGER          (1UL << 5)

/* Backend can operate in production builds. */
#define NXT_TRACE_CAP_PRODUCTION        (1UL << 6)


/*
 * ============================================================================
 * Trace Backend Operations
 * ============================================================================
 *
 * Each backend must implement these operations.
 *
 */

typedef struct
{
    /* Backend Initialization */
    void (*init)(void);

    /* Write Trace Data */
    bool (*write)(const uint8_t *data, uint32_t length);

    /* Optional transport synchronization. */
    void (*flush)(void);

    /* Backend Capability Bitmap. */
    uint32_t capabilities;

    /* Backend Name */
    const char *name;

} nxt_trace_backend_t;


/*
 * ============================================================================
 * Active Backend
 * ============================================================================
 */
extern const nxt_trace_backend_t *
nxt_trace_backend;


/*
 * ============================================================================
 * Backend API
 * ============================================================================
 */

void 
nxt_trace_backend_init(void);

bool 
nxt_trace_backend_write (const uint8_t *data, uint32_t length);

void 
nxt_trace_backend_flush(void);

const char *
nxt_trace_backend_name(void);

uint32_t
nxt_trace_backend_capabilities(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_TRACE_BACKEND_H */
