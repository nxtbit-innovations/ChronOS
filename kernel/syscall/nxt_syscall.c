/******************************************************************************
 * @file    nxt_syscall.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   User-side ARM SVC syscall wrappers.
 *
 * @details
 * Builds stack-resident ABI requests, marshals scalar and pointer arguments
 * into four 32-bit words, and invokes the common SVC entry. Query wrappers copy
 * scalar results from req.value after the exception returns.
 *
 * @note
 * nxt_syscall_test() is declared by the public header but is not implemented
 * here.
 *
 * @warning
 * Pointer-to-uint32_t conversions and inline ARM assembly make this source
 * target-specific. The dispatcher returns raw kernel status values without a
 * translation layer.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_syscall_priv.h"
#include "nxt_panic.h"
#include "nxt_port.h"
#include <stdint.h>

/* =========================================================
 * INTERNAL MACROS
 * ========================================================= */
/**
 * @brief Initialize the request fields validated at privileged entry.
 * @param[in,out] req_ptr Request block to initialize.
 * @param[in] syscall_id Service identifier to encode.
 * @note state, value, and unused argument words retain indeterminate values.
 */
#define NXT_SYSCALL_REQ_INIT(req_ptr, syscall_id)   \
                                do {                                          \
                                    (req_ptr)->id = (syscall_id);             \
                                    (req_ptr)->magic = NXT_SYSCALL_MAGIC;     \
                                    (req_ptr)->version = NXT_SYSCALL_VERSION; \
                                    (req_ptr)->size = sizeof(*req_ptr);       \
                                    (req_ptr)->ret = NXT_KERNEL_INVALID_PTR;  \
                                } while (0)
 
/* =========================================================
 * INTERNAL SVC SYSCALL WRAPPER
 * =========================================================
 *
 * This function is the USER → KERNEL transition point.
 *
 * Flow:
 *   1. Place request pointer in R0
 *   2. Trigger SVC #NXT_SVC_SYSCALL
 *   3. CPU enters SVC handler
 *   4. Kernel executes syscall
 *   5. Result is written into req->ret
 *
 * NOTE:
 * - SVC number selects entry path only
 * - Actual syscall is selected by req->id
 */
/**
 * @brief Enter the generic syscall SVC with a request pointer in R0.
 *
 * @param[in,out] req Stack-resident request consumed by the SVC handler.
 * @return Value stored in req->ret, cast to nxt_syscall_status_t.
 * @warning The compiler memory clobber orders compiler accesses only; request
 * validity across a blocking operation depends on the caller's task stack.
 */
NXT_SECTION_SYSCALL
static inline nxt_syscall_status_t nxt_syscall_invoke(nxt_syscall_req_t *req)
{
    register nxt_syscall_req_t *r0 __asm("r0") = req;

    /* Invoke the architecture-specific syscall mechanism. */
    nxt_port_syscall(NXT_SVC_SYSCALL, req);

    // if (req->ret == NXT_KERNEL_SYSBLOCK) {
    //     /* Request context switch */
    //     nxt_scheduler_schedule();
    // }

    /* Result is written by kernel into req->ret */
    return (nxt_syscall_status_t)req->ret;
}

/* =========================================================
 * BOOTSTRAP SYSCALL (SPECIAL ENTRY)
 * =========================================================
 *
 * Used ONLY during system startup.
 *
 * This switches execution from:
 *   startup code → kernel scheduler → first task
 */
/* Enter the special bootstrap SVC rather than the generic request path. */
NXT_SECTION_SYSCALL
void nxt_syscall_start_bootstrap(void){
    /* Invoke the architecture-specific syscall mechanism. */
    nxt_port_syscall(NXT_SVC_START_BOOTSTRAP, NULL);
}

/* =========================================================
 * TASK CREATE SYSCALL (USER SIDE)
 * ========================================================= */
