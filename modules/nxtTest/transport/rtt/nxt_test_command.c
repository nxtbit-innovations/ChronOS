/******************************************************************************
 * @file    nxt_test_command.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   NxtCore test command processor.
 *
 * @details
 * Dispatches in-memory command packets to synchronous framework operations and
 * formats fixed response metadata plus optional external payload bytes. The
 * code has no direct RTT dependency despite its source-directory placement.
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
 * @note RUN_ALL iterates the complete built-in test-ID range and executes only
 *       descriptors currently present in the framework registry.
 *
 * @warning The NONE command matches the zero-initialized table slot and would
 *          call a NULL handler. LIST and GET_RESULT also assume non-NULL data
 *          and length pointers; GET_RESULT currently copies pointer bytes to a
 *          local pointer variable rather than into the caller's data buffer.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *****************************************************************************/

#include "nxt_test_command.h"
#include "nxt_test.h"

#include <stdio.h>
#include <string.h>

/** @brief Hard-coded maximum external payload used by the LIST handler. */
#define NXT_TEST_MESSAGE_DATA_SIZE    1024U

/* ============================================================================
 * Internal Types
 * ==========================================================================
 */

/**
 * @brief Internal command-handler signature.
 *
 * @param[in]  cmd      Command being handled.
 * @param[out] response Fixed response object.
 * @param[out] data     Optional external payload storage.
 * @param[out] length   External payload length.
 *
 * @retval true  Command-specific processing succeeded.
 * @retval false Command-specific processing failed.
 */
typedef bool (*nxt_test_command_handler_t)
(
    const 
    nxt_test_command_t  *cmd,
    nxt_test_response_t *response,
    uint8_t             *data,
    uint16_t            *length
);


/** @brief Dispatch-table entry indexed by command ID. */
typedef struct
{
    uint32_t id; /**< Command identifier expected by this entry. */
    nxt_test_command_handler_t handler; /**< Synchronous command callback. */
} nxt_test_command_entry_t;


/* =====================================================================
 * Forward declarations
 * =================================================================== */
static bool nxt_cmd_init(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);

static bool nxt_cmd_list(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);


static bool nxt_cmd_run(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);


static bool nxt_cmd_run_all(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);


static bool nxt_cmd_get_state(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);


static bool nxt_cmd_get_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);


static bool nxt_cmd_clear_result(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length);

/* ============================================================================
 * Command Table
 * ==========================================================================
 */

/** @brief Sparse designated command-dispatch table. */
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


/** @brief Number of array slots through the highest designated command. */
#define COMMAND_COUNT \
(sizeof(command_table)/sizeof(command_table[0]))

/* =====================================================================
 * Dispatcher
 * =================================================================== */

/* Zero response metadata, copy request identity, then linearly dispatch the
 * first matching table ID. Only command/response pointers are validated. */
bool nxt_test_command_process(
        const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t  *data,
        uint16_t *length)
{

    uint32_t i;

    if(cmd == NULL || response == NULL) {
        return false;
    }

    memset(response,0,sizeof(*response));

    response->sequence = cmd->sequence;
    response->command  = cmd->id;
    response->status   = NXT_TEST_CMD_INVALID;

    printf("Test command processing");

    for(i = 0; i < COMMAND_COUNT; i++) {
        if(command_table[i].id == cmd->id) {
            return command_table[i].handler(
                    cmd,
                    response,
                    data,
                    length);
        }
    }

    return false;
}

/* ============================================================================
 * INIT TESTS
 * ==========================================================================
 */
/**
 * @brief Reinitialize the framework registry.
 *
 * @retval true Always; response status becomes NXT_TEST_CMD_OK.
 */
