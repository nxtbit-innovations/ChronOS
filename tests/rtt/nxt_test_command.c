/******************************************************************************
 * @file    nxt_test_command.c
 *
 * @brief   NxtCore test command processor.
 *
 * No transport dependency.
 *
 * Supported:
 *
 *  - List available tests
 *  - Run single test
 *  - Run all tests
 *  - Get framework state
 *  - Get last result
 *  - Clear result
 *
 *****************************************************************************/

#include "nxt_test_command.h"
#include "nxt_test.h"

#include <string.h>

/* ============================================================================
 * Internal Types
 * ==========================================================================
 */

typedef bool (*nxt_test_command_handler_t)
(
    const 
    nxt_test_command_t  *cmd,
    nxt_test_response_t *response
);


typedef struct
{
    uint32_t id;
    nxt_test_command_handler_t handler;
} nxt_test_command_entry_t;


/* =====================================================================
 * Forward declarations
 * =================================================================== */
static bool nxt_cmd_init(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);

static bool nxt_cmd_list(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);


static bool nxt_cmd_run(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);


static bool nxt_cmd_run_all(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);


static bool nxt_cmd_get_state(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);


static bool nxt_cmd_get_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);


static bool nxt_cmd_clear_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response);

/* ============================================================================
 * Command Table
 * ==========================================================================
 */

static const nxt_test_command_entry_t
command_table[] = {
    
    [NXT_TEST_CMD_INIT] = {
        .id = NXT_TEST_CMD_INIT,
        .handler = nxt_cmd_init
    },
    [NXT_TEST_CMD_LIST] = {
        .id = NXT_TEST_CMD_LIST,
        .handler = nxt_cmd_list
    },
    [NXT_TEST_CMD_RUN] = {
        .id = NXT_TEST_CMD_RUN,
        .handler = nxt_cmd_run
    },
    [NXT_TEST_CMD_RUN_ALL] = {
        .id = NXT_TEST_CMD_RUN_ALL,
        .handler = nxt_cmd_run_all
    },
    [NXT_TEST_CMD_GET_STATE] = {
        .id = NXT_TEST_CMD_GET_STATE,
        .handler = nxt_cmd_get_state
    },
    [NXT_TEST_CMD_GET_RESULT] = {
        .id = NXT_TEST_CMD_GET_RESULT,
        .handler = nxt_cmd_get_result
    },
    [NXT_TEST_CMD_CLEAR_RESULT] = {
        .id = NXT_TEST_CMD_CLEAR_RESULT,
        .handler = nxt_cmd_clear_result
    }
};


#define COMMAND_COUNT \
(sizeof(command_table)/sizeof(command_table[0]))

/* =====================================================================
 * Dispatcher
 * =================================================================== */

bool nxt_test_command_process(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    uint32_t i;

    if(cmd == NULL || response == NULL) {
        return false;
    }

    memset(response,0,sizeof(*response));

    response->sequence = cmd->sequence;
    response->command  = cmd->id;
    response->status   = NXT_TEST_CMD_INVALID;

    for(i = 0; i < COMMAND_COUNT; i++) {
        if(command_table[i].id == cmd->id) {
            return command_table[i].handler(
                    cmd,
                    response);
        }
    }

    return false;
}

/* ============================================================================
 * INIT TESTS
 * ==========================================================================
 */
static bool nxt_cmd_init(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{
    (void)cmd;

    nxt_test_init();

    response->status = NXT_TEST_CMD_PASS;

    return true;
}

/* ============================================================================
 * LIST TESTS
 * ==========================================================================
 */
static bool nxt_cmd_list(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    (void)cmd;

    response->status = NXT_TEST_CMD_PASS;
    response->length = sizeof(response->data.list);
    // response->data.list.count =  nxt_test_get_count();

    return true;
}

/* ============================================================================
 * RUN SINGLE TEST
 * ==========================================================================
 */
static bool nxt_cmd_run(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    nxt_test_id_t id;

    id = (nxt_test_id_t)cmd->param.run.test_id;


    if(nxt_test_find(id) == NULL){
        response->status = NXT_TEST_CMD_NOT_FOUND;
        return true;
    }

    nxt_test_run(id);

    const nxt_test_context_t *ctx;


    ctx = nxt_test_get_context();

    response->status = NXT_TEST_CMD_PASS;
    response->length = sizeof(response->data.result);


    response->data.result.test_id = id;
    response->data.result.test_status  = ctx->status;

    response->data.result.assertions = ctx->assert_count;
    response->data.result.failures   = ctx->failure_count;
    response->data.result.runtime_ticks  =  ctx->end_tick - ctx->start_tick;

    return true;
}



/* ============================================================================
 * RUN ALL TESTS
 * ==========================================================================
 */


static bool nxt_cmd_run_all(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    uint32_t id;

    uint32_t passed = 0;
    uint32_t failed = 0;
    uint32_t total = 0;

    (void)cmd;

    for(id = 1; id < NXT_TEST_MAX; id++) {

        if(nxt_test_find(id)) {

            total++;
            nxt_test_run((nxt_test_id_t)id);


            const nxt_test_context_t *ctx;

            ctx = nxt_test_get_context();

            if(ctx->status ==  NXT_TEST_PASSED) {
                passed++;
            }
            else {
                failed++;
            }
        }
    }

    response->status = NXT_TEST_CMD_PASS;
    response->length = sizeof(response->data.stats);
    response->data.stats.total_tests  = total;
    response->data.stats.passed = passed;
    response->data.stats.failed = failed;

    return true;
}

/* ============================================================================
 * GET CURRENT STATE
 * ==========================================================================
 */
static bool nxt_cmd_get_state(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    (void)cmd;


    const nxt_test_context_t *ctx;

    ctx = nxt_test_get_context();

    response->status = NXT_TEST_CMD_PASS;
    // response->data.state = ctx->status;

    return true;
}

/* ============================================================================
 * GET LAST RESULT
 * ==========================================================================
 */

static bool nxt_cmd_get_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    (void)cmd;

    const nxt_test_context_t *ctx;


    ctx = nxt_test_get_context();

    response->status =  NXT_TEST_CMD_PASS;

    // response->data.result.status =  ctx->status;
    // response->data.result.assertions =
    //     ctx->assert_count;
    // response->data.result.failures =
    //     ctx->failure_count;
    // response->data.result.failed_line =
    //     ctx->failed_line;

    return true;
}


/* ============================================================================
 * CLEAR RESULT
 * ==========================================================================
 */
static bool nxt_cmd_clear_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response)
{

    (void)cmd;

    // nxt_test_reset_result();

    response->status = NXT_TEST_CMD_PASS;
    
    return true;
}