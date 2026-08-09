/**
 * ============================================================================
 * @file    nxt_trace_rtt.c
 *
 * @brief   NxTrace RTT Transport Backend
 *
 * ============================================================================
 *
 * RTT (Real Time Transfer) provides a debugger communication channel
 * using the target RAM.
 *
 * Data flow:
 * Advantages:
 *
 *      - No UART required
 *      - No SWO pin required
 *      - High throughput
 *      - Simple host implementation
 *
 * Design:
 *      Single producer:
 *          CPU writes trace data
 *      Single consumer:
 *          Debugger reads trace data
 *
 * No locking required for normal debug use.
 * ============================================================================
 */

#include "nxt_api_section.h"
#include "nxt_object.h"
#include "nxt_trace_backend.h"
#include "nxt_config.h"
#include "nxt_trace_rtt.h"
#include "nxt_kernel.h"
#include "nxt_test_command.h"
#include "nxt_trace_message.h"

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>



#if (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_RTT)

/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */

#ifndef NXT_TRACE_RTT_BUFFER_SIZE
#define NXT_TRACE_RTT_BUFFER_SIZE      (24U * 256U)
#endif

#ifndef NXT_TRACE_RESPONSE_BUFFER_SIZE
#define NXT_TRACE_RESPONSE_BUFFER_SIZE (2U * 1024U)
#endif

#ifndef NXT_TRACE_RTT_ID 
#define NXT_TRACE_RTT_ID              "NxTrace RTT"
#endif

#ifndef NXT_TRACE_RTT_VERSION
#define NXT_TRACE_RTT_VERSION         0x00010000U
#endif

#ifndef NXT_TRACE_RTT_NAME
#define NXT_TRACE_RTT_NAME             "NxTrace"
#endif

#ifndef NXT_TRACE_RTT_RESPONCE_NAME
#define NXT_TRACE_RTT_RESPONCE_NAME    "NxResponse"
#endif

#ifndef NXT_TRACE_RTT_BUFFER_COUNT
#define NXT_TRACE_RTT_BUFFER_COUNT    2U
#endif

/* Trace Buffer indices */
#define NXT_TRACE_RTT_BUFFER_INDEX_EVENT     0U
#define NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE  1U

/*
 * ============================================================================
 * RTT Memory
 * ============================================================================
 * Keep RTT structures in RAM.
 * The linker script should keep .nxt_trace section.
 */

NXT_SECTION_TRACE
static uint8_t
nxt_rtt_memory_event[NXT_TRACE_RTT_BUFFER_SIZE]
__attribute__((aligned(4)));

NXT_SECTION_TRACE
static uint8_t
nxt_rtt_memory_response[NXT_TRACE_RESPONSE_BUFFER_SIZE]
__attribute__((aligned(4)));

NXT_SECTION_TRACE
static nxt_trace_rtt_buffer_t
nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_COUNT]
__attribute__((aligned(4)));

NXT_SECTION_TRACE
static nxt_trace_rtt_control_t
nxt_rtt_control
__attribute__((aligned(4)));


/*
 * ============================================================================
 * Memory Barrier
 * ============================================================================
 * Host will never see an index update before data.
 */
static inline void nxt_trace_memory_barrier(void)
{
    __asm volatile
    (
        "dmb sy"
        :
        :
        : "memory"
    );
}

/*
 * ============================================================================
 * Calculate free space in RTT buffer.
 * ============================================================================
 */
static uint32_t nxt_trace_rtt_get_free(
    const nxt_trace_rtt_buffer_t *buffer)
{
    uint32_t write;
    uint32_t read;

    write = buffer->write;
    read = buffer->read;

    if (write >= read){
        return (buffer->size - (write - read) - 1U);
    }

    return (read - write - 1U);
}

/*
 * ============================================================================
 * Write bytes into an RTT circular buffer.
 * ============================================================================
 */
