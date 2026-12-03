/******************************************************************************
 * @file    nxt_test.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Registry, execution, and assertion API for kernel tests.
 *
 * @details
 * NxtTest stores pointers to statically owned test descriptors, executes one
 * descriptor synchronously, and records assertion and timing information in a
 * single global runtime context. Built-in test suites are registered by
 * nxt_test_init().
 *
 * @note Descriptor and name storage must remain valid after registration.
 *       Tests execute in the caller's context and may block through RTOS APIs.
 *
 * @warning The registry and runtime context are not synchronized. Do not run
 *          tests or record assertions concurrently from independent callers.
 *          The framework also imposes no execution timeout.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TEST_H
#define NXT_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/** @brief Maximum number of descriptor pointers held by the registry. */
#ifndef NXT_TEST_MAX_COUNT
#define NXT_TEST_MAX_COUNT      (64U)
#endif

/** @brief Lifecycle/result state of the current or most recent test. */
typedef enum
{
    NXT_TEST_NOT_RUN = 0, /**< No test result is present. */
    NXT_TEST_RUNNING,     /**< Setup, run, or teardown is executing. */
    NXT_TEST_PASSED,      /**< Execution completed with no failed assertion. */
    NXT_TEST_FAILED,      /**< At least one assertion failed. */
    NXT_TEST_ABORTED      /**< Reserved aborted-test state. */

} nxt_test_status_t;

/** @brief Stable identifiers assigned to built-in NxtTest cases. */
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
    NXT_TEST_SECURITY_TIMER_CREATE_PRIVILEGE,
    NXT_TEST_SECURITY_EVENT_FLAGS_DELETE_PERMISSION,
    NXT_TEST_SECURITY_STACK_GUARD,

    NXT_TEST_MAX /**< Sentinel; not a valid test identifier. */

} nxt_test_id_t;

/** @brief Setup, test-body, or teardown callback signature. */
typedef void (*nxt_test_func_t)(void);

/**
 * @brief Static description of one executable test case.
 */
typedef struct
{
    nxt_test_id_t id;       /**< Unique registry identifier. */
    const char *name;       /**< Persistent null-terminated test name. */
    nxt_test_func_t setup;  /**< Optional setup callback. */
    nxt_test_func_t run;    /**< Required test-body callback. */
    nxt_test_func_t teardown; /**< Optional teardown callback. */

} nxt_test_t;

/**
 * @brief Runtime result for the current or most recently completed test.
 */
typedef struct
{
    const nxt_test_t *test;    /**< Descriptor being reported. */
    nxt_test_status_t status;  /**< Current lifecycle/result state. */
    uint32_t assert_count;     /**< Assertions evaluated by the framework. */
    uint32_t failure_count;    /**< Assertions that evaluated false. */
    const char *failed_file;   /**< File of the first failure, or NULL. */
    uint32_t failed_line;      /**< Line of the first failure, or zero. */
    uint32_t start_tick;       /**< Kernel tick sampled before setup. */
    uint32_t end_tick;         /**< Kernel tick sampled after teardown. */

} nxt_test_context_t;

/**
 * @brief Reset framework state and register all built-in test suites.
 *
 * @details Clears the result context and registry count, then calls each suite
 * registration function. Reinitialization therefore rebuilds the registry.
 *
 * @warning The current implementation calls every suite registration symbol
 *          unconditionally, although suite source selection is configurable.
 */
void 
nxt_test_init(void);

/**
 * @brief Append a test descriptor to the registry.
 *
 * @param[in] test Persistent descriptor with a non-NULL run callback.
 *
 * @retval true  The descriptor was registered.
 * @retval false The pointer or run callback was NULL, its ID was already
 *               registered, or the registry was full.
 */
bool 
nxt_test_register(
        const nxt_test_t *test);

/**
 * @brief Find a registered test by identifier.
 *
 * @param[in] id Test identifier to locate.
 *
 * @return Borrowed descriptor pointer, or NULL if no registered ID matches.
 */
const nxt_test_t *
nxt_test_find(
        nxt_test_id_t id);

/**
 * @brief Execute one registered test synchronously.
 *
 * @param[in] id Identifier of the test to execute.
 *
 * @details Resets the runtime context, samples the start tick, calls optional
 * setup, the required test body, and optional teardown, then records the end
 * tick. If no assertion changed the RUNNING state, the result becomes PASSED.
 * An unregistered ID returns without changing the existing context.
 *
 * @warning Failed assertions do not stop setup, run, or teardown execution.
 */
void 
nxt_test_run(
        nxt_test_id_t id);

/** @brief Get the number of descriptors currently registered. */
uint32_t 
nxt_test_get_count(void);

/**
 * @brief Get the live global runtime context.
 *
 * @return Read-only borrowed pointer to the framework context.
 */
const nxt_test_context_t *
nxt_test_get_context(void);

/**
 * @brief Clear the runtime context when no test is running.
 *
 * @note The call has no effect while status is NXT_TEST_RUNNING.
 */
void 
nxt_test_reset_context(void);

/**
 * @brief Record one assertion result in the global runtime context.
 *
 * @param[in] condition  Evaluated assertion condition.
 * @param[in] expression Stringized expression; currently ignored.
 * @param[in] file       Source filename retained for the first failure.
 * @param[in] line       Source line retained for the first failure.
 *
 * @details Every call increments assert_count. A false condition increments
 * failure_count, records only the first file/line pair, and sets FAILED.
 */
void 
nxt_test_assert(
        bool condition,
        const char *expression,
        const char *file,
        uint32_t line);

/**
 * @brief Evaluate an expression and record its source location.
 *
 * @param[in] expr Expression convertible to bool. Evaluated once.
 */
#define NXT_TEST_ASSERT(expr)                                   \
    nxt_test_assert(                                            \
        (expr),                                                 \
        #expr,                                                  \
        __FILE__,                                               \
        __LINE__)

/** @brief Assert that @p expr evaluates true. */
#define NXT_TEST_ASSERT_TRUE(expr)      NXT_TEST_ASSERT((expr))
/** @brief Assert that @p expr evaluates false. */
#define NXT_TEST_ASSERT_FALSE(expr)     NXT_TEST_ASSERT(!(expr))
/** @brief Assert that @p ptr is NULL. */
#define NXT_TEST_ASSERT_NULL(ptr)       NXT_TEST_ASSERT((ptr) == NULL)
/** @brief Assert that @p ptr is not NULL. */
#define NXT_TEST_ASSERT_NOT_NULL(ptr)   NXT_TEST_ASSERT((ptr) != NULL)

/** @brief Register the address of a static test descriptor. */
#define NXT_REGISTER_TEST(test_descriptor) \
    nxt_test_register(&(test_descriptor))

/** @brief Begin a static const test-descriptor definition. */
#define NXT_TEST_DEFINE(name) \
    static const nxt_test_t name

#ifdef __cplusplus
}
#endif

#endif /* NXT_TEST_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
