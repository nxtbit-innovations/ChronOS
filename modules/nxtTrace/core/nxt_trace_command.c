/******************************************************************************
 * @file    nxt_trace_command.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 1.0.0
 * @brief   Implements NxtTrace command dispatch and response generation.
 *
 * @details
 * Maps decoded fixed-size commands to handlers, maintains one shared generic
 * response, streams object information through the control channel, and
 * optionally bridges commands into NxtTest.
 *
 * @note
 * Command processing is synchronous and emits diagnostic output with printf().
 * The caller is responsible for receiving and framing command bytes.
 *
 * @warning
 * Shared command state and the test-message buffer are not synchronized.
 * Sequence tracking is not updated during processing. Object-list completion
 * currently dereferences the null iterator left after enumeration.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_trace_command.h"

#include "nxt_trace.h"
#include "nxt_object.h"
#include "nxt_trace_message.h"
#include "nxt_channel.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#if CONFIG_NXT_TEST_ENABLE
#include "nxt_test_command.h"
#endif

#include <string.h>

/** @brief Scratch-buffer capacity used for NxtTest response data, in bytes. */
#define NXT_TEST_MESSAGE_DATA_SIZE    1024U


/** @brief Shared payload scratch buffer used by the optional NxtTest handler. */
static uint8_t  g_msg_data[NXT_TEST_MESSAGE_DATA_SIZE];
/*
 * ============================================================================
 * Internal State
 * ============================================================================
 */

/*
 * Last successfully received command sequence.
 *
 * A sequence number is used to detect duplicate commands.
 */
/**
 * @brief Stored sequence used by the sequence-query APIs.
 * @note The current implementation resets this value but never advances it.
 */
static uint32_t
nxt_trace_last_sequence;


/*
 * Latest command response.
 */
/** @brief Shared response overwritten by each processed command. */
static nxt_trace_response_t
nxt_trace_response;


/*
 * ============================================================================
 * Forward Declarations
 * ============================================================================
 */

/**
 * @brief Enables trace recording and completes the command successfully.
 * @param[in] command START command being processed.
 * @retval true Always.
 */
static bool
nxt_trace_command_handle_start(
    const nxt_trace_command_t *command);

/**
 * @brief Disables trace recording and completes the command successfully.
 * @param[in] command STOP command being processed.
 * @retval true Always.
 */
static bool
nxt_trace_command_handle_stop(
    const nxt_trace_command_t *command);

/**
 * @brief Acknowledges CLEAR_BUFFER without clearing any buffer.
 * @param[in] command CLEAR_BUFFER command being processed.
 * @retval true Always.
 */
static bool
nxt_trace_command_handle_clear_buffer(
    const nxt_trace_command_t *command);

/**
 * @brief Rejects event-mask configuration as unsupported.
 * @param[in] command SET_EVENT_MASK command being processed.
 * @retval false Always.
 */
static bool
nxt_trace_command_handle_set_event_mask(
    const nxt_trace_command_t *command);

/**
 * @brief Streams headers for all registered task objects.
 * @param[in] command Object-list command and response sequence.
 * @return Result returned by nxt_trace_command_send_object_list().
 */
static bool
nxt_trace_command_handle_get_task_list(
    const nxt_trace_command_t *command);

/**
 * @brief Streams headers for all registered mutex objects.
 * @param[in] command Object-list command and response sequence.
 * @return Result returned by nxt_trace_command_send_object_list().
 */
static bool
nxt_trace_command_handle_get_mutex_list(
    const nxt_trace_command_t *command);

/**
 * @brief Streams headers for all registered timer objects.
 * @param[in] command Object-list command and response sequence.
 * @return Result returned by nxt_trace_command_send_object_list().
 */
static bool
nxt_trace_command_handle_get_timer_list(
    const nxt_trace_command_t *command);

/**
 * @brief Streams headers for all registered queue objects.
 * @param[in] command Object-list command and response sequence.
 * @return Result returned by nxt_trace_command_send_object_list().
 */
static bool
nxt_trace_command_handle_get_queue_list(
    const nxt_trace_command_t *command);

#if CONFIG_NXT_TEST_ENABLE
/**
 * @brief Translates and executes an NxtTest command.
 * @param[in] command Trace command containing the test command in param0 and
 *                    test ID in param1.
 * @return Result of the final trace-message write.
 * @note The current message writer always returns true.
 */
