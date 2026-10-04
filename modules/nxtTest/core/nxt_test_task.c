/******************************************************************************
 * @file    nxt_test_task.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Test task manager implementation.
 *
 * @details
 * Provides static task allocation for RTOS kernel tests.
 *
 * Features:
 *  - Static TCB pool
 *  - Static stack pool
 *  - Automatic task allocation
 *  - Task completion tracking
 *  - Task statistics
 *  - No dynamic memory usage
 *
 * @note Each kernel task starts through a wrapper that records completion if
 *       the user entry returns, then delays forever.
 *
 * @warning Pool reset does not delete or suspend kernel tasks. Reusing a slot
 *          while its previous task remains scheduled can corrupt its TCB or
 *          stack and violates the manager's ownership assumptions.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_test_task.h"

#include <string.h>


/*=============================================================================
 * Internal Structures
 *===========================================================================*/


/**
 * @brief Internal task slot.
 *
 * Each slot owns:
 *  - One TCB
 *  - One stack
 *  - Runtime state
 */
typedef struct
{
    bool allocated; /**< Slot has been assigned to a kernel task. */

    bool finished; /**< Test entry reported completion. */

    nxt_test_task_state_t state; /**< Framework bookkeeping state. */

    /** Kernel-owned task control block stored in the slot. */
    nxt_tcb_t tcb;

    /** Word-addressed static stack passed to nxt_task_create(). */
    uint32_t stack[NXT_TEST_TASK_STACK_SIZE];

    nxt_test_task_entry_t entry; /**< User entry called by the wrapper. */

    void *argument; /**< Opaque user entry argument. */

} nxt_test_task_slot_t;


/*=============================================================================
 * Internal Context
 *===========================================================================*/

/*
 * Test task pool
 */
/** @brief Fixed storage for all test TCBs, stacks, and wrapper metadata. */
static nxt_test_task_slot_t
g_test_task_pool[NXT_TEST_MAX_TASKS];


/*
 * Runtime statistics
 */
/** @brief Manager counters cleared by initialization and reset. */
static nxt_test_task_stats_t
g_test_task_stats;



/*=============================================================================
 * Internal Helpers
 *===========================================================================*/


/**
 * @brief Find the first slot whose allocated flag is clear.
 *
 * @return Zero-based slot index, or -1 when the pool is full.
 */
static int32_t nxt_test_task_allocate_slot(void) {
    uint32_t i;

    for(i = 0; i < NXT_TEST_MAX_TASKS; i++) {
        if(g_test_task_pool[i].allocated == false) {
            return (int32_t)i;
        }
    }

    return -1;
}


/**
 * @brief Task wrapper.
 *
 * All test tasks execute through this wrapper.
 *
 * Responsibilities:
 *  - Call user entry function
 *  - Mark task completed
 *  - Keep task alive
 *
 * @param[in] argument Internal nxt_test_task_slot_t pointer.
 *
 * @warning A NULL wrapper argument traps the task in an infinite delay loop.
 */
static void
nxt_test_task_wrapper(void *argument)
{
    nxt_test_task_slot_t *task;


    task = (nxt_test_task_slot_t *)argument;
    if(task == NULL) {
        while(1) {
            nxt_delay(1000);
        }
    }

    task->state = NXT_TEST_TASK_RUNNING;

    /* Execute user test task */
    task->entry(task->argument);

    /* Mark task completed */
    task->finished = true;

    task->state = NXT_TEST_TASK_FINISHED;


    /*
     * Tasks cannot exit yet because
     * task delete is not implemented.
     *
     * Keep task blocked forever.
     */
    while(1)
    {
        nxt_delay(1000);
    }
}

/*=============================================================================
 * Public API
 *===========================================================================*/
/* Clear all pool storage and statistics. No kernel task deletion occurs. */
void
nxt_test_task_init(void)
{
    memset(g_test_task_pool, 0, sizeof(g_test_task_pool));

    memset(&g_test_task_stats, 0, sizeof(g_test_task_stats));
}


/* Release bookkeeping slots and counters without touching scheduler state or
 * clearing TCB/stack/entry storage. */
