/******************************************************************************
 * @file    nxt_test_config.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Legacy compile-time configuration defaults for NxtTest.
 *
 * @details
 * Central configuration for the NxCore-SRT kernel test framework.
 *
 * This file contains compile-time configuration only. Test implementation
 * files should not contain framework-wide configuration values.
 *
 * Configuration categories:
 *
 *     - Test framework enable/disable
 *     - Test task configuration
 *     - Test execution limits
 *     - Test result configuration
 *     - Test logging
 *     - Assertion behaviour
 *     - Test command configuration
 *     - Test response configuration
 *
 * The configuration can be overridden by the build system using compiler
 * definitions where appropriate.
 *
 * @note Each value is guarded by #ifndef, allowing a compiler definition to
 *       replace the default before this header is included.
 *
 * @warning Current NxtTest sources do not include this header and CMake/Kconfig
 *          use CONFIG_NXT_TEST_* symbols instead. These NXT_TEST_CONFIG_*
 *          defaults therefore do not currently control framework behavior.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TEST_CONFIG_H
#define NXT_TEST_CONFIG_H

#include <stdint.h>

/* ============================================================================
 * Test Framework
 * ============================================================================
 */

/**
 * Enable the NxCore-SRT test framework.
 *
 * 1 = enabled
 * 0 = disabled
 */
#ifndef NXT_TEST_CONFIG_ENABLE
#define NXT_TEST_CONFIG_ENABLE                 1U
#endif


/**
 * Enable kernel test cases.
 */
#ifndef NXT_TEST_CONFIG_ENABLE_KERNEL
#define NXT_TEST_CONFIG_ENABLE_KERNEL           1U
#endif


/**
 * Enable application/user test cases.
 */
#ifndef NXT_TEST_CONFIG_ENABLE_USER
#define NXT_TEST_CONFIG_ENABLE_USER             1U
#endif


/* ============================================================================
 * Test Task Configuration
 * ============================================================================
 */

/**
 * Maximum number of test tasks that may exist simultaneously.
 *
 * This includes tasks created dynamically by individual test cases.
 */
#ifndef NXT_TEST_CONFIG_MAX_TASKS
#define NXT_TEST_CONFIG_MAX_TASKS               8U
#endif


/**
 * Default priority assigned to test tasks.
 */
#ifndef NXT_TEST_CONFIG_DEFAULT_PRIORITY
#define NXT_TEST_CONFIG_DEFAULT_PRIORITY        1U
#endif


/**
 * Test task stack size.
 *
 * Unit: bytes
 */
#ifndef NXT_TEST_CONFIG_TASK_STACK_SIZE
#define NXT_TEST_CONFIG_TASK_STACK_SIZE         1024U
#endif


/**
 * Enable static allocation for test task stacks.
 *
 * 1 = static allocation
 * 0 = use configured test-task allocator
 */
#ifndef NXT_TEST_CONFIG_STATIC_TASKS
#define NXT_TEST_CONFIG_STATIC_TASKS            1U
#endif


/* ============================================================================
 * Test Execution
 * ============================================================================
 */

/**
 * Maximum number of tests that can be registered.
 */
#ifndef NXT_TEST_CONFIG_MAX_TESTS
#define NXT_TEST_CONFIG_MAX_TESTS               64U
#endif


/**
 * Maximum number of test suites.
 */
#ifndef NXT_TEST_CONFIG_MAX_SUITES
#define NXT_TEST_CONFIG_MAX_SUITES              16U
#endif


/**
 * Maximum number of assertions allowed during one test.
 *
 * This is primarily a protection against corrupted test execution.
 */
#ifndef NXT_TEST_CONFIG_MAX_ASSERTIONS
#define NXT_TEST_CONFIG_MAX_ASSERTIONS          1024U
#endif


/**
 * Default test timeout.
 *
 * Unit: kernel ticks.
 */
#ifndef NXT_TEST_CONFIG_DEFAULT_TIMEOUT
#define NXT_TEST_CONFIG_DEFAULT_TIMEOUT         1000U
#endif


/**
 * Maximum test execution time.
 *
 * Unit: kernel ticks.
 */
#ifndef NXT_TEST_CONFIG_MAX_TIMEOUT
#define NXT_TEST_CONFIG_MAX_TIMEOUT             10000U
#endif


/* ============================================================================
 * Test Assertions
 * ============================================================================
 */

/**
 * Enable test assertions.
 */
#ifndef NXT_TEST_CONFIG_ENABLE_ASSERTIONS
#define NXT_TEST_CONFIG_ENABLE_ASSERTIONS       1U
#endif


/**
 * Continue test execution after an assertion failure.
 *
 * 1 = continue
 * 0 = abort current test
 */
#ifndef NXT_TEST_CONFIG_ASSERT_CONTINUE
#define NXT_TEST_CONFIG_ASSERT_CONTINUE        0U
#endif


/**
 * Stop the current test immediately after a fatal assertion.
 */
#ifndef NXT_TEST_CONFIG_ASSERT_ABORT
#define NXT_TEST_CONFIG_ASSERT_ABORT            1U
#endif


/* ============================================================================
 * Test Logging
 * ============================================================================
 */

/**
 * Enable test logging.
 */
#ifndef NXT_TEST_CONFIG_ENABLE_LOG
#define NXT_TEST_CONFIG_ENABLE_LOG              1U
#endif


/**
 * Enable verbose test logging.
 *
 * 0 = normal
 * 1 = verbose
 */
