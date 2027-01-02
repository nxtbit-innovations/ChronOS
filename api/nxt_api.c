/******************************************************************************
 * @file    nxt_api.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   NxtCore-SRT user-space RTOS API implementation.
 *
 * @details
 * This file implements the public user-space API for NxtCore-SRT. It provides
 * the user entry points for operating-system lifecycle, scheduler, task,
 * mutex, timer, and event-flags services.
 *
 * The implementation is intentionally thin:
 * - Lifecycle functions call the kernel bootstrap routines directly.
 * - Implemented services forward requests to the syscall abstraction layer.
 * - Typed syscall wrappers own ABI packing, SVC entry and output extraction.
 * - nxt_test() exercises the validated diagnostic syscall.
 *
 * @note Status-returning wrappers preserve the status produced by the syscall
 *       layer; they do not translate kernel status values.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

/*==============================================================================
 *                          PUBLIC FUNCTIONS
 *============================================================================*/

/* Kernel lifecycle initialization is performed directly, before user-task
 * syscall context exists. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_os_init(void)
{
    if (nxt_kernel_get_state() != NXT_KERNEL_STOPPED) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }
    nxt_kernel_init();
    return nxt_kernel_get_state() == NXT_KERNEL_INITIALIZED ? NXT_KERNEL_OK : NXT_KERNEL_ERR;
}

/* Scheduler startup enters the kernel directly and performs its own bootstrap
 * SVC after validating the lifecycle state. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_os_start(void)
{
    if (nxt_kernel_get_state() != NXT_KERNEL_INITIALIZED) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }
    nxt_kernel_start();
    return NXT_KERNEL_ERR;
}


/* Exercise the normal validated syscall path. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_test(
    uint32_t a,
    uint32_t b
)
{
    return nxt_syscall_test(a, b);
}


/* Forward the request without translating the syscall result. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_yield(void)
{
    return nxt_syscall_yield();
}


/* The value named ms is forwarded unchanged; the kernel treats it as ticks. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_delay(
    uint32_t ms
)
{
    return nxt_syscall_delay(ms);
}


/* The syscall layer builds the task-creation ABI block and assigns the public
 * user privilege and permission set. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    const uint8_t *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
)
{
    return nxt_syscall_task_create(
        tcb,
        entry,
        arg,
        name,
        stack,
        stack_size_words,
        priority
    );
}


/* Request deletion of the supplied task through the syscall layer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_destroy(
    void *tcb
)
{
    return nxt_syscall_task_destroy(tcb);
}


/* Task-state validation and scheduler interaction occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_suspend(
    void *tcb
)
{
    return nxt_syscall_task_suspend(tcb);
}


/* Task-state validation and any preemption decision occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_resume(
    void *tcb
)
{
    return nxt_syscall_task_resume(tcb);
}

/* Mutex initialization and object registration occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_create(
    void *mutex
)
{
    return nxt_syscall_mutex_create(mutex);
}

/* Blocking, timeout setup, and recursive ownership are handled by the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_lock(
    void *mutex,
    uint32_t timeout
)
{
    return nxt_syscall_mutex_lock(mutex, timeout);
}

/* Ownership validation and waiter handoff are handled by the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_unlock(
    void *mutex
)
{
    return nxt_syscall_mutex_unlock(mutex);
}

/* Timer parameter packing belongs to the dedicated syscall wrapper. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_create(
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument
)
{
    return nxt_syscall_timer_create(
        timer,
        mode,
        period_tick,
        callback,
        argument
    );
}

/* Timer deletion is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_destroy(
    nxt_timer_t *timer
)
{
    return nxt_syscall_timer_destroy(timer);
}

/* Timer start is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_start(
    nxt_timer_t *timer
)
{
    return nxt_syscall_timer_start(timer);
}

/* Timer stop is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_stop(
    nxt_timer_t *timer
)
{
    return nxt_syscall_timer_stop(timer);
}

/* Timer restart is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_restart(
    nxt_timer_t *timer
)
{
    return nxt_syscall_timer_restart(timer);
}

/* Period validation and a possible active-timer restart occur in the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_change_period(
    nxt_timer_t *timer,
    uint32_t period_tick
)
{
    return nxt_syscall_timer_change_period(
                timer,
                period_tick);
}

/* The syscall wrapper copies the returned value through state. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_state(
    nxt_timer_t *timer,
    nxt_timer_state_t *state
)
{
    return nxt_syscall_timer_get_state(
                timer,
                state);
}

/* The syscall wrapper copies the returned tick count through remaining. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining
)
{
    return nxt_syscall_timer_get_remaining(
                timer,
                remaining);
}

/* Event object initialization and registration occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_create(
    nxt_event_flags_t *event
)
{
    return nxt_syscall_event_flags_create(
                event);
}


/* Waiter evaluation, wakeup, and scheduling occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_set(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags
)
{
    return nxt_syscall_event_flags_set(
                event,
                flags);
}


/* The kernel performs the read-modify-write inside its critical section. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_clear(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags
)
{
    return nxt_syscall_event_flags_clear(
                event,
                flags);
}


/* The kernel owns condition evaluation, blocking, timeout, and wakeup. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_wait(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags,
    uint32_t option,
    uint32_t timeout
)
{
    return nxt_syscall_event_flags_wait(
                event,
                flags,
                option,
                timeout);
}


/* The syscall wrapper copies the returned snapshot when flags is non-NULL. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_get(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t *flags
)
{
    return nxt_syscall_event_flags_get(
                event,
                flags);
}


/* Return the wrapping kernel tick through the validated query service. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_get_tick(
    uint32_t *tick
)
{
    return nxt_syscall_get_tick(tick);
}

/* Cancel pending waits before unregistering the event-flags object. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_destroy(
    nxt_event_flags_t *event
)
{
    return nxt_syscall_event_flags_destroy(event);
}


/*==============================================================================
 *                                SEMAPHORE API
 *============================================================================*/

