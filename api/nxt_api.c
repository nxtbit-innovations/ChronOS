#include "nxt_api.h"

/* SVC call */
static inline int svc_call(nxt_syscall_req_t *req)
{
    register void *r0 __asm("r0") = req;

    __asm volatile("svc 0"
                   : "+r"(r0)
                   :
                   : "memory");

    return (int)r0;
}

/* =========================
 * User APIs
 * ========================= */

int nxt_delay(uint32_t ms)
{
    nxt_syscall_req_t req = {
        .id = SYS_DELAY,
        .arg0 = ms
    };

    return svc_call(&req);
}

int nxt_task_suspend(uint32_t id)
{
    nxt_syscall_req_t req = {
        .id = SYS_TASK_SUSPEND,
        .arg0 = id
    };

    return svc_call(&req);
}

int nxt_task_resume(uint32_t id)
{
    nxt_syscall_req_t req = {
        .id = SYS_TASK_RESUME,
        .arg0 = id
    };

    return svc_call(&req);
}