#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#include <stdint.h>
#include "nxt_syscall_status.h"

/* =========================
 * SVC Numbers (hardware entry)
 * ========================= */
typedef enum
{
    NXT_SVC_START_BOOTSTRAP = 0,
    NXT_SVC_SYSCALL         = 1,
} nxt_svc_number_t;

/* =========================
 * Syscall IDs (kernal services)
 * ========================= */
typedef enum
{
    NXT_SYSCALL_TEST = 0,
    NXT_SYSCALL_DELAY,

    /* Task management */
    NXT_SYSCALL_TASK_CREATE,
    NXT_SYSCALL_TASK_DELETE,
    NXT_SYSCALL_TASK_SUSPEND,
    NXT_SYSCALL_TASK_RESUME,
    NXT_SYSCALL_YIELD,

    /* Future extensions */
    NXT_SYSCALL_GET_TICK,
} nxt_syscall_id_t;

/* =========================
 * Syscall Request Structure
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

    int32_t  ret;
    uint32_t magic;

} nxt_syscall_req_t;

typedef struct
{
    void     *tcb;
    void    (*entry)(void *);
    void     *arg;
    void     *stack;
    uint32_t  stack_size_words;
    uint32_t  priority;
} nxt_task_create_params_t;

/* =========================================================
 * ABI validation (optional but recommended)
 * ========================================================= */
#define NXT_SYSCALL_MAGIC  (0x4E585443) /* "NXTC" */

/* =========================================================
 * User-space syscall APIs
 * ========================================================= */

/* -------------------------
 * Basic test syscall
 * ------------------------- */
nxt_syscall_status_t nxt_syscall_test(uint32_t a, uint32_t b);

/* -------------------------
 * Scheduler control
 * ------------------------- */
nxt_syscall_status_t nxt_syscall_yield(void);
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms);

/* -------------------------
 * Task management
 * ------------------------- */
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
);

nxt_syscall_status_t nxt_syscall_task_delete(void *tcb);

nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb);

nxt_syscall_status_t nxt_syscall_task_resume(void *tcb);

/* -------------------------
 * Kernel bootstrap (SVC only)
 * ------------------------- */
void nxt_syscall_start_bootstrap(void);

/* =========================================================
 * Internal syscall dispatcher (kernel side)
 * ========================================================= */
int nxt_syscall_dispatch(nxt_syscall_req_t *req);

#endif