static bool nxt_trace_rtt_buffer_write(
        nxt_trace_rtt_buffer_t *buffer,
        const uint8_t *data,
        uint32_t length)
{
    uint32_t write;
    uint32_t free;
    uint32_t first;

    if ((buffer == NULL) || (data == NULL) || (length == 0U)) {
        return false;
    }

    free = nxt_trace_rtt_get_free(buffer);
    if (length > free) {
        buffer->dropped += length;
        return false;
    }

    write = buffer->write;
    first = buffer->size - write;
    if (first >= length) {
        memcpy(&buffer->buffer[write], data, length);

        write += length;
        if (write >= buffer->size) {
            write = 0U;
        }
    }
    else {
        memcpy(&buffer->buffer[write], data, first);
        memcpy(&buffer->buffer[0], &data[first], length - first);

        write = length - first;
    }

    /* Make sure payload bytes are visible before publishing the producer index. */
    nxt_trace_memory_barrier();

    buffer->write = write;

    return true;
}

/*
 * ============================================================================
 * Initialize RTT backend
 * ============================================================================
 */
static void nxt_trace_rtt_init(void)
{
    /* Initialize RTT Memorys */
    memset( nxt_rtt_memory_event,    0, sizeof(nxt_rtt_memory_event));
    memset( nxt_rtt_memory_response, 0, sizeof(nxt_rtt_memory_response));

    /* Initialize RTT buffer */
    memset( &nxt_rtt_buffer,          0, sizeof(nxt_rtt_buffer));

    /* Initializing Event Buffer */
    memcpy(nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].name, NXT_TRACE_RTT_NAME, sizeof(NXT_TRACE_RTT_NAME));

    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].buffer = nxt_rtt_memory_event;
    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].size   = NXT_TRACE_RTT_BUFFER_SIZE;

    /* Initializing Response Buffer */
    memcpy(nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].name, NXT_TRACE_RTT_RESPONCE_NAME, sizeof(NXT_TRACE_RTT_RESPONCE_NAME));

    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].buffer = nxt_rtt_memory_response;
    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].size   = NXT_TRACE_RESPONSE_BUFFER_SIZE;

    /* Initialize RTT control */
    memset( &nxt_rtt_control, 0, sizeof(nxt_rtt_control));

    /* RTT identification string. */
    memcpy(nxt_rtt_control.id, NXT_TRACE_RTT_ID, sizeof(NXT_TRACE_RTT_ID));

    nxt_rtt_control.version = NXT_TRACE_RTT_VERSION;
    nxt_rtt_control.size    = sizeof(nxt_trace_rtt_control_t);

    nxt_rtt_control.buffer_count = NXT_TRACE_RTT_BUFFER_COUNT;
    nxt_rtt_control.buffers =  &nxt_rtt_buffer[0];
}


/*
 * ============================================================================
 * Write RTT Data - Event Buffer
 * ============================================================================
 */
static bool nxt_trace_rtt_write(
        const uint8_t *data,
        uint32_t length) 
{
    if (!nxt_rtt_control.status.enabled) {
        return false;
    }

    return nxt_trace_rtt_buffer_write(
            &nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT],
            data,
            length);
}

/*
 * ============================================================================
 * Write RTT Data - Command Response
 * ============================================================================
 */
static bool nxt_trace_rtt_write_response(
        const uint8_t *data,
        uint32_t length) {

    return nxt_trace_rtt_buffer_write(
    &nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE],
            data,
            length);
}

/*
 * ============================================================================
 * Complete command
 * ============================================================================
 */
static void nxt_trace_rtt_command_complete(
        int32_t result,
        uint32_t data0,
        uint32_t data1)
{
   nxt_trace_response_t *response = (nxt_trace_response_t*)&nxt_rtt_control.response;

    response->result = result;
    response->data0  = data0;
    response->data1  = data1;

    /* Publish response payload before publishing completion. */
    nxt_trace_memory_barrier();

    response->status = NXT_TRACE_CMD_DONE;

    /* Publish sequence last. */
    nxt_trace_memory_barrier();

    response->sequence = nxt_rtt_control.command.sequence;
}