static bool
nxt_trace_command_handle_test(
    const nxt_trace_command_t *command);

#endif

static bool
nxt_trace_command_handle_firmware_test(
    const nxt_trace_command_t *command);

const char *nxt_firmware_test_id(void) __attribute__((weak));

const char *nxt_firmware_test_id(void)
{
    return NULL;
}

/*
 * ============================================================================
 * Command Table
 * ============================================================================
 */

/** @brief Associates one command identifier with its handler. */
typedef struct
{
    nxt_trace_command_id_t id; /**< Command identifier for this entry. */
    nxt_trace_command_handler_t handler; /**< Handler, or NULL if unsupported. */

} nxt_trace_command_entry_t;


/*
 * Static command dispatch table.
 */
/**
 * @brief Indexed command dispatch table.
 * @note The semaphore-list slot has no initializer and therefore no handler.
 */
static const nxt_trace_command_entry_t
nxt_trace_command_table[NXT_TRACE_CMD_COUNT] =
{
    [NXT_TRACE_CMD_NONE] =
    {
        NXT_TRACE_CMD_NONE,
        NULL
    },

    [NXT_TRACE_CMD_START] =
    {
        NXT_TRACE_CMD_START,
        nxt_trace_command_handle_start
    },

    [NXT_TRACE_CMD_STOP] =
    {
        NXT_TRACE_CMD_STOP,
        nxt_trace_command_handle_stop
    },

    [NXT_TRACE_CMD_CLEAR_BUFFER] =
    {
        NXT_TRACE_CMD_CLEAR_BUFFER,
        nxt_trace_command_handle_clear_buffer
    },

#if CONFIG_NXT_TEST_ENABLE

    [NXT_TRACE_CMD_TEST] =
    {
        NXT_TRACE_CMD_TEST,
        nxt_trace_command_handle_test
    },
#endif
    [NXT_TRACE_CMD_FIRMWARE_TEST_ID] =
    {
        NXT_TRACE_CMD_FIRMWARE_TEST_ID,
        nxt_trace_command_handle_firmware_test
    },
    [NXT_TRACE_CMD_SET_EVENT_MASK] =
    {
        NXT_TRACE_CMD_SET_EVENT_MASK,
        nxt_trace_command_handle_set_event_mask
    },

    [NXT_TRACE_CMD_GET_TASK_LIST] =
    {
        NXT_TRACE_CMD_GET_TASK_LIST,
        nxt_trace_command_handle_get_task_list
    },

    [NXT_TRACE_CMD_GET_MUTEX_LIST] =
    {
        NXT_TRACE_CMD_GET_MUTEX_LIST,
        nxt_trace_command_handle_get_mutex_list
    },

    [NXT_TRACE_CMD_GET_TIMER_LIST] =
    {
        NXT_TRACE_CMD_GET_TIMER_LIST,
        nxt_trace_command_handle_get_timer_list
    },

    [NXT_TRACE_CMD_GET_QUEUE_LIST] =
    {
        NXT_TRACE_CMD_GET_QUEUE_LIST,
        nxt_trace_command_handle_get_queue_list
    }
};


/*
 * ============================================================================
 * Internal Response Helper
 * ============================================================================
 */

/**
 * @brief Publishes a result into the shared response.
 * @param[in] sequence Host correlation sequence.
 * @param[in] result Command result code.
 * @param[in] data0 First command-specific result word.
 * @param[in] data1 Second command-specific result word.
 *
 * The status field is assigned last, but no memory barrier is used.
 */
static void
nxt_trace_command_complete(
    uint32_t sequence,
    nxt_trace_result_t result,
    uint32_t data0,
    uint32_t data1)
{
    nxt_trace_response.sequence = sequence;

    nxt_trace_response.result = (int32_t)result;

    nxt_trace_response.data0 = data0;

    nxt_trace_response.data1 = data1;

    /*
     * Publish the response state last.
     */
    nxt_trace_response.status =
        (result == NXT_TRACE_RESULT_OK)
        ? NXT_TRACE_CMD_DONE
        : NXT_TRACE_CMD_ERROR;
}


/*
 * ============================================================================
 * Command Initialization
 * ============================================================================
 */

