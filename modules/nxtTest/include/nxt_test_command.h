/******************************************************************************
 * @file    nxt_test_command.h
 *
 * @brief   NxtCore test command processor.
 *
 * Handles commands received from external
 * test host through RTT.
 *
 ******************************************************************************/
#ifndef NXT_TEST_COMMAND_H
#define NXT_TEST_COMMAND_H


#include <stdint.h>
#include <stdbool.h>
#include "nxt_test.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Command IDs
 * ========================================================================== */
typedef enum
{
    NXT_TEST_CMD_NONE = 0,

    /* Framework control */
    NXT_TEST_CMD_INIT,
    NXT_TEST_CMD_LIST,
    NXT_TEST_CMD_RUN,
    NXT_TEST_CMD_RUN_ALL,
    NXT_TEST_CMD_GET_STATE,
    NXT_TEST_CMD_GET_RESULT,
    NXT_TEST_CMD_CLEAR_RESULT,

    /* Kernel control */
    NXT_TEST_CMD_RESET,

    NXT_TEST_CMD_MAX
} nxt_test_command_id_t;


/* ============================================================================
 * Command Packet
 * ========================================================================== */
typedef struct
{
    uint32_t sequence;
    nxt_test_command_id_t id;

    union {
        struct {
            nxt_test_id_t test_id;
        } run;
    } param;

} nxt_test_command_t;



/* ============================================================================
 * Response Status
 * ========================================================================== */

typedef enum
{
    NXT_TEST_CMD_PASS = 0,
    NXT_TEST_CMD_OK,
    NXT_TEST_CMD_INVALID,
    NXT_TEST_CMD_FAILED,
    NXT_TEST_CMD_BUSY,
    NXT_TEST_CMD_NOT_FOUND,
    NXT_TEST_CMD_ERROR,
} nxt_test_command_status_t;


/* ============================================================================
 * Response Packet
 * ========================================================================== */

typedef struct
{
    /* Match command request */
    uint32_t sequence;

    /* Command response type */
    uint32_t command;

    /* Execution status */
    uint32_t status;

    /* Payload length */
    uint32_t length;

    union {
        /* Test list response */
        struct {
            uint32_t count;
        } list;

        /* Test execution result */
        struct {
            uint32_t test_id;
            uint32_t test_status;
            uint32_t assertions;
            uint32_t failures;
            uint32_t runtime_ticks;
            uint32_t failed_line;
        } result;

        /* Generic statistics */
        struct {
            uint32_t total_tests;
            uint32_t passed;
            uint32_t failed;
        } stats;
    } data;

} nxt_test_response_t;


/* ============================================================================
 * API
 * ========================================================================== */

/**
 * @brief Initialize command processor
 */
void nxt_test_command_init(void);


/**
 * @brief Process command
 */
bool nxt_test_command_process(
  const nxt_test_command_t  *command,
        nxt_test_response_t *response,
        uint8_t  *data,
        uint16_t *length);


#ifdef __cplusplus
}
#endif


#endif
