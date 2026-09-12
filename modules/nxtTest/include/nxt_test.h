/******************************************************************************
 * @file    nxt_test.h
 * @author  NxtCore-SRT
 * @brief   Kernel test framework.
 *
 * Features:
 *  - Test registration
 *  - Test execution
 *  - Assertions
 *  - Runtime statistics
 *  - RTT automation support
 *
 ******************************************************************************/

#ifndef NXT_TEST_H
#define NXT_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * Configuration
 * ========================================================================== */

#ifndef NXT_TEST_MAX_COUNT
#define NXT_TEST_MAX_COUNT      (64U)
#endif


/* ============================================================================
 * Test Status
 * ========================================================================== */

typedef enum
{
    NXT_TEST_NOT_RUN = 0,
    NXT_TEST_RUNNING,
    NXT_TEST_PASSED,
    NXT_TEST_FAILED,
    NXT_TEST_ABORTED

} nxt_test_status_t;

/* ============================================================================
 * Test IDs
 * ========================================================================== */

typedef enum
{
    NXT_TEST_NONE = 0,

    /* Scheduler */
    NXT_TEST_SCHEDULER_BASIC,
    NXT_TEST_SCHEDULER_PREEMPTION,
    NXT_TEST_SCHEDULER_PRIORITY_RR,
    NXT_TEST_SCHEDULER_DELAY_WAKEUP,
    NXT_TEST_SCHEDULER_SUSPEND_RESUME,
    NXT_TEST_SCHEDULER_THREE_PRIORITIES,
    NXT_TEST_SCHEDULER_TASK_EXECUTION,
    NXT_TEST_SCHEDULER_INVALID_TASK_CREATE,

    /* List */
    NXT_TEST_LIST_INIT,
    NXT_TEST_LIST_PUSH_BACK,
    NXT_TEST_LIST_PUSH_FRONT,
    NXT_TEST_LIST_INSERT_BEFORE,
    NXT_TEST_LIST_REMOVE,
    NXT_TEST_LIST_POP_FRONT,

    /* Task */
    NXT_TEST_TASK_CREATE,
    NXT_TEST_TASK_DELAY,

    /* Mutex */
    NXT_TEST_MUTEX_BASIC,
    NXT_TEST_MUTEX_TIMEOUT,
    NXT_TEST_MUTEX_RECURSIVE,
    NXT_TEST_MUTEX_TRY_LOCK,
    NXT_TEST_MUTEX_FIFO_WAITERS,
    NXT_TEST_MUTEX_NON_OWNER_UNLOCK,
    NXT_TEST_MUTEX_INVALID_OBJECT,

    /* Event Flags */
    NXT_TEST_EVENT_FLAGS_BASIC,
    NXT_TEST_EVENT_FLAGS_TIMEOUT,
    NXT_TEST_EVENT_FLAGS_WAIT_ALL,
    NXT_TEST_EVENT_FLAGS_NO_CLEAR,
    NXT_TEST_EVENT_FLAGS_WAIT_ALL_NO_CLEAR,
    NXT_TEST_EVENT_FLAGS_MULTIWAITER,
    NXT_TEST_EVENT_FLAGS_CLEAR,
    NXT_TEST_EVENT_FLAGS_INVALID_PARAM,

    /* Timer */
    NXT_TEST_TIMER_BASIC,
    NXT_TEST_TIMER_PERIODIC,

    /* Security / validation */
    NXT_TEST_SECURITY_NULL_REQUEST,
    NXT_TEST_SECURITY_BAD_MAGIC,
    NXT_TEST_SECURITY_BAD_VERSION,
    NXT_TEST_SECURITY_BAD_SIZE,
    NXT_TEST_SECURITY_INVALID_ID,
    NXT_TEST_SECURITY_OBJECT_OWNER,

    NXT_TEST_MAX

} nxt_test_id_t;

/* ============================================================================
 * Test Function
 * ========================================================================== */

typedef void (*nxt_test_func_t)(void);

/* ============================================================================
 * Test Descriptor
 * ========================================================================== */

typedef struct
{
    nxt_test_id_t      id;

    const char        *name;

    nxt_test_func_t    setup;

    nxt_test_func_t    run;

    nxt_test_func_t    teardown;

} nxt_test_t;

/* ============================================================================
 * Runtime Context
 * ========================================================================== */

typedef struct
{
    const nxt_test_t *test;

    nxt_test_status_t status;

    uint32_t assert_count;

    uint32_t failure_count;

    const char *failed_file;

    uint32_t failed_line;

    uint32_t start_tick;

    uint32_t end_tick;

} nxt_test_context_t;



/* ============================================================================
 * Framework API
 * ========================================================================== */

/**
 * @brief Initialize test framework.
 */
void 
nxt_test_init(void);

/**
 * @brief Register a test.
 *
 * @return true if successfully registered.
 */
bool 
nxt_test_register(
        const nxt_test_t *test);

/**
 * @brief Find a test.
 */
const nxt_test_t *
nxt_test_find(
        nxt_test_id_t id);

/**
 * @brief Execute a test.
 */
void 
nxt_test_run(
        nxt_test_id_t id);

/**
 * @brief Get test count
 */
uint32_t 
nxt_test_get_count(void);

/**
 * @brief Get current runtime context.
 */
const nxt_test_context_t *
nxt_test_get_context(void);

/**
 * @brief Get current runtime context.
 */
void 
nxt_test_reset_context(void);

/* ============================================================================
 * Internal Assertion API
 * ========================================================================== */
void 
nxt_test_assert(
        bool condition,
        const char *expression,
        const char *file,
        uint32_t line);

/* ============================================================================
 * Assertion Macros
 * ========================================================================== */

#define NXT_TEST_ASSERT(expr)                                   \
    nxt_test_assert(                                            \
        (expr),                                                 \
        #expr,                                                  \
        __FILE__,                                               \
        __LINE__)

#define NXT_TEST_ASSERT_TRUE(expr)      NXT_TEST_ASSERT((expr))
#define NXT_TEST_ASSERT_FALSE(expr)     NXT_TEST_ASSERT(!(expr))
#define NXT_TEST_ASSERT_NULL(ptr)       NXT_TEST_ASSERT((ptr) == NULL)
#define NXT_TEST_ASSERT_NOT_NULL(ptr)   NXT_TEST_ASSERT((ptr) != NULL)

/* ============================================================================
 * Registration Macro
 * ========================================================================== */

#define NXT_REGISTER_TEST(test_descriptor) \
    nxt_test_register(&(test_descriptor))


#define NXT_TEST_DEFINE(name) \
    static const nxt_test_t name

#ifdef __cplusplus
}
#endif

#endif /* NXT_TEST_H */