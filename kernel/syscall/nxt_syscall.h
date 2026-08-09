#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "nxt_syscall_status.h"
#include "nxt_timer.h"
#include "nxt_event_flags.h"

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

#define NXT_SYSCALL_FLAG_NONE             (0U)
#define NXT_SYSCALL_FLAG_BOOTSTRAP        (1U << 0)
#define NXT_SYSCALL_FLAG_USER_CALLABLE    (1U << 1)
#define NXT_SYSCALL_FLAG_KERNEL_ONLY      (1U << 2)

/* =========================================================
 * SYSCALL PERMISSION FLAGS
 * =========================================================
 *
 * Each task can have a permission bitmap.
 *
 * The syscall entry defines the required permission.
 *
 * =========================================================
 */
#define NXT_PERM_NONE          (0U)

#define NXT_PERM_TASK_DELAY            (1U << 0)
#define NXT_PERM_TASK_CREATE           (1U << 1)
#define NXT_PERM_TASK_DELETE           (1U << 2)
#define NXT_PERM_TASK_CONTROL          (1U << 3)
#define NXT_PERM_SYSTEM                (1U << 4)
#define NXT_PERM_TASK_SUSPEND          (1U << 5)
#define NXT_PERM_TASK_RESUME           (1U << 6)
#define NXT_PERM_MUTEX_CREATE          (1U << 7)
#define NXT_PERM_MUTEX_LOCK            (1U << 8)
#define NXT_PERM_MUTEX_UNLOCK          (1U << 9)
#define NXT_PERM_TIMER_CREATE          (1U << 10)
#define NXT_PERM_TIMER_DELETE          (1U << 11)
#define NXT_PERM_TIMER_START           (1U << 12)
#define NXT_PERM_TIMER_RESTART         (1U << 13)
#define NXT_PERM_TIMER_STOP            (1U << 14)
#define NXT_PERM_TIMER_CHANGE_PERIOD   (1U << 15)
#define NXT_PERM_TIMER_QUERY           (1U << 16)
#define NXT_PERM_EVENT_FLAGS_CREATE    (1U << 17)
#define NXT_PERM_EVENT_FLAGS_SET       (1U << 18)
#define NXT_PERM_EVENT_FLAGS_CLEAR     (1U << 19)
#define NXT_PERM_EVENT_FLAGS_QUERY     (1U << 20)
#define NXT_PERM_EVENT_FLAGS_WAIT      (1U << 21)


#define NXT_PERM_ALL                    \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_CREATE           |   \
     NXT_PERM_TASK_DELETE           |   \
     NXT_PERM_TASK_CONTROL          |   \
     NXT_PERM_SYSTEM                |   \
     NXT_PERM_TASK_SUSPEND          |   \
     NXT_PERM_TASK_RESUME           |   \
     NXT_PERM_MUTEX_CREATE          |   \
     NXT_PERM_MUTEX_LOCK            |   \
     NXT_PERM_MUTEX_UNLOCK          |   \
     NXT_PERM_TIMER_CREATE          |   \
     NXT_PERM_TIMER_START           |   \
     NXT_PERM_TIMER_RESTART         |   \
     NXT_PERM_TIMER_STOP            |   \
     NXT_PERM_TIMER_DELETE          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT)         

#define NXT_PERM_USER_TASK              \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_DELETE           |   \
     NXT_PERM_TASK_SUSPEND          |   \
     NXT_PERM_TASK_RESUME           |   \
     NXT_PERM_MUTEX_CREATE          |   \
     NXT_PERM_MUTEX_LOCK            |   \
     NXT_PERM_MUTEX_UNLOCK          |   \
     NXT_PERM_TIMER_CREATE          |   \
     NXT_PERM_TIMER_START           |   \
     NXT_PERM_TIMER_RESTART         |   \
     NXT_PERM_TIMER_STOP            |   \
     NXT_PERM_TIMER_DELETE          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT)     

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

    /* -------------------------
     * Mutex
     * ------------------------- */
    NXT_SYSCALL_MUTEX_CREATE,
    NXT_SYSCALL_MUTEX_LOCK,
    NXT_SYSCALL_MUTEX_UNLOCK,

    /* -------------------------
     * SW Timer
     * ------------------------- */
    NXT_SYSCALL_TIMER_CREATE,
    NXT_SYSCALL_TIMER_DELETE,
    NXT_SYSCALL_TIMER_START,
    NXT_SYSCALL_TIMER_RESTART,
    NXT_SYSCALL_TIMER_STOP,
    NXT_SYSCALL_TIMER_CHANGE_PERIOD,
    NXT_SYSCALL_TIMER_GET_STATUS,
    NXT_SYSCALL_TIMER_GET_REMAINING,

    /* -------------------------
     * Event Flags
     * ------------------------- */
    NXT_SYSCALL_EVENT_FLAGS_CREATE,
    NXT_SYSCALL_EVENT_FLAGS_SET,
    NXT_SYSCALL_EVENT_FLAGS_CLEAR,
    NXT_SYSCALL_EVENT_FLAGS_WAIT,
    NXT_SYSCALL_EVENT_FLAGS_GET,

    NXT_SYSCALL_MAX,

} nxt_syscall_id_t;

