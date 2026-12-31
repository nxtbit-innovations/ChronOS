/******************************************************************************
 * @file    test_assert.c
 * @author  NxtCore-SRT
 *
 * @brief   Common assertion helpers for NxtCore host-side tests.
 *
 * @details
 * Implements the lightweight assertion interface used by NxtCore CTest
 * test cases.
 *
 ******************************************************************************/

/* ============================================================================
 * Includes
 * ========================================================================== */

#include "test_assert.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

/* ============================================================================
 * Public Functions
 * ========================================================================== */

void test_assert(
    bool        condition,
    const char *expression,
    const char *file,
    int         line
)
{
    if (!condition)
    {
        fprintf(
            stderr,
            "TEST ASSERTION FAILED: %s:%d: %s\n",
            file,
            line,
            expression
        );

        assert(condition);
    }
}

void test_assert_equal(
    uintmax_t   expected,
    uintmax_t   actual,
    const char *expected_expression,
    const char *actual_expression,
    const char *file,
    int         line
)
{
    if (expected != actual)
    {
        fprintf(
            stderr,
            "TEST ASSERTION FAILED: %s:%d\n"
            "    Expected: %" PRIuMAX " (%s)\n"
            "    Actual:   %" PRIuMAX " (%s)\n",
            file,
            line,
            expected,
            expected_expression,
            actual,
            actual_expression
        );

        assert(expected == actual);
    }
}

void test_assert_not_equal(
    uintmax_t   expected,
    uintmax_t   actual,
    const char *expected_expression,
    const char *actual_expression,
    const char *file,
    int         line
)
{
    if (expected == actual)
    {
        fprintf(
            stderr,
            "TEST ASSERTION FAILED: %s:%d\n"
            "    Expected values to differ\n"
            "    Value: %" PRIuMAX "\n"
            "    Left:  %s\n"
            "    Right: %s\n",
            file,
            line,
            actual,
            expected_expression,
            actual_expression
        );

        assert(expected != actual);
    }
}