static bool nxt_cmd_init(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{
    (void)cmd;

    printf("test init \r\n");

    nxt_test_init();

    response->status = NXT_TEST_CMD_OK;

    return true;
}

/* ============================================================================
 * LIST TESTS
 * ==========================================================================
 */
/**
 * @brief Serialize each registered test as ID, name length, and name bytes.
 *
 * @details Names are emitted without null terminators. The function bounds the
 * aggregate output against NXT_TEST_MESSAGE_DATA_SIZE, not caller capacity.
 *
 * @retval true  Every registered entry fit in the payload limit.
 * @retval false The fixed payload limit was exceeded.
 */
static bool nxt_cmd_list(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{
    (void)cmd;

    uint16_t offset = 0U;
    uint16_t name_length;
    uint16_t id;

    printf("test list \r\n");

    for(id = 1; id < NXT_TEST_MAX; id++) {

        const nxt_test_t *cur_test_t = nxt_test_find(id);
        if (cur_test_t == NULL) {
            continue;
        }

        name_length = (uint16_t)strlen(cur_test_t->name);

        /*
         * Check that the complete entry fits:
         *   test id     : 2 bytes
         *   name length : 2 bytes
         *   name        : name_length bytes
         */
        if ((uint32_t)offset +
            sizeof(cur_test_t->id) +
            sizeof(name_length) +
            name_length >
            NXT_TEST_MESSAGE_DATA_SIZE)
        {
            response->status = NXT_TEST_CMD_FAILED;
            response->length = 0U;
            *length = 0U;

            return false;
        }

        /* Test ID */
        memcpy( &data[offset],  &cur_test_t->id, sizeof(cur_test_t->id));
        offset += sizeof(cur_test_t->id);

        /* Test name length */
        memcpy(&data[offset], &name_length, sizeof(name_length));
        offset += sizeof(name_length);

        /* Test name, The terminating '\0' is intentionally not transmitted. */
        memcpy(&data[offset], cur_test_t->name, name_length);
        offset += name_length;

        printf(
            "\tTest: id:%u, name:%s, length:%u\r\n",
            (unsigned)cur_test_t->id,
            cur_test_t->name,
            (unsigned)name_length
        );
    }

    *length = offset;

    response->status = NXT_TEST_CMD_OK;
    response->length = sizeof(response->data.list);
    response->data.list.count =  nxt_test_get_count();

    return true;
}

/* ============================================================================
 * RUN SINGLE TEST
 * ==========================================================================
 */
/**
 * @brief Run one requested test and fill the embedded result structure.
 *
 * @retval true The command was handled, including the not-found response.
 */
static bool nxt_cmd_run(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{

    nxt_test_id_t id;

    id = (nxt_test_id_t)cmd->param.run.test_id;

    printf("test run \r\n");

    if(nxt_test_find(id) == NULL){
        response->status = NXT_TEST_CMD_NOT_FOUND;
        return true;
    }

    nxt_test_run(id);

    const nxt_test_context_t *ctx;


    ctx = nxt_test_get_context();

    response->status = NXT_TEST_CMD_OK;
    response->length = sizeof(response->data.result);


    response->data.result.test_id = id;
    response->data.result.test_status  = ctx->status;

    response->data.result.assertions = ctx->assert_count;
    response->data.result.failures   = ctx->failure_count;
    response->data.result.runtime_ticks  =  ctx->end_tick - ctx->start_tick;
    response->data.result.failed_line  =  ctx->failed_line;

    return true;
}



/* ============================================================================
 * RUN ALL TESTS
 * ==========================================================================
 */


/**
 * @brief Execute every registered built-in ID and summarize final states.
 *
 * @retval true Always after the synchronous run completes.
 */
static bool nxt_cmd_run_all(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{

    uint32_t id;

    uint32_t passed = 0;
    uint32_t failed = 0;
    uint32_t total = 0;

    (void)cmd;

    printf("test run all \r\n");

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

    response->status = NXT_TEST_CMD_OK;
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
/**
 * @brief Return the current test status in the command-status field.
 *
 * @retval true Always.
 */
static bool nxt_cmd_get_state(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{

    (void)cmd;

    printf("test get state \r\n");

    const nxt_test_context_t *ctx;

    ctx = nxt_test_get_context();

    response->status = ctx->status;

    return true;
}

/* ============================================================================
 * GET LAST RESULT
 * ==========================================================================
 */

/**
 * @brief Attempt to return the current context pointer representation.
 *
 * @warning The current memcpy destination is &data, so it overwrites only the
 *          local pointer variable. No bytes are copied into caller storage.
 *
 * @retval true Always.
 */
static bool nxt_cmd_get_result(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{

    (void)cmd;

    const nxt_test_context_t *ctx;

    printf("test get result \r\n");

    ctx = nxt_test_get_context();

    if (data == NULL || length == NULL) {
        response->status = NXT_TEST_CMD_INVALID;
        return false;
    }

    memcpy(data, ctx, sizeof(*ctx));
    *length = sizeof(*ctx);

    response->status =  NXT_TEST_CMD_OK;

    return true;
}


/* ============================================================================
 * CLEAR RESULT
 * ==========================================================================
 */
/**
 * @brief Request context clearing and report command success.
 *
 * @note Clearing is ignored by the framework while a test is RUNNING.
 *
 * @retval true Always.
 */
static bool nxt_cmd_clear_result(
  const nxt_test_command_t *cmd,
        nxt_test_response_t *response,
        uint8_t *data,
        uint16_t *length)
{

    (void)cmd;

    printf("test clear result \r\n");
    nxt_test_reset_context();

    response->status = NXT_TEST_CMD_OK;
    
    return true;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
