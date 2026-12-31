/******************************************************************************
 * @file    regression.c
 * @author  NxtCore-SRT
 * @date    2026-12-06
 * @version 1.0.0
 * @brief   Kernel correctness regression tests.
 *
 * @details
 * Exercises object lifecycle, timeout handling, IPC, synchronization and CPU
 * accounting using the real kernel backends with simulated platform hooks.
 *
 * @note
 * SVC, PendSV and interrupt timing still require target hardware validation.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

/*==============================================================================
 *                                   INCLUDES
 *============================================================================*/

#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_api.h"
#include "nxt_panic.h"
#include "nxt_syscall_priv.h"
#include "nxt_mutex.h"
#include "nxt_event_flags.h"
#include "nxt_idle_task.h"
#include "stm32f401xe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/*==============================================================================
 *                               TEST ASSERTIONS
 *============================================================================*/

#define CHECK(expr)                                                        \
    do {                                                                   \
        if (!(expr)) {                                                     \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr);       \
            exit(1);                                                       \
        }                                                                  \
    } while (0)


/*==============================================================================
 *                           SIMULATED PLATFORM STATE
 *============================================================================*/

host_dwt_t host_dwt;
host_debug_t host_debug;
static nxt_tcb_t idle_task;
static nxt_tcb_t task;
static nxt_tcb_t *current;
static uint32_t nesting;
static uint32_t callbacks;
static nxt_timer_t timer;
static uint32_t timeout_order;

static void timeout_order_callback_a(nxt_timeout_t *timeout)
{
    (void)timeout;
    CHECK(timeout_order++ == 0U);
}

static void timeout_order_callback_b(nxt_timeout_t *timeout)
{
    (void)timeout;
    CHECK(timeout_order++ == 1U);
}

static void timeout_count_callback(nxt_timeout_t *timeout)
{
    uint32_t *count = timeout->owner;
    ++*count;
}


/*==============================================================================
 *                         PLATFORM AND SCHEDULER HOOKS
 *============================================================================*/

uint32_t nxt_port_get_interrupt_mask(void)
{
    return nesting;
}

/* Simulate only the exception transport; execute real wrappers and table handlers. */
void nxt_port_syscall(uint32_t svc_number, void *request)
{
    CHECK(svc_number == NXT_SVC_SYSCALL && request != NULL);
    nxt_syscall_req_t *req = request;
    CHECK(req->version == NXT_SYSCALL_VERSION && req->size == sizeof(*req));
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(req->id);
    CHECK(entry != NULL);
    uint32_t irq_state = nxt_kernel_enter_critical();
    req->ret = entry->handler(req);
    CHECK(req->ret != NXT_KERNEL_SYSBLOCK); /* Host transport does not run PendSV. */
    nxt_kernel_exit_critical(irq_state);
}

uint32_t nxt_port_enter_critical(void)
{
    uint32_t state = nesting;
    nesting = 1U;
    return state;
}

void nxt_port_exit_critical(uint32_t state)
{
    CHECK(nesting == 1U);
    nesting = state;
}
nxt_tcb_t *nxt_scheduler_get_current(void)
{
    return current;
}
nxt_tcb_t *nxt_idle_task_get_tcb(void)
{
    return &idle_task;
}
static uint32_t active_exception;

bool nxt_port_is_in_isr(void)
{
    return active_exception != 0U;
}

bool nxt_port_is_kernel_callable_isr(void)
{
    return active_exception >= 16U;
}

void nxt_port_start_first_task(void)
{
    CHECK(false);
}

void nxt_scheduler_start(void)
{
    CHECK(false);
}
bool nxt_port_memory_is_valid(const void *address, uint32_t size, bool write)
{
    (void)write;
    uintptr_t start = (uintptr_t)address;
    /* Model writable request storage near the active host stack. */
    uintptr_t stack_marker = (uintptr_t)&start;
    if (active_exception != 0U && start > stack_marker &&
        start - stack_marker < 4096U && size == sizeof(nxt_syscall_req_t)) {
        return true;
    }
    return start >= 0x10000U && size != 0U &&
        start < 0x1000000U && size <= 0x1000000U - start;
}
bool nxt_port_code_is_valid(const void *address, uint32_t size)
{
    return nxt_port_memory_is_valid(address, size, false);
}

void nxt_scheduler_schedule(void)
{
}
void nxt_scheduler_block_current(void)
{
    current->state = NXT_TASK_BLOCKED;
}
void nxt_scheduler_ready_task(nxt_tcb_t *ready)
{
    ready->state = NXT_TASK_READY;
    if (ready->pending_syscall != NULL) {
        ready->pending_syscall->ret = ready->wait_result;
        ready->pending_syscall->state = NXT_SYSCALL_STATE_DONE;
        ready->pending_syscall = NULL;
    }
}


