#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#include <stdint.h>

/* =========================
 * Syscall IDs
 * ========================= */
typedef enum
{
    SYS_TEST = 0,

    SYS_YIELD ,
    SYS_DELAY,

    SYS_TASK_CREATE,
    SYS_TASK_DELETE,
    SYS_TASK_SUSPEND,
    SYS_TASK_RESUME,

    SYS_MAX
} nxt_syscall_id_t;

/* =========================
 * Syscall Request Packet
 * ========================= */
typedef struct
{
    uint32_t id;
    uint32_t arg0;
    uint32_t arg1;
    uint32_t arg2;
    uint32_t arg3;
} nxt_syscall_req_t;

/* =========================
 * Kernel Entry
 * ========================= */
void nxt_svc_handler_c(uint32_t *stack_frame);

int nxt_syscall_dispatch(nxt_syscall_req_t *req);

/* Security hook (expand later) */
int nxt_syscall_validate(nxt_syscall_req_t *req);

#endif