static void nxt_trace_rtt_command_error(
    nxt_trace_result_t error)
{
    nxt_trace_response_t *response = (nxt_trace_response_t*)&nxt_rtt_control.response;

    response->result = error;
    response->data0  = 0U;
    response->data1  = 0U;

    /* Publish error payload before completion state. */
    nxt_trace_memory_barrier();

    response->status = NXT_TRACE_CMD_ERROR;

    /* Publish completion sequence last. */
    nxt_trace_memory_barrier();

    response->sequence = nxt_rtt_control.command.sequence;
}

/*
 * ============================================================================
 * Write Response Message
 * ============================================================================
 */
static bool nxt_trace_rtt_write_message(
    uint16_t type,
    uint32_t flags,
    uint32_t sequence,
    const void *payload,
    uint32_t payload_length)
{
    nxt_trace_message_header_t header;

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

    if (!nxt_trace_rtt_write_response(
            (const uint8_t *)&header,
            sizeof(header))) {
        return false;
    }

    if ((payload != NULL) && (payload_length != 0U)) {
        if (!nxt_trace_rtt_write_response(
                (const uint8_t *)payload,
                payload_length)) {
            return false;
        }
    }

    return true;
}

/*
 * ============================================================================
 * NxTrace RTT Command Handlers
 * ============================================================================ */
/* ============================================================================
 * RTT command handler function type
 * ============================================================================ */
typedef bool (*nxt_trace_rtt_command_handler_t)(
    const nxt_trace_command_t *command);

/* ============================================================================
 * Start Trace Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_start(
    const nxt_trace_command_t *command)
{
    (void)command;

    nxt_rtt_control.status.enabled = 1U;

    nxt_trace_rtt_command_complete(
    NXT_TRACE_OK,
    0U,
    0U);

    return true;
}

/* ============================================================================
 * Stop Trace Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_stop(
    const nxt_trace_command_t *command)
{
    (void)command;

    nxt_rtt_control.status.enabled = 0U;

    nxt_trace_rtt_command_complete(
    NXT_TRACE_OK,
    0U,
    0U);

    return true;
}

/* ============================================================================
 * Clear buffer Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_clear_buffer(
    const nxt_trace_command_t *command)
{
    nxt_trace_rtt_buffer_t *buffer;
    uint8_t buffer_index;

    buffer_index = NXT_TRACE_RTT_BUFFER_INDEX_EVENT;
    if (command->param0 == NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE ) {
        buffer_index = NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE;
    }

    buffer = &nxt_rtt_buffer[buffer_index];

    /* Reset producer and consumer positions. */
    buffer->write = 0U;
    buffer->read = 0U;

    /* Publish the new buffer state. */
    nxt_trace_memory_barrier();

    nxt_trace_rtt_command_complete(
    NXT_TRACE_OK,
    buffer_index,
    0U);

    return true;
}

/* ============================================================================
 * Test Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_test(
    const nxt_trace_command_t *command)
{
    nxt_test_command_t test_command;
    nxt_test_response_t test_response;

    bool test_result;
    bool message_result;

    /* Initialize command and response objects. */
    memset(&test_command,  0, sizeof(test_command));
    memset(&test_response, 0, sizeof(test_response));

    /* Translate NxTrace command into NxtTest command. */
    test_command.sequence = command->sequence;

    test_command.id = (nxt_test_command_id_t)command->param0;
    test_command.param.run.test_id = command->param1;

    /* Execute the test subsystem. */
    test_result = nxt_test_command_process(
            &test_command,
            &test_response);

    /* Convert the NxtTest response into a generic NxTrace message. */
    message_result = nxt_trace_rtt_write_message(
            NXT_TRACE_MESSAGE_TEST_RESPONSE,
            test_result
                ? NXT_TRACE_MESSAGE_FLAG_NONE
                : NXT_TRACE_MESSAGE_FLAG_ERROR,
            command->sequence,
            &test_response,
            sizeof(test_response));

    /* The response buffer must successfully accept the complete message. */
    if (!message_result) {
        nxt_trace_rtt_command_error(NXT_TRACE_ERR);
        return false;
    }

    /* The command itself completed correctly from the transport perspective. */
    nxt_trace_rtt_command_complete(
        test_result
        ? NXT_TRACE_OK
        : NXT_TRACE_ERR,
        sizeof(test_response),
        NXT_TRACE_MESSAGE_TEST_RESPONSE);

    return test_result;
}

