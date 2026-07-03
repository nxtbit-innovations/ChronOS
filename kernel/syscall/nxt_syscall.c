#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"

/* =========================================================
 * INTERNAL MACROS
 * ========================================================= */
#define NXT_SYSCALL_REQ_INIT(req_ptr, syscall_id)   \
                                do {                                       \
                                    (req_ptr)->id = (syscall_id);          \
                                    (req_ptr)->magic = NXT_SYSCALL_MAGIC;  \
                                    (req_ptr)->ret = 0;                    \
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
static inline nxt_syscall_status_t nxt_syscall_invoke(nxt_syscall_req_t *req)
{
    register nxt_syscall_req_t *r0 __asm("r0") = req;

    __asm volatile(
        "svc %1\n"
        : "=r"(r0)
        : "I"(NXT_SVC_SYSCALL), "r"(r0)  
        : "memory");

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
void nxt_syscall_start_bootstrap(void){
    __asm volatile(
        "svc %0\n"
        :
        : "I"(NXT_SVC_START_BOOTSTRAP)
        : "memory");
}

/* =========================================================
 * MAIN SYSCALL DISPATCHER (KERNEL SIDE)
 * =========================================================
 *
 * Runs inside SVC handler.
 * Routes syscall ID → kernel subsystem.
 */
int nxt_syscall_dispatch(nxt_syscall_req_t *req)
{
    // if (nxt_syscall_validate(req) != 0)
    //     return -1;

    switch (req->id)
    {
        case NXT_SYSCALL_TEST:
            // req->ret = nxt_syscall_test();
            // return req->ret;
            return 0;
        case NXT_SYSCALL_YIELD:
            nxt_kernel_task_yield();
            return NXT_KERNEL_OK;

        case NXT_SYSCALL_DELAY:
            req->ret = nxt_kernel_task_delay(req);
            return req->ret;

        case NXT_SYSCALL_TASK_CREATE:
            req->ret = nxt_kernel_task_create(req);
            return req->ret;

        // case SYS_TASK_DELETE:
        //     return nxt_task_delete(req->arg0);

        case NXT_SYSCALL_TASK_SUSPEND:
            req->ret = nxt_kernel_task_suspend(req);
            return req->ret;

        case NXT_SYSCALL_TASK_RESUME:
            req->ret = nxt_kernel_task_resume(req);
            return req->ret;

        default:
            return -2;
    }
}

/* =========================================================
 * TASK CREATE SYSCALL (USER SIDE)
 * ========================================================= */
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
        .priority         = priority
    };

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_CREATE);
    req.args.a = (uint32_t)&params;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_SUSPEND);
    req.args.a = (uint32_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


nxt_syscall_status_t nxt_syscall_task_resume(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_RESUME);
    req.args.a = (uint32_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

nxt_syscall_status_t nxt_syscall_delay(uint32_t ms){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_DELAY);
    req.args.a = (uint32_t)ms;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

nxt_syscall_status_t nxt_syscall_yield(void){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_YIELD);

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}