/* Pack task-creation arguments and force user privilege/default permissions. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
){
    nxt_syscall_req_t req;

    nxt_task_create_params_t params =
    {
        .tcb              = tcb,
        .entry            = entry,
        .arg              = arg,
        .name             = name,
        .stack            = stack,
        .stack_size_words = stack_size_words,
        .priority         = priority,
        .privilege        = NXT_PRIV_USER,
        .permission       = NXT_PERM_USER_TASK
    };

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_CREATE);
    req.args.a = (uint32_t)&params;
    

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal an initialized task object for privileged suspension. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_SUSPEND);
    req.args.a = (uint32_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal an initialized task object for privileged resumption. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_delete(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_DELETE);
    req.args.a = (uint32_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_resume(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_RESUME);
    req.args.a = (uint32_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Pass the supplied value directly as a relative kernel tick count. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_DELAY);
    req.args.a = (uint32_t)ms;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Invoke the current kernel yield path without request arguments. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_yield(void){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_YIELD);

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a mutex control-block pointer for initialization. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_CREATE);
    req.args.a = (uint32_t)mutex;

    nxt_syscall_invoke(&req);
     
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal mutex and timeout values for a potentially blocking acquisition. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_lock(void *mutex, uint32_t timeout) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_LOCK);
    req.args.a = (uint32_t)mutex;
    req.args.b = timeout;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret; 
}

/* Marshal a mutex pointer for ownership release. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_UNLOCK);
    req.args.a = (uint32_t)mutex;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Pass the caller's packed timer parameters to the privileged handler. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_create(
    nxt_timer_create_params_t *params) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_CREATE);
    req.args.a = (uint32_t)params;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;  
}

/* Marshal a timer pointer for deletion. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_delete(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_DELETE);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;    
}

/* Marshal a timer pointer for insertion into timeout processing. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_start(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_START);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;   
}

/* Marshal a timer pointer for removal from timeout processing. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_stop(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_STOP);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;   
}

/* Marshal a timer pointer for stop-and-start restart behavior. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_restart(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_RESTART);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;   
}

/* Marshal a timer and its replacement period in ticks. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_change_period(
    nxt_timer_t  *timer, 
    uint32_t period_tick) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_CHANGE_PERIOD);
    req.args.a = (uint32_t)timer;
    req.args.b = period_tick;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret; 
}

/* Copy req.value to state unconditionally after the SVC returns. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_get_state(
    nxt_timer_t  *timer, 
    nxt_timer_state_t *state) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_GET_STATUS);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);

    *state = req.value;

    return (nxt_syscall_status_t)req.ret; 
}

/* Copy req.value to remaining unconditionally after the SVC returns. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining ) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_GET_REMAINING);
    req.args.a = (uint32_t)timer;

    nxt_syscall_invoke(&req);

    *remaining = req.value;
    return (nxt_syscall_status_t)req.ret; 
}


/* Marshal an event-flags object pointer for initialization. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_create(
    nxt_event_flags_t *event)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_CREATE);

    req.args.a = (uint32_t)event;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal an event object and the bit mask to set. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_set(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_SET);

    req.args.a = (uint32_t)event;
    req.args.b = flags;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal an event object and the bit mask to clear. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_clear(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_CLEAR);

    req.args.a = (uint32_t)event;
    req.args.b = flags;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal a complete event-wait condition into all four argument words. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_wait(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags,
    uint32_t option,
    uint32_t timeout)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_WAIT);

    req.args.a = (uint32_t)event;
    req.args.b = flags;
    req.args.c = option;
    req.args.d = timeout;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Copy the scalar event-bit result only when a destination is supplied. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_get(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t *flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_GET);

    req.args.a = (uint32_t)event;

    nxt_syscall_invoke(&req);

    if (flags != NULL) {
        *flags = req.value;
    }

    return (nxt_syscall_status_t)req.ret;
}

/* Handle an unsupported SVC operation*/
NXT_NORETURN
void nxt_syscall_invalid_svc(void)
{
    NXT_KERNEL_PANIC(
        NXT_PANIC_INVALID_SVC,
        "Unsupported SVC operation number");
}

nxt_syscall_status_t nxt_syscall_get_tick(uint32_t *tick)
{
    if (tick == NULL) {
        return NXT_SYSCALL_ERR_NULL_PTR;
    }

    nxt_syscall_req_t req;
    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_GET_TICK);
    nxt_syscall_invoke(&req);
    if (req.ret == NXT_SYSCALL_OK) {
        *tick = req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}

nxt_syscall_status_t nxt_syscall_event_flags_delete(nxt_event_flags_t *event)
{
    nxt_syscall_req_t req;
    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_EVENT_FLAGS_DELETE);
    req.args.a = (uint32_t)event;
    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