/* =========================================================
 * SYSCALL PRIVILEGE LEVEL
 * =========================================================
 * Lower value = less privilege
 *
 * USER:    Normal application/task context.
 * KERNEL:  Kernel-only operation.
 * =========================================================
 */
typedef enum
{
    NXT_PRIV_USER   = 0,
    NXT_PRIV_KERNEL = 1
} nxt_syscall_privilege_t;

typedef enum
{
    NXT_SYSCALL_STATE_DONE = 0,
    NXT_SYSCALL_STATE_BLOCKED
} nxt_syscall_state_t;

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
    nxt_syscall_state_t state;
    union {
        struct {
            uint32_t a;
            uint32_t b;
            uint32_t c;
            uint32_t d;
        } args;

        uint32_t raw[4];
    };

    uint32_t  ret;
    uint32_t  value;
    uint16_t  version;
    uint16_t  size;
    uint32_t  magic;
    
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
    uint8_t  *name;
    void     *stack;
    uint32_t  stack_size_words;
    uint32_t  priority;
    uint32_t  privilege;
    uint32_t  permission;
} nxt_task_create_params_t;


/* =========================================================
 * ABI VALIDATION MAGIC
 * ========================================================= */
#define NXT_SYSCALL_MAGIC   (0x4E585443) /* "NXTC" */
#define NXT_SYSCALL_VERSION 1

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
    uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
    // uint32_t  privilege,
    // uint32_t  permission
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

/* -------------------------
 * Mutex Syscalls
 * ------------------------- */
/**
 * @brief Create and initialize a mutex object.
 *
 * The mutex is initialized in the unlocked state and has no owner.
 *
 * @param  mutex Pointer to the mutex control block.
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex);

/**
 * @brief Acquire a mutex.
 *
 * Attempts to acquire ownership of the specified mutex.
 *
 * @param  mutex    Pointer to the mutex control block.
 * @param  timeout Maximum number of scheduler ticks to wait.
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_mutex_lock(void *mutex, uint32_t timeout);

/**
 * @brief Release a mutex.
 *
 * Releases ownership of the specified mutex.
 * 
 * @param  mutex Pointer to the mutex control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex);

/**
 * @brief Create a software timer.
 *
 * Initializes a timer object but does not start it.
 *
 * @param timer Timer control block.
 * @param mode  One-shot or periodic mode.
 * @param period_tick Timer expiry period in kernel ticks.
 * @param callback Function called when timer expires.
 * @param argument User argument passed to callback.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_create(
    nxt_timer_create_params_t *params );

/**
 * @brief Delete a software timer.
 *
 * Stops the timer and invalidates the timer object.
 *
 * @param timer control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_delete(nxt_timer_t  *timer);

/**
 * @brief Start a software timer.
 *
 * @param timer Timer control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_start(nxt_timer_t  *timer);

/**
 * @brief Stop a running timer.
 *
 * @param timer Timer control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_stop(nxt_timer_t  *timer);

/**
 * @brief Restart timer.
 *
 * Stops and starts timer again.
 *
 * @param timer Timer control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_restart(nxt_timer_t  *timer);

/**
 * @brief Change timer period.
 *
 * If timer is running, it is restarted using
 * the new period.
 *
 * @param timer Timer control block.
 * @param period_tick New period.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_change_period(nxt_timer_t  *timer, uint32_t period_tick);

/**
 * @brief Get timer state.
 *
 * @param timer Timer control block. 
 * @param state Output timer state.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_get_state(
    nxt_timer_t  *timer, 
    nxt_timer_state_t *state);

/**
 * @brief Get remaining ticks.
 *
 * @param timer Timer control block. 
 * @param remaining Output remaining ticks.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining );

/**
 * @brief Create event flags object.
 * Initializes an event flags control block.
 *
 * @param event Event flags control block.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_event_flags_create(
    nxt_event_flags_t *event);


/**
 * @brief Set event flags.
 *
 * Sets one or more event bits. Tasks waiting on
 * matching conditions may be released.
 *
 * @param event Event flags control block.
 * @param flags Bits to set.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_event_flags_set(
    nxt_event_flags_t *event,
    uint32_t flags);

/**
 * @brief Clear event flags.
 *
 * Clears one or more event bits.
 *
 * @param event Event flags control block.
 * @param flags Bits to clear.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_event_flags_clear(
    nxt_event_flags_t *event,
    uint32_t flags);


/**
 * @brief Wait for event flags.
 *
 * Blocks the calling task until the requested
 * event condition is satisfied or timeout occurs.
 *
 * @param event Event flags control block.
 * @param flags Requested event bits.
 * @param option Wait options.
 *               WAIT_ANY / WAIT_ALL /
 *               AUTO_CLEAR
 * @param timeout Timeout in ticks.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_event_flags_wait(
    nxt_event_flags_t *event,
    uint32_t flags,
    uint32_t option,
    uint32_t timeout);


/**
 * @brief Get current event flags.
 *
 * Reads current event bit state.
 *
 * @param event Event flags control block.
 * @param flags Output event flags.
 *
 * @return syscall status
 */
nxt_syscall_status_t nxt_syscall_event_flags_get(
    nxt_event_flags_t *event,
    uint32_t *flags);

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

#ifdef __cplusplus
}
#endif

#endif /* NXT_SYSCALL_H */