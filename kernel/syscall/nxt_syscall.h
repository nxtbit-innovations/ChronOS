#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#include <stdint.h>

/* =========================
 * Syscall IDs
 * ========================= */
typedef enum
{
    SYS_TEST = 0,
    NXT_SVC_START_BOOTSTRAP,
    NXT_SVC_SYSCALL,

    SYS_YIELD,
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

    union {
        struct {
            uint32_t a;
            uint32_t b;
            uint32_t c;
            uint32_t d;
        } args;

        uint32_t raw[4];
    };

    int32_t ret;
    uint32_t magic;

} nxt_syscall_req_t;

/* =========================
 * Kernel Entry
 * ========================= */
void nxt_svc_handler_c(uint32_t *stack_frame);

int nxt_syscall_dispatch(nxt_syscall_req_t *req);

/* Security hook (expand later) */
int nxt_syscall_validate(nxt_syscall_req_t *req);

#endif