/* Initialize and register a counting semaphore through the syscall layer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_create(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
)
{
    return nxt_syscall_semaphore_create(
        sem,
        initial_count,
        max_count,
        privilege,
        permission,
        flags
    );
}

/* Take one semaphore token. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout
)
{
    return nxt_syscall_semaphore_take(
        sem,
        timeout
    );
}

/* Give one semaphore token. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_give(
    nxt_semaphore_t *sem
)
{
    return nxt_syscall_semaphore_give(
        sem
    );
}

/* Get current semaphore count. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
)
{
    return nxt_syscall_semaphore_get_count(
        sem,
        count
    );
}

/* Get semaphore maximum count. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count
)
{
    return nxt_syscall_semaphore_get_max_count(
        sem,
        max_count
    );
}

/* Reset semaphore count to zero. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_reset(
    nxt_semaphore_t *sem
)
{
    return nxt_syscall_semaphore_reset(
        sem
    );
}

/* Destroys an unused semaphore object. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_destroy(
    nxt_semaphore_t *sem
)
{
    return nxt_syscall_semaphore_destroy(
        sem
    );
}

/* Return the number of tasks currently waiting. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_semaphore_get_waiter_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
)
{
    return nxt_syscall_semaphore_get_waiter_count(
        sem,
        count
    );
}

/* Create the binary specialization through its typed syscall wrapper. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_binary_semaphore_create(
    nxt_semaphore_t *sem,
    bool initial_state,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
)
{
    return nxt_syscall_binary_semaphore_create(
        sem,
        initial_state,
        privilege,
        permission,
        flags
    );
}


/*==============================================================================
 *                                  QUEUE API
 *============================================================================*/

