#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_syscall_priv.h"
#include <stdint.h>

/* =========================================================
 * INTERNAL MACROS
 * ========================================================= */
#define NXT_SYSCALL_REQ_INIT(req_ptr, syscall_id)   \
                                do {                                          \
                                    (req_ptr)->id = (syscall_id);             \
                                    (req_ptr)->magic = NXT_SYSCALL_MAGIC;     \
                                    (req_ptr)->version = NXT_SYSCALL_VERSION; \
                                    (req_ptr)->size = sizeof(*req_ptr);       \
                                    (req_ptr)->ret = 0;                       \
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
NXT_SECTION_SYSCALL
static inline nxt_syscall_status_t nxt_syscall_invoke(nxt_syscall_req_t *req)
{
    register nxt_syscall_req_t *r0 __asm("r0") = req;

    __asm volatile(
        "svc %1\n"
        : "=r"(r0)
        : "I"(NXT_SVC_SYSCALL), "r"(r0)  
        : "memory");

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
NXT_SECTION_SYSCALL
void nxt_syscall_start_bootstrap(void){
    __asm volatile(
        "svc %0\n"
        :
        : "I"(NXT_SVC_START_BOOTSTRAP)
        : "memory");
}

/* =========================================================
 * TASK CREATE SYSCALL (USER SIDE)
 * ========================================================= */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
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

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_SUSPEND);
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

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_DELAY);
    req.args.a = (uint32_t)ms;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_yield(void){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_YIELD);

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_CREATE);
    req.args.a = (uint32_t)mutex;

    nxt_syscall_invoke(&req);
     
    return (nxt_syscall_status_t)req.ret;
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_lock(void *mutex, uint32_t timeout) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_LOCK);
    req.args.a = (uint32_t)mutex;
    req.args.b = timeout;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret; 
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_UNLOCK);
    req.args.a = (uint32_t)mutex;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}