/* Unused lifecycle entry points remain explicit host-test boundaries. */
void nxt_port_init(void)
{
}
void nxt_scheduler_init(void)
{
}
void nxt_scheduler_rotate_current_priority(void)
{
}
void nxt_scheduler_policy_tick(void)
{
}
void nxt_scheduler_update_time_slice(void)
{
}
void nxt_scheduler_update_delays(uint32_t tick)
{
    (void)tick;
}
void nxt_scheduler_delay_current_task(uint32_t tick)
{
    (void)tick;
    CHECK(false);
}
void nxt_scheduler_delete_task(nxt_tcb_t *target)
{
    (void)target;
    CHECK(false);
}
nxt_kernel_status_t nxt_scheduler_suspend_task(nxt_tcb_t *target)
{
    (void)target;
    return NXT_KERNEL_UNSUPPORTED;
}
nxt_kernel_status_t nxt_scheduler_resume_task(nxt_tcb_t *target)
{
    (void)target;
    return NXT_KERNEL_UNSUPPORTED;
}
NXT_NORETURN
void nxt_kernel_panic(nxt_panic_reason_t reason, const char *file,
    uint32_t line, const char *message)
{
    (void)reason;
    fprintf(stderr, "Unexpected kernel panic: %s:%lu: %s\n",
        file, (unsigned long)line, message != NULL ? message : "");
    abort();
}
nxt_kernel_status_t __nxt_internal_task_create(nxt_tcb_t *tcb,
    void (*entry)(void *), void *arg, uint8_t *name, uint32_t *stack_mem,
    uint32_t stack_size_words, uint32_t priority, uint32_t privilege,
    uint32_t permission)
{
    (void)tcb;
    (void)entry;
    (void)arg;
    (void)name;
    (void)stack_mem;
    (void)stack_size_words;
    (void)priority;
    (void)privilege;
    (void)permission;
    return NXT_KERNEL_UNSUPPORTED;
}


/*==============================================================================
 *                              REGRESSION HELPERS
 *============================================================================*/

/**
 * @brief Advance the simulated kernel timeout clock.
 * @param[in] count Number of ticks to process under kernel serialization.
 */
static void tick(uint32_t count)
{
    while (count-- != 0U) {
        uint32_t state = nxt_kernel_enter_critical();
        nxt_timeout_tick();
        nxt_kernel_exit_critical(state);
    }
}

/**
 * @brief Count timer callbacks and optionally stop the periodic test timer.
 * @param[in] argument Non-NULL requests callback-side timer stop.
 */
static void timer_callback(void *argument)
{
    ++callbacks;
    if (argument != NULL) {
        CHECK(__nxt_internal_timer_stop(&timer) == NXT_KERNEL_OK);
    }
}


/*==============================================================================
 *                           KERNEL REGRESSION CASES
 *============================================================================*/