/* Reset the shared response and stored sequence state. */
void
nxt_trace_command_init(void)
{
    nxt_trace_last_sequence = 0U;

    memset(
        &nxt_trace_response,
        0,
        sizeof(nxt_trace_response));

    nxt_trace_response.status =
        NXT_TRACE_CMD_IDLE;
}


/*
 * ============================================================================
 * Sequence Validation
 * ============================================================================
 */

/* Compare without updating the stored sequence. */
bool
nxt_trace_command_is_new(
    uint32_t sequence)
{
    return (sequence != nxt_trace_last_sequence);
}


/*
 * ============================================================================
 * Get Last Sequence
 * ============================================================================
 */

/* Return the sequence value maintained by the command subsystem. */
uint32_t
nxt_trace_command_get_sequence(void)
{
    return nxt_trace_last_sequence;
}


/*
 * ============================================================================
 * Command Dispatch
 * ============================================================================
 */

/**
 * @brief Finds the handler stored at a command identifier's table index.
 * @param[in] id Command identifier to resolve.
 * @return Handler pointer, or NULL for an out-of-range or unsupported command.
 */
static nxt_trace_command_handler_t
nxt_trace_command_find_handler(
    nxt_trace_command_id_t id)
{
    if ((uint32_t)id >= NXT_TRACE_CMD_COUNT)
    {
        return NULL;
    }

    return nxt_trace_command_table[id].handler;
}


/*
 * ============================================================================
 * Process Command
 * ============================================================================
 */

/* Dispatch one decoded command and publish its generic response. */
bool
nxt_trace_command_process(
    const nxt_trace_command_t *command)
{
    nxt_trace_command_handler_t handler;

    if (command == NULL)
    {
        return false;
    }

    /*
     * Mark command as received.
     */
    nxt_trace_response.sequence =
        command->sequence;

    nxt_trace_response.status =
        NXT_TRACE_CMD_RECEIVED;

    nxt_trace_response.result =
        NXT_TRACE_RESULT_OK;

    nxt_trace_response.data0 = 0U;
    nxt_trace_response.data1 = 0U;


    /*
     * Find command handler.
     */
    handler =
        nxt_trace_command_find_handler(
            (nxt_trace_command_id_t)command->id);

    printf("Handler id: %d - p0:%d, p1:%d \r\n", command->id, command->param0, command->param1);

    if (handler == NULL)
    {
        nxt_trace_command_complete(
            command->sequence,
            NXT_TRACE_RESULT_INVALID_COMMAND,
            0U,
            0U);

        return false;
    }


    /*
     * Execute command.
     */
    return handler(command);
}


/*
 * ============================================================================
 * Get Response
 * ============================================================================
 */

/* Expose the internal response for immediate read-only use. */
const nxt_trace_response_t *
nxt_trace_command_get_response(void)
{
    return &nxt_trace_response;
}


/*
 * ============================================================================
 * Clear Response
 * ============================================================================
 */

/* Return the shared response to its idle representation. */
void
nxt_trace_command_clear_response(void)
{
    memset(
        &nxt_trace_response,
        0,
        sizeof(nxt_trace_response));

    nxt_trace_response.status =
        NXT_TRACE_CMD_IDLE;
}


/*
 * ============================================================================
 * START
 * ============================================================================
 */

static bool
nxt_trace_command_handle_start(
    const nxt_trace_command_t *command)
{
    (void)command;

    /*
     * Enable trace collection.
     */
    nxt_trace_enable();

    nxt_trace_command_complete(
        command->sequence,
        NXT_TRACE_RESULT_OK,
        0U,
        0U);

    return true;
}


/*
 * ============================================================================
 * STOP
 * ============================================================================
 */

static bool
nxt_trace_command_handle_stop(
    const nxt_trace_command_t *command)
{
    (void)command;

    /*
     * Disable trace collection.
     */
    nxt_trace_disable();

    nxt_trace_command_complete(
        command->sequence,
        NXT_TRACE_RESULT_OK,
        0U,
        0U);

    return true;
}


/*
 * ============================================================================
 * CLEAR BUFFER
 * ============================================================================
 */

