#include "nxt_api.h"
#include "nxt_syscall.h"

/* SVC wrapper */
static inline int svc_call(nxt_syscall_req_t *req)
{
    register void *r0 __asm("r0") = req;

    __asm volatile("svc 0"
                   : "+r"(r0)
                   :
                   : "memory");

    return (int)r0;
}

nxt_syscall_status_t nxt_svc_start_bootstrap(void)
{
    __asm volatile(
        "svc %0"
        :
        : "I"(NXT_SVC_START_BOOTSTRAP)
        : "memory");
}

nxt_syscall_status_t nxt_test(void)
{
    nxt_syscall_req_t req =
    {
        .id = SYS_TEST,
        // .arg0 = 0,
        // .arg1 = 0,
        // .arg2 = 0,
        // .arg3 = 0
    };

    return (nxt_syscall_status_t)svc_call(&req);
}