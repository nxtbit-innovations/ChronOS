/******************************************************************************
 * @file    test_assert.h
 * @author  NxtCore-SRT
 *
 * @brief   Common assertion helpers for NxtCore host-side tests.
 *
 * @details
 * Provides lightweight test assertion helpers shared by CTest test cases.
 *
 ******************************************************************************/

#ifndef TEST_ASSERT_H
#define TEST_ASSERT_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ============================================================================
 * Public Macros
 * ========================================================================== */

#define TEST_ASSERT(condition)                                      \
    test_assert(                                                    \
        (condition),                                                \
        #condition,                                                 \
        __FILE__,                                                   \
        __LINE__                                                     \
    )

#define TEST_ASSERT_TRUE(condition)                                 \
    TEST_ASSERT((condition))

#define TEST_ASSERT_FALSE(condition)                                \
    TEST_ASSERT(!(condition))

#define TEST_ASSERT_NULL(pointer)                                   \
    TEST_ASSERT((pointer) == NULL)

#define TEST_ASSERT_NOT_NULL(pointer)                               \
    TEST_ASSERT((pointer) != NULL)

/* ============================================================================
 * Pointer Assertions
 * ========================================================================== */

#define TEST_ASSERT_PTR_EQUAL(expected, actual)                    \
    TEST_ASSERT((expected) == (actual))

#define TEST_ASSERT_PTR_NOT_EQUAL(expected, actual)                \
    TEST_ASSERT((expected) != (actual))


/*
 * Equality assertion.
 *
 * The values are converted to uintmax_t so that the assertion helper
 * can display the actual and expected values.
 */
#define TEST_ASSERT_EQUAL(expected, actual)                         \
    test_assert_equal(                                              \
        (uintmax_t)(expected),                                       \
        (uintmax_t)(actual),                                         \
        #expected,                                                   \
        #actual,                                                     \
        __FILE__,                                                    \
        __LINE__                                                      \
    )

#define TEST_ASSERT_NOT_EQUAL(expected, actual)                     \
    test_assert_not_equal(                                           \
        (uintmax_t)(expected),                                       \
        (uintmax_t)(actual),                                         \
        #expected,                                                   \
        #actual,                                                     \
        __FILE__,                                                    \
        __LINE__                                                      \
    )

/* ============================================================================
 * Public API
 * ========================================================================== */

void test_assert(
    bool        condition,
    const char *expression,
    const char *file,
    int         line
);

void test_assert_equal(
    uintmax_t   expected,
    uintmax_t   actual,
    const char *expected_expression,
    const char *actual_expression,
    const char *file,
    int         line
);

void test_assert_not_equal(
    uintmax_t   expected,
    uintmax_t   actual,
    const char *expected_expression,
    const char *actual_expression,
    const char *file,
    int         line
);

#ifdef __cplusplus
}
#endif

#endif /* TEST_ASSERT_H */