static bool
nxt_trace_command_handle_clear_buffer(
    const nxt_trace_command_t *command)
{
    /*
     * For now the trace buffer itself is cleared by the
     * NxtTrace core.
     *
     * A dedicated API can be added later:
     *
     *      nxt_trace_clear();
     */

    (void)command;

    nxt_trace_command_complete(
        command->sequence,
        NXT_TRACE_RESULT_OK,
        0U,
        0U);

    return true;
}


/*
 * ============================================================================
 * SET EVENT MASK
 * ============================================================================
 */

static bool
nxt_trace_command_handle_set_event_mask(
    const nxt_trace_command_t *command)
{
    /*
     * Event mask implementation can be added when
     * NxtTrace event filtering is implemented.
     */

    (void)command;

    nxt_trace_command_complete(
        command->sequence,
        NXT_TRACE_RESULT_NOT_SUPPORTED,
        0U,
        0U);

    return false;
}

/*
 * ============================================================================
 * Write Response Message
 * ============================================================================
 */
/**
 * @brief Writes a message header followed by an optional payload.
 * @param[in] type Value from nxt_trace_message_type_t.
 * @param[in] flags Message flag bit mask.
 * @param[in] sequence Host correlation sequence.
 * @param[in] payload Payload bytes, or NULL when @p payload_length is zero.
 * @param[in] payload_length Number of payload bytes.
 * @retval true Always in the current implementation.
 *
 * @warning Header and payload are separate writes. Returned byte counts are
 *          ignored, so partial writes and invalid payload combinations are not
 *          reported to the caller.
 */
static bool nxt_trace_write_message(
    uint16_t type,
    uint32_t flags,
    uint32_t sequence,
    const void *payload,
    uint32_t payload_length)
{
    nxt_trace_message_header_t header;
    uint32_t  written;

    memset(&header, 0, sizeof(header));

    header.magic = NXT_TRACE_MESSAGE_MAGIC;
    header.version = NXT_TRACE_MESSAGE_VERSION;
    header.type = type;
    header.flags = flags;
    header.sequence = sequence;
    header.payload_length = payload_length;

    /*
     * Important:
     *
     * Ideally reserve the complete message in the circular buffer before
     * publishing anything. Do not publish the header separately from the
     * payload.
     */

    written = nxt_channel_write(
        NXT_CHANNEL_ID_CONTROL,
        (const uint8_t *)&header,
        sizeof(header)
    );

    printf("Written 1: %d \r\n", written);
    printf("Written payload: %d \r\n", payload_length);
    if ((payload != NULL) && (payload_length != 0U)) {
        written = nxt_channel_write(
            NXT_CHANNEL_ID_CONTROL,
            (const uint8_t *)payload,
            payload_length
        );
        printf("Written 2: %d \r\n", written);
    }
    return true;
}

/*
 * ============================================================================
 * OBJECT LIST HELPER
 * ============================================================================
 *
 * Sends information about objects of a particular type.
 *
 * IMPORTANT:
 *
 * This function does not transmit directly.
 *
 * The resulting object information is exposed through the command
 * response mechanism.
 *
 * If multiple objects need to be returned, a dedicated response
 * streaming API should be added later.
 */

/**
 * @brief Streams every registered object header of a requested type.
 * @param[in] command Command providing the response sequence.
 * @param[in] type Kernel object type to enumerate.
 * @retval true All message helper calls returned true.
 * @retval false A message helper call reported failure.
 *
 * @warning After normal enumeration, @c object is NULL but is dereferenced to
 *          populate the completion response. This also occurs for an empty
 *          registry, so current object-list commands have undefined behavior.
 */
static bool
nxt_trace_command_send_object_list(
    const nxt_trace_command_t *command,
    nxt_object_type_t type)
{
    nxt_object_header_t *object;
    bool message_result; 

    object = nxt_object_get_first(type);

    /* Send every matching object. */
    while (object != NULL)
    {
        printf("sending object: %d \r\n", object->id);
        message_result = nxt_trace_write_message(
            NXT_TRACE_MESSAGE_OBJECT_INFO,
            NXT_TRACE_MESSAGE_FLAG_NONE,
            command->sequence,
            object,
            sizeof(nxt_object_header_t)
        );

        if (!message_result) {
            nxt_trace_command_complete(
                command->sequence,
                NXT_TRACE_RESULT_ERROR,
                object->id,
                object->type);
            return false;
        }

        object = nxt_object_get_next(
            object,
            type
        );
    }

    /* Complete the response */
    nxt_trace_command_complete(
        command->sequence,
        NXT_TRACE_RESULT_OK,
        object->id,
        object->type);

    return true;
}


