#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"

/* =========================================================
 * INTERNAL SVC SYSCALL WRAPPER
 * =========================================================
 *
 * This function is the ONLY entry point to kernel syscalls.
 *
 * It:
 *   1. Places request pointer into R0
 *   2. Triggers SVC interrupt
 *   3. Kernel handles syscall
 *   4. Kernel writes result into req->ret
 *
 * NOTE:
 * - SVC number is fixed for syscall dispatch (NXT_SVC_SYSCALL)
 * - Actual syscall selection happens inside req->id
 */
static inline nxt_syscall_status_t svc_call(nxt_syscall_req_t *req)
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

void nxt_syscall_start_bootstrap(void){
    __asm volatile(
        "svc %0\n"
        :
        : "I"(NXT_SVC_START_BOOTSTRAP)
        : "memory");
}

/* =========================
 * Main syscall dispatcher
 * ========================= */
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
        // case SYS_YIELD:
        //     nxt_scheduler_yield();
        //     return 0;

        // case SYS_DELAY:
        //     return nxt_kernel_delay(req->arg0);

        case NXT_SYSCALL_TASK_CREATE:
            req->ret = nxt_kernel_task_create(req);
            return req->ret;

        // case SYS_TASK_DELETE:
        //     return nxt_task_delete(req->arg0);

        // case SYS_TASK_SUSPEND:
        //     return nxt_task_suspend(req->arg0);

        // case SYS_TASK_RESUME:
        //     return nxt_task_resume(req->arg0);

        default:
            return -2;
    }
}

nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
){
    nxt_task_create_params_t params =
    {
        .tcb              = tcb,
        .entry            = entry,
        .arg              = arg,
        .stack            = stack,
        .stack_size_words = stack_size_words,
        .priority         = priority
    };

    nxt_syscall_req_t req = {
        .id = NXT_SYSCALL_TASK_CREATE,
        .args = {
            .a = (uint32_t)&params,
        },
        .magic = NXT_SYSCALL_MAGIC,
        .ret = 0
    };

    svc_call(&req);

    return (nxt_syscall_status_t)req.ret;
}