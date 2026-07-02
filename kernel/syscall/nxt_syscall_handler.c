#include "nxt_syscall.h"

/* Called from assembly SVC handler */
void nxt_svc_handler_c(uint32_t *stack_frame)
{
    nxt_syscall_req_t *req = (nxt_syscall_req_t *)stack_frame[0];

    int ret = nxt_syscall_dispatch(req);

    /* return value goes back to R0 */
    stack_frame[0] = ret;
}