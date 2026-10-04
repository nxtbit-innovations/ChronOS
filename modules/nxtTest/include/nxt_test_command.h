/******************************************************************************
 * @file    nxt_test_command.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Host-command protocol for controlling the NxtTest framework.
 *
 * @details
 * Defines request and response packets used to initialize the registry, list
 * tests, run one or all tests, query state/results, and clear the last result.
 * The processor itself is transport-agnostic despite residing under the RTT
 * source directory.
 *
 * @note Command processing is synchronous; RUN and RUN_ALL do not return until
 *       the selected test execution completes.
 *
 * @warning Callers must provide valid output storage required by the selected
 *          command. Individual handlers do not consistently validate @p data
 *          and @p length before dereferencing them.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/
#ifndef NXT_TEST_COMMAND_H
#define NXT_TEST_COMMAND_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_test.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Commands recognized by the host-command protocol. */
typedef enum
{
    NXT_TEST_CMD_NONE = 0,   /**< Invalid/no command. */
    NXT_TEST_CMD_INIT,       /**< Reinitialize and register built-in tests. */
    NXT_TEST_CMD_LIST,       /**< Serialize registered IDs and names. */
    NXT_TEST_CMD_RUN,        /**< Run the requested test ID. */
    NXT_TEST_CMD_RUN_ALL,    /**< Run every registered built-in ID. */
    NXT_TEST_CMD_GET_STATE,  /**< Return current framework status. */
    NXT_TEST_CMD_GET_RESULT, /**< Return the most recent context data. */
    NXT_TEST_CMD_CLEAR_RESULT, /**< Reset the context if it is not running. */
    NXT_TEST_CMD_RESET,      /**< Reserved kernel-reset command; unsupported. */
    NXT_TEST_CMD_MAX         /**< Sentinel; not a valid command. */
} nxt_test_command_id_t;

/** @brief One host command request. */
typedef struct
{
    uint32_t sequence;       /**< Host sequence copied into the response. */
    nxt_test_command_id_t id; /**< Requested operation. */

    union {
        struct {
            nxt_test_id_t test_id; /**< Test selected by NXT_TEST_CMD_RUN. */
        } run;
    } param; /**< Command-specific request parameters. */

} nxt_test_command_t;

/** @brief Command-dispatch and execution result codes. */
typedef enum
{
    NXT_TEST_CMD_PASS = 0, /**< Reserved pass result. */
    NXT_TEST_CMD_OK,       /**< Command completed successfully. */
    NXT_TEST_CMD_INVALID,  /**< Command ID is not dispatched. */
    NXT_TEST_CMD_FAILED,   /**< Command processing failed. */
    NXT_TEST_CMD_BUSY,     /**< Framework is busy. */
    NXT_TEST_CMD_NOT_FOUND, /**< Requested test was not registered. */
    NXT_TEST_CMD_ERROR,    /**< Unspecified command error. */
} nxt_test_command_status_t;

/** @brief Fixed response metadata and command-specific result payload. */
typedef struct
{
    uint32_t sequence; /**< Sequence copied from the command request. */
    uint32_t command;  /**< Command identifier being answered. */
    uint32_t status;   /**< Command status or, for GET_STATE, test status. */
    uint32_t length;   /**< Valid size of the embedded response payload. */

    union {
        struct {
            uint32_t count; /**< Number of registered tests. */
        } list;

        struct {
            uint32_t test_id;       /**< Executed test identifier. */
            uint32_t test_status;   /**< Final nxt_test_status_t value. */
            uint32_t assertions;    /**< Assertions evaluated. */
            uint32_t failures;      /**< Failed assertions. */
            uint32_t runtime_ticks; /**< Unsigned end-minus-start tick delta. */
            uint32_t failed_line;   /**< First failing source line. */
        } result;

        struct {
            uint32_t total_tests; /**< Registered tests executed by RUN_ALL. */
            uint32_t passed;      /**< Tests ending in PASSED. */
            uint32_t failed;      /**< Tests ending in any other state. */
        } stats;
    } data; /**< Command-specific response fields. */

} nxt_test_response_t;

/**
 * @brief Initialize command-processor state.
 *
 * @warning Declared by this interface but not implemented in the component.
 */
void nxt_test_command_init(void);

/**
 * @brief Dispatch one host command to its synchronous handler.
 *
 * @param[in]  command  Command request; must not be NULL.
 * @param[out] response Response object; must not be NULL.
 * @param[out] data     Optional external payload buffer used by LIST/RESULT.
 * @param[out] length   Receives external payload length where applicable.
 *
 * @retval true  A matching handler reported success.
 * @retval false Required command/response pointers were NULL, no handler
 *               matched, or the selected handler reported failure.
 *
 * @details The response is zeroed and seeded with request sequence, command,
 * and INVALID status before table lookup. RESET has no table entry.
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
