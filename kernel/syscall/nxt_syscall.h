#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "nxt_syscall_status.h"

/* =========================================================
 * NXT SYSCALL ABSTRACTION LAYER
 * =========================================================
 *
 * This file defines the SYSTEM CALL INTERFACE between:
 *
 *   USER SPACE  →  KERNEL SPACE
 *
 * It provides:
 * - SVC identifiers (hardware entry points)
 * - Syscall IDs (kernel service selector)
 * - Request ABI structure
 * - User-facing syscall wrappers
 *
 * =========================================================
 */

/* =========================================================
 * SVC NUMBERS (HARDWARE EXCEPTION LEVEL)
 * =========================================================
 *
 * These are executed via the ARM "SVC #imm" instruction.
 * They define which kernel entry path is taken.
 */
typedef enum
{
    NXT_SVC_START_BOOTSTRAP = 0,   /* Start kernel scheduler */
    NXT_SVC_SYSCALL         = 1,   /* Generic syscall dispatcher */
} nxt_svc_number_t;

/* =========================================================
 * SYSCALL IDS (KERNEL SERVICE ROUTING)
 * =========================================================
 *
 * These are decoded inside nxt_syscall_dispatch().
 * They define which kernel service is executed.
 */
typedef enum
{
    /* -------------------------
     * Debug / Test
     * ------------------------- */
    NXT_SYSCALL_TEST = 0,


    /* -------------------------
     * Time / Scheduler
     * ------------------------- */
    NXT_SYSCALL_DELAY,
    NXT_SYSCALL_YIELD,
    NXT_SYSCALL_GET_TICK,


    /* -------------------------
     * Task Management
     * ------------------------- */
    NXT_SYSCALL_TASK_CREATE,
    NXT_SYSCALL_TASK_DELETE,
    NXT_SYSCALL_TASK_SUSPEND,
    NXT_SYSCALL_TASK_RESUME,

} nxt_syscall_id_t;


/* =========================================================
 * SYSCALL REQUEST ABI STRUCTURE
 * =========================================================
 *
 * This structure is passed from USER → KERNEL via SVC.
 *
 * IMPORTANT:
 * - Must remain ABI stable (DO NOT change layout lightly)
 * - Used directly in SVC handler
 */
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

/* =========================================================
 * TASK CREATE PARAM BLOCK
 * =========================================================
 *
 * Used to safely pass structured arguments via syscall.
 */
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
 * ABI VALIDATION MAGIC
 * ========================================================= */
#define NXT_SYSCALL_MAGIC  (0x4E585443) /* "NXTC" */

/* =========================================================
 * USER SPACE SYSCALL API
 * =========================================================
 *
 * These functions are called by applications.
 * They internally trigger SVC instructions.
 */

/* -------------------------
 * Test syscall
 * ------------------------- */
/**
 * @brief Execute test syscall
 *
 * Used to validate syscall mechanism (SVC → dispatcher → kernel).
 *
 * @param a Test parameter 1
 * @param b Test parameter 2
 * @return syscall status result
 */
nxt_syscall_status_t nxt_syscall_test(uint32_t a, uint32_t b);


/* -------------------------
 * Scheduler control
 * ------------------------- */
/**
 * @brief Yield CPU to scheduler
 *
 * Forces context switch to another ready task.
 */
nxt_syscall_status_t nxt_syscall_yield(void);


/**
 * @brief Delay current task
 *
 * Blocks task for specified milliseconds.
 *
 * @param ms Delay duration in milliseconds
 */
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms);

/* -------------------------
 * Task management
 * ------------------------- */
/**
 * @brief Create a new RTOS task
 *
 * @param tcb Task control block
 * @param entry Task entry function
 * @param arg Task argument
 * @param stack Stack memory pointer
 * @param stack_size_words Stack size in words
 * @param priority Task priority
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
);

/**
 * @brief Delete a task
 *
 * @param tcb Task to delete
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_task_delete(void *tcb);

/**
 * @brief Suspend a task
 *
 * @param tcb Task to suspend
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb);

/**
 * @brief Resume a suspended task
 *
 * @param tcb Task to resume
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_task_resume(void *tcb);

/* =========================================================
 * KERNEL BOOTSTRAP (SPECIAL SVC ENTRY ONLY)
 * =========================================================
 *
 * This is NOT a normal syscall.
 * It is used only once during system startup:
 *
 *   - switches CPU into thread mode
 *   - loads first task
 *   - starts scheduler
 * 
 * WARNING: This function never returns.
 */
void nxt_syscall_start_bootstrap(void);

/* =========================================================
 * KERNEL DISPATCHER (INTERNAL ONLY)
 * =========================================================
 *
 * Executes inside SVC handler.
 * Routes syscall requests to kernel services.
 */
/**
 * @brief Main syscall dispatcher (kernel side)
 *
 * Routes syscall requests to kernel services.
 *
 * @param req Syscall request structure
 * @return kernel execution result
 */
int nxt_syscall_dispatch(nxt_syscall_req_t *req);

#ifdef __cplusplus
}
#endif

#endif /* NXT_SYSCALL_H */