/* ============================================================================
 * Set Event Mask Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_set_event_mask(
    const nxt_trace_command_t *command)
{


    return true;
}

/* ============================================================================
 * Send Object List
 * ============================================================================
 */
static bool nxt_trace_rtt_send_object_list(
    const nxt_trace_command_t *command,
    nxt_object_type_t type)
{
    nxt_object_header_t *object;

    bool message_result;

    /* Find first object of requested type. */
    object = nxt_object_get_first(type);

    /* Send every matching object. */
    while (object != NULL)
    {
        message_result = nxt_trace_rtt_write_message(
            NXT_TRACE_MESSAGE_OBJECT_INFO,
            NXT_TRACE_MESSAGE_FLAG_NONE,
            command->sequence,
            object,
            sizeof(nxt_object_header_t)
        );

        if (!message_result) {
            nxt_trace_rtt_command_error(NXT_TRACE_ERR);
            return false;
        }

        object = nxt_object_get_next(
            object,
            type
        );
    }

    /* Complete command */
    nxt_trace_rtt_command_complete(
        NXT_TRACE_OK,
        0U,
        NXT_TRACE_MESSAGE_OBJECT_INFO
    );

    return true;
}

/* ============================================================================
 * Get Task List Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_get_task_list(
    const nxt_trace_command_t *command)
{ 
    return nxt_trace_rtt_send_object_list(command, NXT_OBJECT_TASK);
}

/* ============================================================================
 * Get Task List Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_get_mutex_list (
    const nxt_trace_command_t *command)
{
    return nxt_trace_rtt_send_object_list(command, NXT_OBJECT_MUTEX);
}

/* ============================================================================
 * Get Task List Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_get_timer_list (
    const nxt_trace_command_t *command)
{

    return nxt_trace_rtt_send_object_list(command, NXT_OBJECT_TIMER);
}

/* ============================================================================
 * Get Task List Command Handler
 * ============================================================================ */
static bool nxt_trace_rtt_handle_get_queue_list (
    const nxt_trace_command_t *command)
{

    return nxt_trace_rtt_send_object_list(command, NXT_OBJECT_QUEUE);
}

/* ============================================================================
 * Command Table Entry
 * ============================================================================ */
typedef struct
{
    /* Command identifier received from host. */
    nxt_trace_command_id_t id;

    /* Handler associated with the command. */
    nxt_trace_rtt_command_handler_t handler;
} nxt_trace_rtt_command_entry_t;


/* ============================================================================
 * Static Command Dispatch Table
 * ============================================================================ */
static const nxt_trace_rtt_command_entry_t
nxt_trace_rtt_command_table[] =
{
    [NXT_TRACE_CMD_START]        = { NXT_TRACE_CMD_START,        nxt_trace_rtt_handle_start },
    [NXT_TRACE_CMD_STOP]         = { NXT_TRACE_CMD_STOP,         nxt_trace_rtt_handle_stop },
    [NXT_TRACE_CMD_CLEAR_BUFFER] = { NXT_TRACE_CMD_CLEAR_BUFFER, nxt_trace_rtt_handle_clear_buffer },
    [NXT_TRACE_CMD_TEST]         = { NXT_TRACE_CMD_TEST,         nxt_trace_rtt_handle_test },
    [NXT_TRACE_CMD_GET_TASK_LIST] = { NXT_TRACE_CMD_GET_TASK_LIST, nxt_trace_rtt_handle_get_task_list },
    [NXT_TRACE_CMD_GET_MUTEX_LIST] = { NXT_TRACE_CMD_GET_MUTEX_LIST, nxt_trace_rtt_handle_get_mutex_list },
    // [NXT_TRACE_CMD_GET_SEMAPHORE_LIST] = { NXT_TRACE_CMD_GET_SEMAPHORE_LIST, nxt_trace_rtt_handle_get_semaphore_list },
    [NXT_TRACE_CMD_GET_TIMER_LIST] = { NXT_TRACE_CMD_GET_TIMER_LIST, nxt_trace_rtt_handle_get_timer_list },
    [NXT_TRACE_CMD_GET_QUEUE_LIST] = { NXT_TRACE_CMD_GET_QUEUE_LIST, nxt_trace_rtt_handle_get_queue_list },
};

