/******************************************************************************
 * @file    nxt_test.c
 * @author  NxtCore-SRT
 * @brief   Kernel test framework.
 ******************************************************************************/

#include "nxt_test.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

#include <string.h>

/* ============================================================================
 * Test Registry
 * ========================================================================== */

static const nxt_test_t *g_test_table[NXT_TEST_MAX_COUNT];

static uint32_t g_test_count = 0;

/* ============================================================================
 * Runtime Context
 * ========================================================================== */

static nxt_test_context_t g_test_ctx;

extern void nxt_test_event_flags_register(void);
extern void nxt_test_mutex_register(void);
extern void nxt_test_scheduler_register(void);
extern void nxt_test_list_register(void);
extern void nxt_test_task_register(void);
extern void nxt_test_timer_register(void);
extern void nxt_test_security_register(void);

/* ============================================================================
 * Framework
 * ========================================================================== */

NXT_SECTION_TEST
void nxt_test_init(void) {
    memset(&g_test_ctx, 0, sizeof(g_test_ctx));

    g_test_count = 0;

    // nxt_test_event_flags_register();
    // nxt_test_mutex_register();
    nxt_test_scheduler_register();
    nxt_test_list_register();
    nxt_test_task_register();
    // nxt_test_timer_register();
    // nxt_test_security_register();
}

NXT_SECTION_TEST
bool nxt_test_register(const nxt_test_t *test)
{
    uint32_t i;

    if (test == NULL) {
        return false;
    }

    if (test->run == NULL) {
        return false;
    }

    /* Prevent duplicate IDs */
    for (i = 0; i < g_test_count; i++) {
        if (g_test_table[i]->id == test->id) {
            return false;
        }
    }

    if (g_test_count >= NXT_TEST_MAX_COUNT) {
        return false;
    }

    g_test_table[g_test_count++] = test;

    return true;
}

NXT_SECTION_TEST
const nxt_test_t *nxt_test_find(nxt_test_id_t id)
{
    uint32_t i;

    for (i = 0; i < g_test_count; i++) {
        if (g_test_table[i]->id == id) {
            return g_test_table[i];
        }
    }

    return NULL;
}

NXT_SECTION_TEST
const nxt_test_context_t *nxt_test_get_context(void)
{
    return &g_test_ctx;
}

NXT_SECTION_TEST
void nxt_test_reset_context(void) 
{
    if (g_test_ctx.status != NXT_TEST_RUNNING){
        memset(&g_test_ctx, 0, sizeof(g_test_ctx));
    }
}

/* ============================================================================
 * Assertions
 * ========================================================================== */
NXT_SECTION_TEST
void nxt_test_assert(
        bool condition,
        const char *expression,
        const char *file,
        uint32_t line)
{
    (void)expression;

    g_test_ctx.assert_count++;

    if (condition) {
        return;
    }

    g_test_ctx.failure_count++;

    /* Record first failure only */
    if (g_test_ctx.failure_count == 1) {
        g_test_ctx.failed_file = file;
        g_test_ctx.failed_line = line;
    }

    g_test_ctx.status = NXT_TEST_FAILED;
}

/* ============================================================================
 * Execute Test
 * ========================================================================== */
NXT_SECTION_TEST
void nxt_test_run(nxt_test_id_t id)
{
    const nxt_test_t *test;

    test = nxt_test_find(id);

    if (test == NULL) {
        return;
    }

    memset(&g_test_ctx, 0, sizeof(g_test_ctx));

    g_test_ctx.test = test;
    g_test_ctx.status = NXT_TEST_RUNNING;

    g_test_ctx.start_tick = nxt_kernel_get_tick();

    if (test->setup != NULL) {
        test->setup();
    }

    test->run();

    if (test->teardown != NULL) {
        test->teardown();
    }

    /* If no assertion failed, mark PASS */
    if (g_test_ctx.status == NXT_TEST_RUNNING) {
        g_test_ctx.status = NXT_TEST_PASSED;
    }

    g_test_ctx.end_tick = nxt_kernel_get_tick();
}

/* ============================================================================
 * Get Registered Tests count
 * ========================================================================== */
NXT_SECTION_TEST
uint32_t nxt_test_get_count(void)
{
    return g_test_count;
}