/*
 * ============================================================================
 * GET TASK LIST
 * ============================================================================
 */

static bool
nxt_trace_command_handle_get_task_list(
    const nxt_trace_command_t *command)
{
    return nxt_trace_command_send_object_list(
        command,
        NXT_OBJECT_TASK);
}


/*
 * ============================================================================
 * GET MUTEX LIST
 * ============================================================================
 */

static bool
nxt_trace_command_handle_get_mutex_list(
    const nxt_trace_command_t *command)
{
    return nxt_trace_command_send_object_list(
        command,
        NXT_OBJECT_MUTEX);
}


/*
 * ============================================================================
 * GET TIMER LIST
 * ============================================================================
 */

static bool
nxt_trace_command_handle_get_timer_list(
    const nxt_trace_command_t *command)
{
    return nxt_trace_command_send_object_list(
        command,
        NXT_OBJECT_TIMER);
}


/*
 * ============================================================================
 * GET QUEUE LIST
 * ============================================================================
 */

static bool
nxt_trace_command_handle_get_queue_list(
    const nxt_trace_command_t *command)
{
    return nxt_trace_command_send_object_list(
        command,
        NXT_OBJECT_QUEUE);
}


/*
 * ============================================================================
 * TEST COMMAND
 * ============================================================================
 */

#if CONFIG_NXT_TEST_ENABLE
static bool
nxt_trace_command_handle_test(
    const nxt_trace_command_t *command)
{
    nxt_test_command_t test_command;
    nxt_test_response_t test_response;

    uint16_t msg_length = 0;

    bool result;

    /* Clear command/response structures. */
    memset(&test_command,  0, sizeof(test_command));
    memset(&test_response, 0, sizeof(test_response));
    memset(&g_msg_data,    0, sizeof(g_msg_data));

    /* Translate NxtTrace command into NxtTest command. */
    test_command.sequence = command->sequence;
    test_command.id = (nxt_test_command_id_t)command->param0;
    test_command.param.run.test_id = command->param1;

    /* Execute test command. */
    result = nxt_test_command_process(
            &test_command,
            &test_response,
            g_msg_data,
            &msg_length);

    if( msg_length > 0u) {
        result = nxt_trace_write_message(
            NXT_TRACE_MESSAGE_TEST_RESPONSE,
            NXT_TRACE_MESSAGE_FLAG_NONE,
            command->sequence,
            g_msg_data,
            msg_length
        );
    } else{
        result = nxt_trace_write_message(
            NXT_TRACE_MESSAGE_TEST_RESPONSE,
            NXT_TRACE_MESSAGE_FLAG_NONE,
            command->sequence,
            &test_response,
            sizeof(test_response)
        );        
    }

    /*
     * Return basic result through the generic response.
     *
     * Detailed test response data should eventually be
     * transmitted through the response channel.
     */
    nxt_trace_command_complete(
        command->sequence,
        result
            ? NXT_TRACE_RESULT_OK
            : NXT_TRACE_RESULT_ERROR,
        sizeof(test_response),
        0U);

    return result;
}

#endif /* NXT_CONFIG_TEST_ENABLE */

static bool
nxt_trace_command_handle_firmware_test(
    const nxt_trace_command_t *command
){
    const char *test_id = nxt_firmware_test_id();

    uint16_t msg_length;
    bool result;

    if (test_id == NULL) {
        nxt_trace_command_complete(
            command->sequence,
            NXT_TRACE_RESULT_ERROR,
            0U,
            0U);
        return false;
    }

    msg_length = (uint16_t)strlen(test_id);

    result = nxt_trace_write_message(
        NXT_TRACE_MESSAGE_FIRMWARE_TEST_ID,
        NXT_TRACE_MESSAGE_FLAG_NONE,
        command->sequence,
        test_id,
        msg_length
    );

    /*
     * Complete the command after the response message
     * has been written.
     */
    nxt_trace_command_complete(
        command->sequence,
        result
            ? NXT_TRACE_RESULT_OK
            : NXT_TRACE_RESULT_ERROR,
        msg_length,
        0U
    );

    return result;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