/* Initialize and register a queue over caller-owned storage. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count
)
{
    return nxt_syscall_queue_create(
        queue,
        buffer,
        item_size,
        item_count
    );
}

/* Unregisters and invalidates a queue object. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_destroy(
    nxt_queue_t *queue
)
{
    return nxt_syscall_queue_destroy(
        queue
    );
}

/* Copies one fixed-size item to the FIFO tail. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout
)
{
    return nxt_syscall_queue_send(
        queue,
        item,
        timeout
    );
}

/* Removes the FIFO head and copies it to caller storage. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout
)
{
    return nxt_syscall_queue_receive(
        queue,
        item,
        timeout
    );
}

/* Copies the FIFO head without removing it. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_peek(
    const nxt_queue_t *queue,
    void *item
)
{
    return nxt_syscall_queue_peek(
        queue,
        item
    );
}

/* Makes the queue empty by resetting its ring indices. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_reset(
    nxt_queue_t *queue
)
{
    return nxt_syscall_queue_reset(
        queue
    );
}

/* Get current queue item count. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_get_count(
    const nxt_queue_t *queue,
    uint32_t *count
)
{
    return nxt_syscall_queue_get_count(
        queue,
        count
    );
}

/* Get number of free queue entries. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_get_free(
    const nxt_queue_t *queue,
    uint32_t *free_slots
)
{
    return nxt_syscall_queue_get_free(
        queue,
        free_slots
    );
}

/* Check whether queue is empty. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_is_empty(
    const nxt_queue_t *queue,
    bool *result
)
{
    return nxt_syscall_queue_is_empty(
        queue,
        result
    );
}

/* Check whether queue is full. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_is_full(
    const nxt_queue_t *queue,
    bool *result
)
{
    return nxt_syscall_queue_is_full(
        queue,
        result
    );
}

/* Get queue runtime statistics. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_queue_get_stats(
    const nxt_queue_t *queue,
    nxt_queue_stats_t *stats
)
{
    return nxt_syscall_queue_get_stats(
        queue,
        stats
    );
}

/*==============================================================================
 *                                 MAILBOX API
 *============================================================================*/

/* Initialize and register a single-slot mailbox. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_create(
    nxt_mailbox_t *mailbox,
    void *buffer,
    uint32_t size
)
{
    return nxt_syscall_mailbox_create(
        mailbox,
        buffer,
        size
    );
}

/* Copies a message into the mailbox, overwriting any unread message. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_send(
    nxt_mailbox_t *mailbox,
    const void *message,
    uint32_t timeout
)
{
    return nxt_syscall_mailbox_send(
        mailbox,
        message,
        timeout
    );
}

/* Copies and consumes the current mailbox message. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_receive(
    nxt_mailbox_t *mailbox,
    void *message,
    uint32_t timeout
)
{
    return nxt_syscall_mailbox_receive(
        mailbox,
        message,
        timeout
    );
}

/* Copies the current message without consuming it. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_peek(
    nxt_mailbox_t *mailbox,
    void *message
)
{
    return nxt_syscall_mailbox_peek(
        mailbox,
        message
    );
}

/* Marks a mailbox empty and zeroes its backing storage. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_clear(
    nxt_mailbox_t *mailbox
)
{
    return nxt_syscall_mailbox_clear(
        mailbox
    );
}

/* Returns the mailbox's current slot state. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_get_state(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_state_t *state
)
{
    return nxt_syscall_mailbox_get_state(
        mailbox,
        state
    );
}

/* Copies the mailbox statistics to the caller-provided destination. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mailbox_get_stats(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_stats_t *stats
)
{
    return nxt_syscall_mailbox_get_stats(
        mailbox,
        stats
    );
}

/*==============================================================================
 *                              STREAM BUFFER API
 *============================================================================*/

