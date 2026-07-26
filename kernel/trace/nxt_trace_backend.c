/**
 * ============================================================================
 * @file    nxt_trace_backend.c
 *
 * @brief   NxTrace Backend Manager
 *
 * ============================================================================
 * Selects and manages trace transport backend.
 * ============================================================================
 */

#include "nxt_trace_backend.h"
#include "nxt_config.h"

/*
 * ============================================================================
 * Backend Implementations
 * ============================================================================
 */

#if (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_ITM)

extern const nxt_trace_backend_t
nxt_trace_itm_backend;

#define NXT_SELECTED_BACKEND (&nxt_trace_itm_backend)


#elif (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_RTT)


extern const nxt_trace_backend_t
nxt_trace_rtt_backend;


#define NXT_SELECTED_BACKEND (&nxt_trace_rtt_backend)

#else

#error "No trace backend selected"

#endif

/*
 * ============================================================================
 * Active Backend
 * ============================================================================
 */
const nxt_trace_backend_t *
nxt_trace_backend = NXT_SELECTED_BACKEND;

/*
 * ============================================================================
 * Initialize
 * ============================================================================
 */

void
nxt_trace_backend_init(void) {
    if(nxt_trace_backend &&
       nxt_trace_backend->init) {
        nxt_trace_backend->init();
    }
}

/*
 * ============================================================================
 * Write
 * ============================================================================
 */
bool
nxt_trace_backend_write (const uint8_t *data, uint32_t length) {

    if(nxt_trace_backend == NULL){
        return false;
    }

    if(nxt_trace_backend->write == NULL) {
        return false;
    }

    return
        nxt_trace_backend->write(
            data,
            length
        );

}

/*
 * ============================================================================
 * Flush
 * ============================================================================
 */
void
nxt_trace_backend_flush(void) {

    if(nxt_trace_backend &&
       nxt_trace_backend->flush) {
        nxt_trace_backend->flush();
    }

}


/*
 * ============================================================================
 * Name
 * ============================================================================
 */
const char *
nxt_trace_backend_name(void)
{
    if(nxt_trace_backend == NULL) {
        return "NONE";
    }

    return nxt_trace_backend->name;
}


/*
 * ============================================================================
 * Capabilities
 * ============================================================================
 */

uint32_t
nxt_trace_backend_capabilities(void)
{

    if(nxt_trace_backend == NULL) {
        return NXT_TRACE_CAP_NONE;
    }

    return
        nxt_trace_backend->capabilities;

}