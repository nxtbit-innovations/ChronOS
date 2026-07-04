#pragma once
#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * DEBUG CONFIG
 * ========================================================= */
#define NXT_DEBUG_ENABLE       1
#define NXT_DEBUG_USE_ITM      1

/* Event IDs (like TraceX) */
/* NxtTrace */
typedef enum
{
    NXT_EVT_TASK_CREATE = 1,
    NXT_EVT_TASK_SWITCH,
    NXT_EVT_TASK_BLOCK,
    NXT_EVT_TASK_UNBLOCK,
    NXT_EVT_TICK,
    NXT_EVT_SCHEDULER_START,
    NXT_EVT_DEBUG_EVENT_PANIC,
    NXT_EVT_DEBUG_MEM_ADDR,
    NXT_EVT_DEBUG_MEM_DATA,
    NXT_EVT_SVC_CALL,
} nxt_debug_event_t;

/* Core API */
void nxt_debug_init(void);
void nxt_debug_event(nxt_debug_event_t evt, uint32_t a, uint32_t b);
void nxt_debug_task(const char *name, uint32_t state);