#define NXT_TRACE_RTT_COMMAND_COUNT  (sizeof(nxt_trace_rtt_command_table) \
                                    / sizeof(nxt_trace_rtt_command_table[0]))


/* ============================================================================
 * Command Lookup
 * ============================================================================ */
static nxt_trace_rtt_command_handler_t
nxt_trace_rtt_find_handler(
    nxt_trace_command_id_t command_id)
{
    if ((uint32_t)command_id >= NXT_TRACE_RTT_COMMAND_COUNT) {
        return NULL;
    }

    return nxt_trace_rtt_command_table[command_id].handler;
}

/* ============================================================================
 * Command Lookup
 * ============================================================================ */
static bool nxt_trace_rtt_dispatch_command(
const nxt_trace_command_t *command)
{
    nxt_trace_rtt_command_handler_t handler;

    if (command == NULL) {
        return false;
    }

    handler = nxt_trace_rtt_find_handler((nxt_trace_command_id_t)command->id);
    if (handler == NULL) {
        nxt_trace_rtt_command_error(NXT_TRACE_ERR_INVALID_COMMAND);
        return false;
    }

    return handler(command);
}

/*
 * ============================================================================
 * Process Host Command
 * ============================================================================
 *
 * Called periodically from: Idle_task()
 */

static void nxt_trace_rtt_process_command(void)
{
    static uint32_t last_sequence = 0;

    const 
    nxt_trace_command_t *cmd;
    nxt_trace_response_t *rsp;

    cmd = (nxt_trace_command_t*)&nxt_rtt_control.command;
    rsp = (nxt_trace_response_t*)&nxt_rtt_control.response;

    /* No new command */
    if(cmd->sequence == last_sequence) {
        return;
    }
    
    /* Capture sequence before processing. */
    last_sequence = cmd->sequence;

    /* Publish command receipt. */
    rsp->sequence = last_sequence;
    rsp->status = NXT_TRACE_CMD_RECEIVED;
    rsp->result = NXT_TRACE_OK;
    rsp->data0 = 0U;
    rsp->data1 = 0U;

    printf("New Command Process id:%d, %d-%d\r\n", cmd->id, cmd->sequence, last_sequence);

    nxt_trace_memory_barrier();

    /* Dispatch command through static table. */
    (void)nxt_trace_rtt_dispatch_command(cmd);
}

/*
 * ============================================================================
 * Flush RTT
 * ============================================================================
 *
 * RTT does not need flushing.
 *
 * Debugger reads memory asynchronously.
 *
 */
static void nxt_trace_rtt_flush(void)
{

   /* Process commands received from host debugger. */
    nxt_trace_rtt_process_command();
}



/*
 * ============================================================================
 * RTT Backend Instance
 * ============================================================================
 */


const nxt_trace_backend_t
nxt_trace_rtt_backend =
{
    .init = nxt_trace_rtt_init,
    .write = nxt_trace_rtt_write,
    .flush = nxt_trace_rtt_flush,
    .capabilities =
          NXT_TRACE_CAP_BINARY
        | NXT_TRACE_CAP_STREAMING
        | NXT_TRACE_CAP_NON_BLOCKING
        | NXT_TRACE_CAP_DEBUGGER,
    .name =  "RTT"
};

#endif