/**
 * ============================================================================
 * @file    nxt_scheduler.h
 * @brief   NxtCore-SRT Scheduler Interface
 * ============================================================================
 *
 * This file defines the scheduler interface for NxtCore-SRT.
 *
 * Scheduler responsibilities:
 *
 *  - Select next runnable task
 *  - Maintain task states
 *  - Manage ready queues
 *  - Manage delayed tasks
 *  - Trigger context switching
 *  - Integrate CPU statistics
 *  - Integrate debug tracing
 *  - Provide future SMP support
 *
 * The scheduler DOES NOT:
 *
 *  - Save/restore CPU registers
 *  - Handle architecture specific context switching
 *
 * Context switching is implemented in:
 *
 *      nxt_port.c
 *
 * ============================================================================
 */

#ifndef NXT_SCHEDULER_H
#define NXT_SCHEDULER_H


#ifdef __cplusplus
extern "C" {
#endif


#include <stdint.h>
#include <stdbool.h>


#include "nxt_kernel_status.h"
#include "nxt_tcb.h"
#include "nxt_list.h"
#include "nxt_config_internal.h"

/* ============================================================================
 * CONFIGURATION
 * ============================================================================ */
#ifndef NXT_CONFIG_MAX_PRIORITY
#define NXT_CONFIG_MAX_PRIORITY    32
#endif

#define NXT_MAX_PRIORITY           NXT_CONFIG_MAX_PRIORITY

/* Convert list node pointer to parent structure */
#define NXT_CONTAINER_OF(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

/* ============================================================================
 * Scheduler State
 * ============================================================================ */
typedef enum
{
    NXT_SCHEDULER_INITIALIZED = 0,
    NXT_SCHEDULER_STARTED,
    NXT_SCHEDULER_RUNNING,
    NXT_SCHEDULER_STOPPED,
} nxt_scheduler_state_t;

/* ============================================================================
 * Scheduler Control Block
 * ============================================================================*/
typedef struct
{
    /* Scheduler state */
    nxt_scheduler_state_t state;

    /* Currently running task */
    nxt_tcb_t *current_tcb;

    /* Pending context switch task */
    nxt_tcb_t *next_tcb;

    /* Kernel idle task */
    nxt_tcb_t *idle_tcb;

    /* Ready task bitmap */
    uint32_t ready_bitmap;

    /* Ready task list */
    nxt_list_t ready_list[NXT_MAX_PRIORITY];

    /* Delayed task list */
    nxt_list_t delayed_list;

    /* Suspended task list */
    nxt_list_t suspended_list;

    /* Kernel object wait timeout list */
    nxt_list_t timeout_list;

} nxt_scheduler_control_t;


/* ============================================================================
 * Scheduler APIs
 * ============================================================================*/
/**
 * @brief Initialize the scheduler.
 *
 * This function initializes scheduler resources,
 * including task queues and scheduler state.
 */
void nxt_scheduler_init(void);


/**
 * @brief Start the scheduler.
 *
 * This function starts task execution and performs
 * the first context switch.
 */
void nxt_scheduler_start(void);


/**
 * @brief Perform scheduler decision.
 *
 * This function checks the current task and
 * selects the next task for execution.
 */
void nxt_scheduler_schedule(void);


/* ============================================================================
 * Scheduler Task APIS
 * ============================================================================*/
/**
 * @brief Add a task to the ready queue.
 *
 * The task is inserted into the queue according
 * to its priority.
 *
 * @param tcb Task control block.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_scheduler_add_task(nxt_tcb_t *tcb);


/**
 * @brief Remove a task from scheduler.
 *
 * Removes the task from all scheduler lists.
 *
 * @param tcb Task control block.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_scheduler_remove_task(nxt_tcb_t *tcb);


/**
 * @brief Suspend a task.
 *
 * Moves task to suspended list.
 *
 * @param tcb Task control block.
 *
 * @return Kernel status.
 */
void nxt_scheduler_suspend_task(nxt_tcb_t *tcb);


/**
 * @brief Resume suspended task.
 *
 * Moves task back to ready list.
 *
 * @param tcb Task control block.
 *
 * @return Kernel status.
 */
void nxt_scheduler_resume_task(nxt_tcb_t *tcb);

/**
 * @brief Block a task until wake tick.
 *
 * The task is moved from ready list
 * to delay list.
 *
 * @param tcb Task control block.
 * @param wake_tick Wakeup tick value.
 *
 * @return Kernel status.
 */
void nxt_scheduler_delay_current_task(uint32_t wake_ticks);


/**
 * @brief Update delayed tasks.
 *
 * Wakes tasks whose timeout expired.
 *
 * @param cur_tick Current system tick.
 */
void nxt_scheduler_update_delays(uint32_t cur_tick);

/**
 * @brief Insert into timeout list
 *
 * Insert task into timeout list
 *
 * @param tcb Task control block.
 */
void nxt_scheduler_timeout_insert(nxt_tcb_t *task);

/**
 * @brief Remove from timeout list
 *
 * Remove task from timeout list
 *
 * @param tcb Task control block.
 */
void nxt_scheduler_timeout_remove(nxt_tcb_t *task);

/**
 * @brief Update timeout tasks.
 *
 * Wakes tasks whose timeout expired.
 *
 * @param cur_tick Current system tick.
 */
void nxt_scheduler_update_timeout(uint32_t cur_tick);

/**
 * @brief Get current running task.
 *
 * @return Current task control block.
 */
nxt_tcb_t* nxt_scheduler_get_current(void);

/**
 * @brief Get ready task list
 *
 * @return Ready task list for the priority
 */
nxt_list_t *nxt_scheduler_get_ready_queue(uint32_t priority);

/**
 * @brief Select highest priority task.
 *
 * @return Selected task.
 */
nxt_tcb_t *nxt_scheduler_pick_highest_ready(void);


/**
 * @brief Select next task using round robin.
 *
 * @return Selected task.
 */
nxt_tcb_t *nxt_scheduler_pick_round_robin(void);


/**
 * @brief Select task using priority round robin.
 *
 * @return Selected task.
 */
nxt_tcb_t *nxt_scheduler_pick_priority_rr(void);


/**
 * @brief Update task time slice.
 *
 * Handles round robin time expiration.
 */
void nxt_scheduler_update_time_slice(void);


/**
 * @brief Check scheduler status.
 *
 * @return true if scheduler is running.
 */
bool nxt_scheduler_is_running(void);


/**
 * @brief Trigger context switch.
 *
 * Requests architecture specific switch.
 */
void nxt_trigger_context_switch(void);


/**
 * @brief Task yield.
 *
 * Yeild a task upon a request
 */
void nxt_task_yield(void);


/**
 * @brief Rotate current priority task
 *
 * Rotate a same priority task
 */
void nxt_scheduler_rotate_current_priority(void);

/**
 * @brief Block current task
 *
 * Using in mutex and other sync objects
 */
void nxt_scheduler_block_current(void);

/**
 * @brief Ready a task
 *
 * Using in mutex and other sync objects
 */
void nxt_scheduler_ready_task( nxt_tcb_t *task);


#ifdef __cplusplus
}
#endif

#endif