static void test_object(void)
{
    /* Test the real kernel nesting over simulated PRIMASK operations. */
    uint32_t outer = nxt_kernel_enter_critical();
    uint32_t inner = nxt_kernel_enter_critical();
    CHECK(outer == 0U && inner == 1U && nesting == 1U);
    nxt_kernel_exit_critical(inner);
    CHECK(nesting == 1U);
    nxt_kernel_exit_critical(outer);
    CHECK(nesting == 0U);
    uint32_t masked = nxt_port_enter_critical();
    outer = nxt_kernel_enter_critical();
    nxt_kernel_exit_critical(outer);
    CHECK(nesting == 1U);
    nxt_port_exit_critical(masked);
    CHECK(nesting == 0U);

    nxt_object_header_t object;
    memset(&object, 0xA5, sizeof(object));
    CHECK(!nxt_object_is_registered(NULL));
    CHECK(nxt_object_init(&object, NXT_OBJECT_QUEUE, NXT_PRIV_KERNEL,
        NXT_PERM_NONE, NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);
    CHECK(object.registry_node.owner == NULL);
    CHECK(nxt_object_register(&object) == NXT_KERNEL_OK);
    uint32_t id = object.id;
    CHECK(nxt_object_find(id) == &object);
    CHECK(nxt_object_register(&object) == NXT_KERNEL_BUSY);
    CHECK(nxt_object_init(&object, NXT_OBJECT_MUTEX, NXT_PRIV_KERNEL,
        0U, 0U) == NXT_KERNEL_BUSY);
    CHECK(object.id == id && object.type == NXT_OBJECT_QUEUE);
    CHECK(nxt_object_set_owner(&object, &task) == NXT_KERNEL_OK);
    CHECK(nxt_object_is_owned_by(&object, &task));
    nxt_object_revoke_owner(&task);
    CHECK(!nxt_object_is_owned_by(&object, &task));
    CHECK(nxt_object_destroy(&object) == NXT_KERNEL_OK);
    CHECK(nxt_object_find(id) == NULL);
    CHECK(nxt_object_init(&object, NXT_OBJECT_MUTEX, NXT_PRIV_KERNEL,
        0U, NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);
    CHECK(object.id != id);
    CHECK(nxt_object_register(&object) == NXT_KERNEL_OK);
    CHECK(nxt_object_destroy(&object) == NXT_KERNEL_OK);
}

static void test_timer(void)
{
    memset(&timer, 0xA5, sizeof(timer));
    CHECK(__nxt_internal_timer_create(&timer, (nxt_timer_mode_t)99,
        2U, timer_callback, NULL) == NXT_KERNEL_INVALID_PARAM);
    CHECK(__nxt_internal_timer_create(&timer, NXT_TIMER_PERIODIC,
        2U, timer_callback, NULL) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_timer_start(&timer) == NXT_KERNEL_OK);
    tick(6U);
    CHECK(callbacks == 3U && timer.timeout.state == NXT_TIMEOUT_ACTIVE);
    CHECK(__nxt_internal_timer_create(&timer, NXT_TIMER_ONE_SHOT,
        1U, timer_callback, NULL) == NXT_KERNEL_BUSY);
    CHECK(__nxt_internal_timer_stop(&timer) == NXT_KERNEL_OK);
    tick(6U);
    CHECK(callbacks == 3U);
    CHECK(__nxt_internal_timer_delete(&timer) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_timer_create(&timer, NXT_TIMER_PERIODIC,
        1U, timer_callback, &timer) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_timer_start(&timer) == NXT_KERNEL_OK);
    tick(4U);
    CHECK(callbacks == 4U && timer.state == NXT_TIMER_STOPPED);
    CHECK(__nxt_internal_timer_delete(&timer) == NXT_KERNEL_OK);

    /* Exercise equal expiries, rearming, and expiry across tick wrap. */
    nxt_timeout_t equal_a = {0}, equal_b = {0};
    timeout_order = 0U;
    nxt_timeout_init();
    nxt_timeout_object_init(&equal_a);
    nxt_timeout_object_init(&equal_b);
    equal_a.callback = timeout_order_callback_a;
    equal_b.callback = timeout_order_callback_b;
    nxt_timeout_insert(&equal_a, 2U);
    nxt_timeout_insert(&equal_b, 2U);
    tick(1U);
    CHECK(timeout_order == 0U);
    tick(1U);
    CHECK(timeout_order == 2U);

    nxt_timeout_init();
    nxt_timeout_t wrap = {0};
    nxt_timeout_object_init(&wrap);
    uint32_t expirations = 0U;
    wrap.owner = &expirations;
    wrap.callback = timeout_count_callback;
    nxt_timeout_insert(&wrap, 2U);
    tick(1U);
    nxt_timeout_insert(&wrap, 3U); /* Reposition an active node. */
    tick(2U);
    CHECK(expirations == 0U);
    tick(1U);
    CHECK(expirations == 1U && wrap.state == NXT_TIMEOUT_IDLE);
}

static void test_stream(void)
{
    nxt_stream_buffer_t stream;
    uint8_t storage[5], output[5];
    memset(&stream, 0xA5, sizeof(stream));
    CHECK(__nxt_internal_stream_buffer_init(&stream, storage, 5U) == NXT_STREAM_BUFFER_OK);
    CHECK(nxt_object_is_registered(&stream.object));
    CHECK(__nxt_internal_stream_buffer_send(&stream, "ABCD", 4U, 0U) == 4U);
    CHECK(__nxt_internal_stream_buffer_receive(&stream, output, 3U, 0U) == 3U);
    CHECK(memcmp(output, "ABC", 3U) == 0);
    CHECK(__nxt_internal_stream_buffer_send(&stream, "EFGH", 4U, 0U) == 4U);
    CHECK(__nxt_internal_stream_buffer_init(&stream, storage, 5U) == NXT_STREAM_BUFFER_INVALID);
    CHECK(__nxt_internal_stream_buffer_receive(&stream, output, 5U, 0U) == 5U);
    CHECK(memcmp(output, "DEFGH", 5U) == 0);
    CHECK(__nxt_internal_stream_buffer_send(&stream, "Z", 1U, 1U) == 0U);
    CHECK(stream.count == 0U);
    CHECK(nxt_object_destroy(&stream.object) == NXT_KERNEL_OK);
}

static void test_ipc_wait_contract(void)
{
    nxt_mailbox_t mailbox = {0};
    uint32_t mailbox_storage = 0U;
    nxt_queue_t queue = {0};
    uint32_t queue_storage[1] = {0U};
    uint32_t value = 7U;
    uint32_t output = 0U;
    uint8_t stream_storage[4] = {0U};
    uint8_t stream_output[4] = {0U};

    CHECK(__nxt_internal_mailbox_create(&mailbox, &mailbox_storage,
        sizeof(mailbox_storage)) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_mailbox_send(&mailbox, &value, 1U) ==
        NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(__nxt_internal_mailbox_receive(&mailbox, &output, 1U) ==
        NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(mailbox.state == NXT_MAILBOX_EMPTY);
    CHECK(__nxt_internal_mailbox_send(&mailbox, &value, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_mailbox_receive(&mailbox, &output, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(output == value);
    CHECK(nxt_object_destroy(&mailbox.obj_header) == NXT_KERNEL_OK);

    CHECK(__nxt_internal_queue_create(&queue, queue_storage, sizeof(value), 1U) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_queue_send(&queue, &value, 1U) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(__nxt_internal_queue_receive(&queue, &output, 1U) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(queue.used == 0U);
    CHECK(__nxt_internal_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_QUEUE_FULL);
    CHECK(__nxt_internal_queue_receive(&queue, &output, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(output == value);
    CHECK(__nxt_internal_queue_receive(&queue, &output, NXT_NO_WAIT) == NXT_KERNEL_QUEUE_EMPTY);
    CHECK(nxt_object_destroy(&queue.obj_header) == NXT_KERNEL_OK);

    nxt_stream_buffer_t stream = {0};
    CHECK(__nxt_internal_stream_buffer_init(&stream, stream_storage,
        sizeof(stream_storage)) == NXT_STREAM_BUFFER_OK);
    CHECK(__nxt_internal_stream_buffer_send(&stream, &value, sizeof(value), 1U) == 0U);
    CHECK(__nxt_internal_stream_buffer_receive(&stream, stream_output,
        sizeof(stream_output), 1U) == 0U);
    CHECK(stream.count == 0U);
    CHECK(nxt_object_destroy(&stream.object) == NXT_KERNEL_OK);
}

static void test_semaphore(void)
{
    nxt_semaphore_t sem = {0};
    nxt_syscall_req_t requests[3] = {{0}};
    nxt_tcb_t waiters[3] = {{0}};
    CHECK(__nxt_internal_semaphore_init(&sem, 0U, 1U, NXT_PRIV_KERNEL,
        0U, NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);
    CHECK(nxt_object_register(&sem.object) == NXT_KERNEL_OK);
    for (uint32_t i = 0U; i < 3U; ++i) {
        current = &waiters[i];
        waiters[i].state = NXT_TASK_RUNNING;
        waiters[i].pending_syscall = &requests[i];
        CHECK(__nxt_internal_semaphore_take(&sem, 4U) == NXT_KERNEL_SYSBLOCK);
    }
    CHECK(sem.wait_list.size == 3U);
    CHECK(__nxt_internal_semaphore_give(&sem) == NXT_KERNEL_OK);
    CHECK(waiters[0].state == NXT_TASK_READY && requests[0].ret == NXT_KERNEL_OK);
    CHECK(waiters[1].state == NXT_TASK_BLOCKED && waiters[2].state == NXT_TASK_BLOCKED);
    CHECK(sem.wait_list.size == 2U && sem.count == 0U);
    CHECK(__nxt_internal_semaphore_give(&sem) == NXT_KERNEL_OK);
    CHECK(waiters[1].state == NXT_TASK_READY && requests[1].ret == NXT_KERNEL_OK);
    tick(4U);
    CHECK(requests[2].ret == NXT_KERNEL_TIMEOUT && sem.wait_list.size == 0U);
    CHECK(__nxt_internal_semaphore_destroy(&sem) == NXT_KERNEL_OK);
    current = NULL;
}

static void test_pool(void)
{
    nxt_mempool_t pool = {0};
    uint64_t storage[4];
    void *blocks[4] = {0};
    void *block = NULL;
    CHECK(__nxt_internal_mempool_create(&pool, storage, 4U, 8U) == NXT_KERNEL_OK);
    CHECK(nxt_object_set_shared(&pool.obj_header) == NXT_KERNEL_OK);
    uint32_t id = pool.obj_header.id;
    for (uint32_t i = 0U; i < 4U; ++i) {
        CHECK(__nxt_internal_mempool_alloc(&pool, &blocks[i], NXT_NO_WAIT) == NXT_KERNEL_OK);
        CHECK(blocks[i] != NULL);
    }
    CHECK(__nxt_internal_mempool_alloc(&pool, &block, NXT_NO_WAIT) == NXT_KERNEL_MEM_FAIL);
    CHECK(__nxt_internal_mempool_alloc(&pool, &block, 1U) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(__nxt_internal_mempool_reset(&pool) == NXT_KERNEL_BUSY);
    CHECK(__nxt_internal_mempool_destroy(&pool) == NXT_KERNEL_BUSY);
    CHECK(__nxt_internal_mempool_free(&pool, (uint8_t *)blocks[0] + 1U) == NXT_KERNEL_INVALID_PARAM);
    CHECK(__nxt_internal_mempool_free(&pool, (uint8_t *)storage + sizeof(storage)) == NXT_KERNEL_INVALID_PARAM);
    CHECK(__nxt_internal_mempool_free(&pool, blocks[0]) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_mempool_free(&pool, blocks[0]) == NXT_KERNEL_INVALID_PARAM);
    CHECK(__nxt_internal_mempool_alloc(&pool, &block, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(block == blocks[0]);
    CHECK(__nxt_internal_mempool_free(&pool, block) == NXT_KERNEL_OK);
    for (uint32_t i = 1U; i < 4U; ++i) {
        CHECK(__nxt_internal_mempool_free(&pool, blocks[i]) == NXT_KERNEL_OK);
    }
    CHECK(__nxt_internal_mempool_reset(&pool) == NXT_KERNEL_OK);
    CHECK(pool.obj_header.id == id && (pool.obj_header.flags & NXT_OBJECT_FLAG_SHARED));
    CHECK(__nxt_internal_mempool_destroy(&pool) == NXT_KERNEL_OK);
}

static void test_cpu(void)
{
    nxt_system_cpu_stats_t stats;
    nxt_cpu_stats_init();
    nxt_cpu_stats_task_switch_in(&idle_task);
    host_dwt.CYCCNT = 100U;
    nxt_cpu_stats_task_switch_out(&idle_task);
    nxt_cpu_stats_task_switch_in(&task);
    host_dwt.CYCCNT = 400U;
    nxt_cpu_stats_idle_tick(); /* Tick sample during active execution. */
    nxt_cpu_stats_task_switch_out(&task);
    nxt_cpu_stats_task_switch_in(&idle_task);
    host_dwt.CYCCNT = 500U;
    nxt_cpu_stats_get_system(&stats);
    CHECK(stats.total_cycles == 500U && stats.idle_cycles == 200U);
    CHECK(stats.cpu_usage_permille == 600U);
    CHECK(task.cpu_stats.runtime_cycles == 300U);
    CHECK(idle_task.cpu_stats.runtime_cycles == 200U);
    host_dwt.CYCCNT = UINT32_MAX - 5U;
    nxt_cpu_stats_idle_tick();
    nxt_cpu_stats_get_system(&stats);
    uint64_t before_wrap = stats.total_cycles;
    host_dwt.CYCCNT = 10U;
    nxt_cpu_stats_get_system(&stats);
    CHECK(stats.total_cycles - before_wrap == 16U);
}

/** @brief Execute the handler selected by the production syscall table. */
static nxt_kernel_status_t dispatch_request(nxt_syscall_req_t *request)
{
    const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(request->id);

    return entry != NULL ? entry->handler(request) : NXT_KERNEL_UNSUPPORTED_SYSCALL;
}

/* Exercise real validation and backends using low-address static ABI storage. */
static void test_dispatch(void)
{
    static nxt_queue_t queue;
    static uint32_t storage[2];
    static uint32_t input = 0x12345678U;
    static uint32_t output;
    static nxt_system_cpu_stats_t stats;
    nxt_syscall_req_t request = {0};
    CHECK((uintptr_t)&queue <= UINT32_MAX && (uintptr_t)&output <= UINT32_MAX);
    for (uint32_t id = 0U; id < NXT_SYSCALL_MAX; ++id) {
        const nxt_syscall_entry_t *entry = nxt_syscall_get_entry(id);
        CHECK(entry != NULL && entry->id == id && entry->arg_count <= 4U);
    }
    CHECK(nxt_syscall_get_entry(NXT_SYSCALL_MAX) == NULL);
    CHECK(nxt_syscall_get_entry(NXT_SYSCALL_QUEUE_CREATE)->handler == nxt_kernel_queue_create);
    CHECK(nxt_syscall_get_entry(NXT_SYSCALL_QUEUE_SEND)->handler == nxt_kernel_queue_send);
    CHECK(nxt_syscall_get_entry(NXT_SYSCALL_QUEUE_RECEIVE)->handler == nxt_kernel_queue_receive);
    CHECK((nxt_syscall_get_entry(NXT_SYSCALL_SEMAPHORE_GIVE)->flags &
        NXT_SYSCALL_FLAG_ISR_CALLABLE) != 0U);
    CHECK((nxt_syscall_get_entry(NXT_SYSCALL_QUEUE_SEND)->flags &
        NXT_SYSCALL_FLAG_ISR_CALLABLE) != 0U);
    CHECK((nxt_syscall_get_entry(NXT_SYSCALL_QUEUE_RECEIVE)->flags &
        NXT_SYSCALL_FLAG_ISR_CALLABLE) == 0U);
    CHECK((nxt_syscall_get_entry(NXT_SYSCALL_SEMAPHORE_TAKE)->flags &
        NXT_SYSCALL_FLAG_ISR_CALLABLE) == 0U);
    CHECK(nxt_kernel_queue_send(NULL) == NXT_KERNEL_NULL_PTR);
    request.id = NXT_SYSCALL_QUEUE_CREATE;
    request.args.a = (uint32_t)(uintptr_t)&queue;
    request.args.b = (uint32_t)(uintptr_t)storage;
    request.args.c = sizeof(uint32_t);
    request.args.d = 2U;
    CHECK(dispatch_request(&request) == NXT_KERNEL_OK);
    CHECK(dispatch_request(&request) == NXT_KERNEL_BUSY);
    request.id = NXT_SYSCALL_QUEUE_SEND;
    request.args.b = (uint32_t)(uintptr_t)&input;
    request.args.c = 0U;
    current = &task;
    CHECK(dispatch_request(&request) == NXT_KERNEL_PERMISSION_DENIED);
    CHECK(nxt_object_set_shared(&queue.obj_header) == NXT_KERNEL_OK);
    CHECK(dispatch_request(&request) == NXT_KERNEL_OK);
    request.args.c = 1U;
    CHECK(dispatch_request(&request) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(queue.used == 1U);
    request.id = NXT_SYSCALL_QUEUE_RECEIVE;
    request.args.b = UINT32_MAX;
    request.args.c = 0U;
    CHECK(dispatch_request(&request) == NXT_KERNEL_INVALID_PTR);
    request.args.b = (uint32_t)(uintptr_t)&output;
    CHECK(dispatch_request(&request) == NXT_KERNEL_OK);
    CHECK(output == input && queue.used == 0U);
    request.id = NXT_SYSCALL_QUEUE_DESTROY;
    CHECK(dispatch_request(&request) == NXT_KERNEL_OK);
    CHECK(dispatch_request(&request) == NXT_KERNEL_BAD_OBJECT);
    current = NULL;
    request.id = NXT_SYSCALL_CPU_STATS_GET;
    request.args.a = (uint32_t)(uintptr_t)&stats;
    CHECK(dispatch_request(&request) == NXT_KERNEL_OK);
    request.args.a = UINT32_MAX;
    CHECK(dispatch_request(&request) == NXT_KERNEL_INVALID_PTR);
}

/* Ownership transfer and event cancellation exercise the real wait backends. */
static void test_sync(void)
{
    nxt_mutex_t mutex = {0};
    nxt_event_flags_t event = {0};
    nxt_tcb_t other = {0};
    nxt_syscall_req_t request = {0};
    current = &task;
    task.state = NXT_TASK_RUNNING;
    CHECK(__nxt_internal_mutex_init(&mutex) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_mutex_lock(&mutex, 0U) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_mutex_lock(&mutex, 0U) == NXT_KERNEL_OK);
    CHECK(task.mutexes_held == 1U && mutex.lock_count == 2U);
    CHECK(__nxt_internal_mutex_init(&mutex) == NXT_KERNEL_BUSY);
    current = &other;
    other.state = NXT_TASK_RUNNING;
    other.pending_syscall = &request;
    CHECK(__nxt_internal_mutex_lock(&mutex, 2U) == NXT_KERNEL_SYSBLOCK);
    current = &task;
    CHECK(__nxt_internal_mutex_unlock(&mutex) == NXT_KERNEL_OK);
    CHECK(other.state == NXT_TASK_BLOCKED);
    CHECK(__nxt_internal_mutex_unlock(&mutex) == NXT_KERNEL_OK);
    CHECK(mutex.owner == &other && other.mutexes_held == 1U);
    CHECK(other.state == NXT_TASK_READY && request.ret == NXT_KERNEL_OK);
    current = &other;
    CHECK(__nxt_internal_mutex_unlock(&mutex) == NXT_KERNEL_OK);
    CHECK(nxt_object_destroy(&mutex.obj_header) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_event_flags_init(&event) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_event_flags_wait(&event, 1U, 0x80000000U, 0U) == NXT_KERNEL_INVALID_PARAM);
    CHECK(__nxt_internal_event_flags_wait(&event, 1U, NXT_EVENT_WAIT_ANY, 0U) == NXT_KERNEL_TIMEOUT);
    other.state = NXT_TASK_RUNNING;
    other.pending_syscall = &request;
    CHECK(__nxt_internal_event_flags_wait(&event, 1U,
        NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR, 2U) == NXT_KERNEL_SYSBLOCK);
    CHECK(__nxt_internal_event_flags_set(&event, 1U) == NXT_KERNEL_OK);
    CHECK(request.ret == NXT_KERNEL_OK && event.flags == 0U);
    other.state = NXT_TASK_RUNNING;
    other.pending_syscall = &request;
    CHECK(__nxt_internal_event_flags_wait(&event, 1U, NXT_EVENT_WAIT_ANY, 2U) == NXT_KERNEL_SYSBLOCK);
    CHECK(__nxt_internal_event_flags_delete(&event) == NXT_KERNEL_OK);
    CHECK(request.ret == NXT_KERNEL_INVALID_OBJECT && other.state == NXT_TASK_READY);
    tick(3U);
    current = NULL;
}


/*==============================================================================
 *                               TEST ENTRY POINT
 *============================================================================*/

/* Public return values carry status; outputs change only after successful calls. */
static void test_api(void)
{
    static nxt_stream_buffer_t stream;
    static uint8_t storage[5];
    static uint8_t received[5];
    static nxt_queue_t queue;
    static uint32_t queue_storage[2];
    static uint32_t value = 7U;
    static nxt_queue_stats_t snapshot;
    static nxt_semaphore_t semaphore;
    static uint32_t token_count;
    static nxt_mempool_t pool;
    static uint64_t pool_storage[2];
    size_t transferred = 99U;
    size_t capacity = 99U;
    bool empty = false;

    CHECK(nxt_os_init() == NXT_KERNEL_OK);
    CHECK(nxt_os_init() == NXT_KERNEL_INVALID_CONTEXT);
    CHECK(__nxt_internal_stream_buffer_init(&stream, storage, sizeof(storage)) == NXT_STREAM_BUFFER_OK);
    CHECK(nxt_stream_buffer_capacity(&stream, &capacity) == NXT_KERNEL_OK && capacity == 5U);
    CHECK(nxt_stream_buffer_capacity(&stream, NULL) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_stream_buffer_send(&stream, "ABCDEFG", 7U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK);
    CHECK(transferred == 5U);
    CHECK(nxt_stream_buffer_receive(&stream, received, 2U, NXT_NO_WAIT, &transferred) == NXT_KERNEL_OK);
    CHECK(transferred == 2U && memcmp(received, "AB", 2U) == 0);
    transferred = 99U;
    CHECK(nxt_stream_buffer_send(&stream, "Z", 1U, 1U, &transferred) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(transferred == 99U);
    uint32_t irq_state = nxt_kernel_enter_critical();
    CHECK(nxt_stream_buffer_capacity(&stream, &capacity) == NXT_KERNEL_INVALID_CONTEXT);
    nxt_kernel_exit_critical(irq_state);
    CHECK(capacity == 5U);
    CHECK(nxt_stream_buffer_reset(&stream) == NXT_KERNEL_OK);
    CHECK(nxt_stream_buffer_is_empty(&stream, &empty) == NXT_KERNEL_OK && empty);
    CHECK(nxt_object_destroy(&stream.object) == NXT_KERNEL_OK);
    capacity = 99U;
    CHECK(nxt_stream_buffer_capacity(&stream, &capacity) == NXT_KERNEL_BAD_OBJECT);
    CHECK(capacity == 99U);
    CHECK(__nxt_internal_queue_create(&queue, queue_storage, sizeof(uint32_t), 2U) == NXT_KERNEL_OK);
    CHECK(nxt_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(nxt_queue_get_stats(&queue, &snapshot) == NXT_KERNEL_OK);
    CHECK(snapshot.send_count == 1U);
    CHECK(nxt_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(snapshot.send_count == 1U); /* The output is a copy rather than a live pointer. */
    CHECK(nxt_queue_get_stats(&queue, NULL) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_queue_destroy(&queue) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_semaphore_init(&semaphore, 1U, 3U, NXT_PRIV_KERNEL,
        NXT_PERM_NONE, NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);
    CHECK(nxt_object_register(&semaphore.object) == NXT_KERNEL_OK);
    CHECK(nxt_semaphore_get_count(&semaphore, &token_count) == NXT_KERNEL_OK && token_count == 1U);
    CHECK(nxt_semaphore_get_max_count(&semaphore, &token_count) == NXT_KERNEL_OK && token_count == 3U);
    CHECK(nxt_semaphore_get_count(&semaphore, NULL) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_semaphore_get_max_count(&semaphore, NULL) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_semaphore_take(&semaphore, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(nxt_semaphore_get_count(&semaphore, &token_count) == NXT_KERNEL_OK && token_count == 0U);
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_OK);
    CHECK(nxt_semaphore_destroy(&semaphore) == NXT_KERNEL_OK);
    token_count = 99U;
    CHECK(nxt_semaphore_get_count(&semaphore, &token_count) == NXT_KERNEL_BAD_OBJECT);
    CHECK(token_count == 99U);
    CHECK(__nxt_internal_mempool_create(&pool, pool_storage, 2U, 8U) == NXT_KERNEL_OK);
    CHECK(nxt_mempool_get_block_count(&pool, &token_count) == NXT_KERNEL_OK && token_count == 2U);
    CHECK(nxt_mempool_alloc(&pool, NULL, NXT_NO_WAIT) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_mempool_get_stats(&pool, NULL) == NXT_KERNEL_NULL_PTR);
    CHECK(nxt_mempool_destroy(&pool) == NXT_KERNEL_OK);
    CHECK(nxt_get_cpu_stats(NULL) == NXT_KERNEL_NULL_PTR);

    CHECK(__nxt_internal_semaphore_init(&semaphore, 0U, 1U,
        NXT_PRIV_USER, NXT_PERM_NONE, NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK);
    CHECK(nxt_object_register(&semaphore.object) == NXT_KERNEL_OK);
    active_exception = 16U;
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_INVALID_CONTEXT);
    nxt_kernel_set_running();

    /* Deliver to a blocked task while an unrelated user task is current. */
    static nxt_tcb_t interrupted;
    static nxt_syscall_req_t pending;
    current = &task;
    task.state = NXT_TASK_RUNNING;
    CHECK(__nxt_internal_semaphore_take(&semaphore, 5U) == NXT_KERNEL_SYSBLOCK);
    pending.state = NXT_SYSCALL_STATE_BLOCKED;
    task.pending_syscall = &pending;
    current = &interrupted;
    irq_state = nxt_port_enter_critical();
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_OK);
    CHECK(nesting == 1U);
    nxt_port_exit_critical(irq_state);
    CHECK(task.state == NXT_TASK_READY && task.pending_syscall == NULL);
    CHECK(pending.ret == NXT_KERNEL_OK && pending.state == NXT_SYSCALL_STATE_DONE);
    CHECK(semaphore.count == 0U);
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_OK);
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_ERR);
    interrupted.pending_syscall = &pending;
    CHECK(nxt_semaphore_take(&semaphore, NXT_WAIT_FOREVER) == NXT_KERNEL_INVALID_CONTEXT);
    CHECK(semaphore.count == 1U);
    CHECK(nxt_semaphore_take(&semaphore, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(nxt_semaphore_take(&semaphore, NXT_NO_WAIT) == NXT_KERNEL_TIMEOUT);
    CHECK(interrupted.pending_syscall == &pending);
    interrupted.pending_syscall = NULL;
    uint32_t tick = UINT32_MAX;
    CHECK(nxt_get_tick(&tick) == NXT_KERNEL_OK);
    CHECK(tick == nxt_kernel_get_tick());
    nxt_event_flags_bits_t flags = 99U;
    CHECK(nxt_event_flags_get(NULL, &flags) == NXT_KERNEL_INVALID_CONTEXT);
    CHECK(flags == 99U);
    static nxt_event_flags_t isr_event;
    static uint32_t isr_queue_storage;
    CHECK(__nxt_internal_event_flags_init(&isr_event) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_queue_create(&queue, &isr_queue_storage,
        sizeof(isr_queue_storage), 1U) == NXT_KERNEL_OK);

    current = &task;
    task.state = NXT_TASK_RUNNING;
    CHECK(__nxt_internal_event_flags_wait(&isr_event, 1U,
        NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR, 5U) == NXT_KERNEL_SYSBLOCK);
    task.pending_syscall = &pending;
    pending.state = NXT_SYSCALL_STATE_BLOCKED;
    current = &interrupted;
    CHECK(nxt_event_flags_set(&isr_event, 1U) == NXT_KERNEL_OK);
    CHECK(task.state == NXT_TASK_READY && task.pending_syscall == NULL);
    CHECK(pending.ret == NXT_KERNEL_OK && isr_event.flags == 0U);
    CHECK(nxt_queue_send(&queue, &value, 1U) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(nxt_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(isr_queue_storage == value);
    CHECK(nxt_queue_send(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_QUEUE_FULL);
    CHECK(nxt_queue_receive(&queue, &value, NXT_NO_WAIT) == NXT_KERNEL_INVALID_CONTEXT);

    /* Exercise the public ISR admission limits at both boundaries. */
    static nxt_event_flags_t bounded_event;
    static nxt_tcb_t waiters[NXT_EVENT_FLAGS_ISR_MAX_WAITERS + 1U];
    active_exception = 0U;
    CHECK(__nxt_internal_event_flags_init(&bounded_event) == NXT_KERNEL_OK);
    for (uint32_t i = 0; i < NXT_EVENT_FLAGS_ISR_MAX_WAITERS + 1U; ++i) {
        current = &waiters[i];
        current->state = NXT_TASK_RUNNING;
        CHECK(__nxt_internal_event_flags_wait(&bounded_event, 1U,
            NXT_EVENT_WAIT_ANY | NXT_EVENT_AUTO_CLEAR,
            NXT_WAIT_FOREVER) == NXT_KERNEL_SYSBLOCK);
    }
    current = &interrupted;
    active_exception = 16U;
    CHECK(nxt_event_flags_set(&bounded_event, 1U) == NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(bounded_event.flags == 0U);
    CHECK(bounded_event.wait_list.size == NXT_EVENT_FLAGS_ISR_MAX_WAITERS + 1U);
    active_exception = 0U;
    CHECK(__nxt_internal_event_flags_set(&bounded_event, 1U) == NXT_KERNEL_OK);
    active_exception = 16U;
    CHECK(nxt_event_flags_set(&bounded_event, 1U) == NXT_KERNEL_OK);
    CHECK(bounded_event.wait_list.size == NXT_EVENT_FLAGS_ISR_MAX_WAITERS - 1U);

    static nxt_queue_t bounded_queue;
    static nxt_queue_t oversized_queue;
    static uint8_t bounded_storage[NXT_QUEUE_ISR_MAX_ITEM_BYTES];
    static uint8_t oversized_storage[NXT_QUEUE_ISR_MAX_ITEM_BYTES + 1U];
    static uint8_t payload[NXT_QUEUE_ISR_MAX_ITEM_BYTES + 1U];
    CHECK(__nxt_internal_queue_create(&bounded_queue, bounded_storage,
        sizeof(bounded_storage), 1U) == NXT_KERNEL_OK);
    CHECK(__nxt_internal_queue_create(&oversized_queue, oversized_storage,
        sizeof(oversized_storage), 1U) == NXT_KERNEL_OK);
    CHECK(nxt_queue_send(&bounded_queue, payload, NXT_NO_WAIT) == NXT_KERNEL_OK);
    CHECK(nxt_queue_send(&oversized_queue, payload, NXT_NO_WAIT) ==
        NXT_KERNEL_UNSUPPORTED_OP);
    CHECK(oversized_queue.used == 0U);
    nxt_syscall_req_t isr_request = {0};
    isr_request.magic = NXT_SYSCALL_MAGIC;
    isr_request.version = NXT_SYSCALL_VERSION;
    isr_request.size = sizeof(isr_request);
    isr_request.state = NXT_SYSCALL_STATE_DONE;
    isr_request.id = NXT_SYSCALL_QUEUE_SEND;
    isr_request.args.a = (uint32_t)(uintptr_t)&bounded_queue;
    isr_request.args.b = (uint32_t)(uintptr_t)payload;
    isr_request.args.c = 1U;
    CHECK(nxt_syscall_validate_isr(&isr_request,
        nxt_syscall_get_entry(isr_request.id)) == NXT_KERNEL_UNSUPPORTED_OP);
    isr_request.id = NXT_SYSCALL_SEMAPHORE_TAKE;
    isr_request.args.b = NXT_NO_WAIT;
    CHECK(nxt_syscall_validate_isr(&isr_request,
        nxt_syscall_get_entry(isr_request.id)) == NXT_KERNEL_INVALID_CONTEXT);
    active_exception = 15U;
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_INVALID_CONTEXT);
    active_exception = 0U;
    CHECK(nxt_semaphore_give(&semaphore) == NXT_KERNEL_PERMISSION_DENIED);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    nxt_object_system_init();
    nxt_timeout_init();
    if (strcmp(argv[1], "object") == 0) test_object();
    else if (strcmp(argv[1], "timer") == 0) test_timer();
    else if (strcmp(argv[1], "stream") == 0) test_stream();
    else if (strcmp(argv[1], "ipc_wait") == 0) test_ipc_wait_contract();
    else if (strcmp(argv[1], "semaphore") == 0) test_semaphore();
    else if (strcmp(argv[1], "pool") == 0) test_pool();
    else if (strcmp(argv[1], "cpu") == 0) test_cpu();
    else if (strcmp(argv[1], "dispatch") == 0) test_dispatch();
    else if (strcmp(argv[1], "sync") == 0) test_sync();
    else if (strcmp(argv[1], "api") == 0) test_api();
    else CHECK(false);
    CHECK(nesting == 0U);
    return 0;
}

/*==============================================================================
 *                                 END OF FILE
 *============================================================================*/