#ifndef NXT_TEST_CONFIG_VERBOSE_LOG
#define NXT_TEST_CONFIG_VERBOSE_LOG             0U
#endif


/**
 * Enable assertion logging.
 */
#ifndef NXT_TEST_CONFIG_ASSERT_LOG
#define NXT_TEST_CONFIG_ASSERT_LOG              1U
#endif


/**
 * Enable test start/end logging.
 */
#ifndef NXT_TEST_CONFIG_TEST_LOG
#define NXT_TEST_CONFIG_TEST_LOG                1U
#endif


/* ============================================================================
 * Test Command Interface
 * ============================================================================
 */

/**
 * Enable remote test command execution.
 *
 * This allows NxTrace/RTT to request test execution.
 */
#ifndef NXT_TEST_CONFIG_ENABLE_COMMAND
#define NXT_TEST_CONFIG_ENABLE_COMMAND          1U
#endif


/**
 * Maximum command payload size.
 *
 * Unit: bytes
 */
#ifndef NXT_TEST_CONFIG_COMMAND_SIZE
#define NXT_TEST_CONFIG_COMMAND_SIZE            64U
#endif


/**
 * Maximum number of commands processed in one scheduler iteration.
 *
 * This prevents the test command processor from monopolizing the CPU.
 */
#ifndef NXT_TEST_CONFIG_MAX_COMMANDS_PER_CYCLE
#define NXT_TEST_CONFIG_MAX_COMMANDS_PER_CYCLE  1U
#endif


/* ============================================================================
 * Test Response
 * ============================================================================
 */

/**
 * Enable detailed test response information.
 */
#ifndef NXT_TEST_CONFIG_RESPONSE_DETAILS
#define NXT_TEST_CONFIG_RESPONSE_DETAILS        1U
#endif


/**
 * Maximum response payload size.
 *
 * Unit: bytes
 */
#ifndef NXT_TEST_CONFIG_RESPONSE_SIZE
#define NXT_TEST_CONFIG_RESPONSE_SIZE            2048U
#endif


/**
 * Enable test statistics in the response.
 */
#ifndef NXT_TEST_CONFIG_RESPONSE_STATS
#define NXT_TEST_CONFIG_RESPONSE_STATS           1U
#endif


/* ============================================================================
 * Test Result Behaviour
 * ============================================================================
 */

/**
 * Stop executing additional tests after the first failure.
 */
#ifndef NXT_TEST_CONFIG_STOP_ON_FAILURE
#define NXT_TEST_CONFIG_STOP_ON_FAILURE         0U
#endif


/**
 * Reset the test task pool before every test.
 */
#ifndef NXT_TEST_CONFIG_RESET_TASKS_PER_TEST
#define NXT_TEST_CONFIG_RESET_TASKS_PER_TEST    1U
#endif


/**
 * Reset kernel test objects before every test.
 */
#ifndef NXT_TEST_CONFIG_RESET_OBJECTS_PER_TEST
#define NXT_TEST_CONFIG_RESET_OBJECTS_PER_TEST  1U
#endif


/* ============================================================================
 * Test Isolation
 * ============================================================================
 */

/**
 * Enable test isolation.
 *
 * When enabled, the test framework attempts to restore the test environment
 * after each test case.
 */
#ifndef NXT_TEST_CONFIG_ISOLATION
#define NXT_TEST_CONFIG_ISOLATION               1U
#endif


/**
 * Allow a test to create kernel objects without automatic cleanup.
 *
 * Normally this should remain disabled.
 */
#ifndef NXT_TEST_CONFIG_ALLOW_LEAKS
#define NXT_TEST_CONFIG_ALLOW_LEAKS             0U
#endif


/* ============================================================================
 * Test Discovery
 * ============================================================================
 */

/**
 * Enable automatic test registration.
 */
#ifndef NXT_TEST_CONFIG_AUTO_REGISTER
#define NXT_TEST_CONFIG_AUTO_REGISTER           1U
#endif


/**
 * Enable test suite registration.
 */
#ifndef NXT_TEST_CONFIG_SUITES
#define NXT_TEST_CONFIG_SUITES                  1U
#endif


/* ============================================================================
 * Compile-Time Validation
 * ============================================================================
 */

#if (NXT_TEST_CONFIG_MAX_TASKS == 0U)
#error "NXT_TEST_CONFIG_MAX_TASKS must be greater than zero"
#endif


#if (NXT_TEST_CONFIG_MAX_TESTS == 0U)
#error "NXT_TEST_CONFIG_MAX_TESTS must be greater than zero"
#endif


#if (NXT_TEST_CONFIG_MAX_SUITES == 0U)
#error "NXT_TEST_CONFIG_MAX_SUITES must be greater than zero"
#endif


#if (NXT_TEST_CONFIG_TASK_STACK_SIZE < 128U)
#error "NXT_TEST_CONFIG_TASK_STACK_SIZE is too small"
#endif


#if (NXT_TEST_CONFIG_RESPONSE_SIZE == 0U)
#error "NXT_TEST_CONFIG_RESPONSE_SIZE must be greater than zero"
#endif


#if (NXT_TEST_CONFIG_COMMAND_SIZE == 0U)
#error "NXT_TEST_CONFIG_COMMAND_SIZE must be greater than zero"
#endif


#if (NXT_TEST_CONFIG_ASSERT_CONTINUE && NXT_TEST_CONFIG_ASSERT_ABORT)
#error "ASSERT_CONTINUE and ASSERT_ABORT cannot both be enabled"
#endif


#endif /* NXT_TEST_CONFIG_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