/* Initialize and register an empty byte stream. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_create(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
)
{
    return nxt_syscall_stream_buffer_create(
        stream,
        storage,
        storage_size
    );
}

/* Reset a stream buffer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_reset(
    nxt_stream_buffer_t *stream
)
{
    return nxt_syscall_stream_buffer_reset(
        stream
    );
}

/* Send bytes into a stream buffer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
)
{
    return nxt_syscall_stream_buffer_send(
        stream,
        data,
        size,
        timeout,
        transferred
    );
}

/* Receive bytes from a stream buffer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
)
{
    return nxt_syscall_stream_buffer_receive(
        stream,
        data,
        size,
        timeout,
        transferred
    );
}

/* Return the number of bytes currently available. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream,
    size_t *bytes
)
{
    return nxt_syscall_stream_buffer_bytes_available(
        stream,
        bytes
    );
}

/* Return the number of free bytes. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream,
    size_t *space
)
{
    return nxt_syscall_stream_buffer_space_available(
        stream,
        space
    );
}

/* Return the total capacity. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream,
    size_t *capacity
)
{
    return nxt_syscall_stream_buffer_capacity(
        stream,
        capacity
    );
}

/* Check whether the stream buffer is empty. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream,
    bool *result
)
{
    return nxt_syscall_stream_buffer_is_empty(
        stream,
        result
    );
}

/* Check whether the stream buffer is full. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream,
    bool *result
)
{
    return nxt_syscall_stream_buffer_is_full(
        stream,
        result
    );
}

/*==============================================================================
 *                               MEMORY POOL API
 *============================================================================*/

/* Initialize and register a fixed-size memory pool. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size
)
{
    return nxt_syscall_mempool_create(
        pool,
        memory,
        block_count,
        block_size
    );
}

/* Destroy a memory pool. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_destroy(
    nxt_mempool_t *pool
)
{
    return nxt_syscall_mempool_destroy(
        pool
    );
}

/* Allocate one block. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout
)
{
    return nxt_syscall_mempool_alloc(
        pool,
        block,
        timeout
    );
}

/* Return a block to the pool. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_free(
    nxt_mempool_t *pool,
    void *block
)
{
    return nxt_syscall_mempool_free(
        pool,
        block
    );
}

/* Reset a memory pool. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_reset(
    nxt_mempool_t *pool
)
{
    return nxt_syscall_mempool_reset(
        pool
    );
}

/* Get runtime statistics. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats
)
{
    return nxt_syscall_mempool_get_stats(
        pool,
        stats
    );
}

/* Get block size. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_get_block_size(
    const nxt_mempool_t *pool,
    uint32_t *block_size
)
{
    return nxt_syscall_mempool_get_block_size(
        pool,
        block_size
    );
}

/* Get block count. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_get_block_count(
    const nxt_mempool_t *pool,
    uint32_t *block_count
)
{
    return nxt_syscall_mempool_get_block_count(
        pool,
        block_count
    );
}

/* Get number of free blocks. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_get_free_blocks(
    const nxt_mempool_t *pool,
    uint32_t *free_blocks
)
{
    return nxt_syscall_mempool_get_free_blocks(
        pool,
        free_blocks
    );
}

/* Get number of used blocks. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_get_used_blocks(
    const nxt_mempool_t *pool,
    uint32_t *used_blocks
)
{
    return nxt_syscall_mempool_get_used_blocks(
        pool,
        used_blocks
    );
}

/* Check whether pool is empty. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_is_empty(
    const nxt_mempool_t *pool,
    bool *result
)
{
    return nxt_syscall_mempool_is_empty(
        pool,
        result
    );
}

/* Check whether pool is full. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mempool_is_full(
    const nxt_mempool_t *pool,
    bool *result
)
{
    return nxt_syscall_mempool_is_full(
        pool,
        result
    );
}

/*==============================================================================
 *                              CPU STATISTICS API
 *============================================================================*/

/*
 * Obtain the existing system CPU accounting snapshot through SVC.
 * stats: Destination snapshot, written only on success.
 * Returns: Kernel completion or validation status.
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_get_cpu_stats(
    nxt_system_cpu_stats_t *stats
)
{
    return nxt_syscall_get_cpu_stats(
        stats
    );
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