void
nxt_test_task_reset(void)
{
    uint32_t i;

    for(i = 0; i < NXT_TEST_MAX_TASKS; i++) {
        g_test_task_pool[i].allocated = false;
        g_test_task_pool[i].finished  = false;
        g_test_task_pool[i].state =
                NXT_TEST_TASK_UNUSED;
    }

    memset(&g_test_task_stats, 0, sizeof(g_test_task_stats));
}

/* Keep a completed task schedulable but blocked in repeated 1000-tick delays. */
void nxt_test_task_idle(void)
{
    while (1)
    {
        /* Give CPU time to other tasks. */
        nxt_delay(1000);
    }
}

/* Reserve a slot before kernel creation, roll the complete slot back on
 * failure, and update allocation/active/peak statistics on success. */
nxt_kernel_status_t
nxt_test_task_create(
        nxt_test_task_handle_t *handle,
        nxt_test_task_entry_t entry,
        void *argument,
        uint8_t priority)
{
    int32_t slot;

    if(handle == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if(entry == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    slot = nxt_test_task_allocate_slot();
    if(slot < 0) {
        return NXT_KERNEL_NO_RESOURCE;
    }

    nxt_test_task_slot_t *task = &g_test_task_pool[slot];

    task->allocated = true;
    task->finished = false;
    task->state =
        NXT_TEST_TASK_READY;


    task->entry = entry;
    task->argument = argument;


    /*
     * Create actual kernel task.
     *
     * Wrapper receives internal task object.
     */
    nxt_kernel_status_t status;


    status =
    nxt_task_create(
            &task->tcb,
            nxt_test_task_wrapper,
            task,
            (uint8_t*)"Task",
            task->stack,
            NXT_TEST_TASK_STACK_SIZE,
            priority);


    if(status != NXT_KERNEL_OK) {
        memset(task, 0, sizeof(*task));
        return status;
    }

    handle->slot = (uint32_t)slot;

    /* Update statistics */
    g_test_task_stats.allocated++;
    g_test_task_stats.active++;

    if(g_test_task_stats.active >
       g_test_task_stats.peak) {
        g_test_task_stats.peak =
            g_test_task_stats.active;
    }

    return NXT_KERNEL_OK;
}


/* Mark completion for any in-range handle; allocation and statistics are not
 * consulted or updated. */
void
nxt_test_task_finish(
        nxt_test_task_handle_t *handle)
{
    if(handle == NULL) {
        return;
    }

    if(handle->slot >= NXT_TEST_MAX_TASKS) {
        return;
    }

    nxt_test_task_slot_t *task =
        &g_test_task_pool[handle->slot];

    task->finished = true;
    task->state =
        NXT_TEST_TASK_FINISHED;
}


/* Return a slot's completion flag after pointer/range checks. */
bool
nxt_test_task_is_finished(
        const nxt_test_task_handle_t *handle)
{
    if(handle == NULL) {
        return false;
    }

    if(handle->slot >= NXT_TEST_MAX_TASKS) {
        return false;
    }

    return g_test_task_pool[handle->slot].finished;
}


/* Cooperatively poll allocated slots forever, yielding for one tick whenever
 * at least one completion flag remains clear. */
void
nxt_test_task_wait_all(void)
{
    uint32_t i;

    bool completed;

    while(1)
    {
        completed = true;

        for(i = 0; i < NXT_TEST_MAX_TASKS; i++)
        {
            if(g_test_task_pool[i].allocated &&
               !g_test_task_pool[i].finished)
            {
                completed = false;
                break;
            }
        }

        if(completed) {
            break;
        }

        /* Allow other tasks to run */
        nxt_delay(1);
    }
}


/* Resolve valid slot indices even if their allocated flag is clear. */
nxt_tcb_t *
nxt_test_task_get_tcb(
        const nxt_test_task_handle_t *handle)
{
    if(handle == NULL) {
        return NULL;
    }

    if(handle->slot >= NXT_TEST_MAX_TASKS) {
        return NULL;
    }

    return &g_test_task_pool[handle->slot].tcb;
}



/* Expose live counters through a borrowed read-only pointer. */
const nxt_test_task_stats_t *
nxt_test_task_get_stats(void)
{
    return &g_test_task_stats;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
