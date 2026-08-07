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
#include "nxt_trace_backend.h"
#include "nxt_config.h"
#include "nxt_trace_rtt.h"
#include "nxt_kernel.h"
#include "nxt_test_command.h"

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

/* Trace Buffers */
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
        uint32_t length) {

    if(data == NULL || length == 0U) {
        return false;
    }

    if(!nxt_rtt_control.status.enabled) {
        return false;
    }

    uint32_t free;
    uint32_t write = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].write;
    uint32_t read  = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].read;

    if(write >= read) {
        free = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].size - (write - read)  - 1U;
    }
    else {
        free = read - write - 1U;
    }

    if(length > free) {
        nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].dropped += length;
        return false;
    }

    uint32_t first = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].size - write;
    if(first >= length) {
        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].buffer[write], data, length);

        write += length;
        if(write >= nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].size) {
            write = 0;
        }
    }
    else {

        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].buffer[write], data, first);
        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].buffer[0], &data[first], length-first);

        write = length-first;
    }

    /* Publish new write index */
    // __DMB();

    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].write = write;

    return true;
}

/*
 * ============================================================================
 * Write RTT Data - Command Response
 * ============================================================================
 */
static bool nxt_trace_rtt_write_response(
        const uint8_t *data,
        uint32_t length) {

    if(data == NULL || length == 0U) {
        return false;
    }

    if(!nxt_rtt_control.status.enabled) {
        return false;
    }

    uint32_t free;
    uint32_t write = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].write;
    uint32_t read  = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].read;

    if(write >= read) {
        free = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].size - (write - read)  - 1U;
    }
    else {
        free = read - write - 1U;
    }

    if(length > free) {
        nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].dropped += length;
        return false;
    }

    uint32_t first = nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].size - write;
    if(first >= length) {
        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].buffer[write], data, length);

        write += length;
        if(write >= nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].size) {
            write = 0;
        }
    }
    else {

        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].buffer[write], data, first);
        memcpy(&nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].buffer[0], &data[first], length-first);

        write = length-first;
    }

    /* Publish new write index */
    // __DMB();

    nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_RESPONSE].write = write;

    return true;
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

    nxt_rtt_control.response.result = result;
    nxt_rtt_control.response.data0  = data0;
    nxt_rtt_control.response.data1  = data1;
    nxt_rtt_control.response.status = NXT_TRACE_CMD_DONE;

    nxt_trace_memory_barrier();

    /* Publish completion */
    nxt_rtt_control.response.sequence = 
        nxt_rtt_control.command.sequence;
    

}


/*
 * ============================================================================
 * Process Host Command
 * ============================================================================
 *
 * Called periodically from:
 *
 *      nxt_trace_task()
 *
 * or
 *
 *      main loop
 *
 */

static void nxt_trace_rtt_process_command(void)
{
    static uint32_t last_sequence = 0;

    nxt_trace_command_t *cmd = &nxt_rtt_control.command;

    // printf("Command Process %d-%d\r\n", cmd->sequence, last_sequence);


    /* No new command */
    if(cmd->sequence == last_sequence) {
        nxt_rtt_control.response.sequence = last_sequence;
        return;
    }
    
    printf("New Command Process id:%d, %d-%d\r\n", cmd->id, cmd->sequence, last_sequence);

    last_sequence = cmd->sequence;


    /* Mark received */
    nxt_rtt_control.response.sequence = last_sequence;
    nxt_rtt_control.response.status = NXT_TRACE_CMD_RECEIVED;

    nxt_trace_memory_barrier();

    // printf("responce seq %d-%d\r\n", nxt_rtt_control.response.sequence, nxt_rtt_control.response.status);


    switch(cmd->id) {
    case NXT_TRACE_CMD_START:
        nxt_rtt_control.status.enabled = 1;

        nxt_trace_rtt_command_complete(
                NXT_TRACE_OK,
                1,
                0);
        break;

    case NXT_TRACE_CMD_STOP:
        nxt_rtt_control.status.enabled = 0;

        nxt_trace_rtt_command_complete(
                NXT_TRACE_OK,
                0,
                0);
        break;

    case NXT_TRACE_CMD_CLEAR_BUFFER:

        nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].write = 0;
        nxt_rtt_buffer[NXT_TRACE_RTT_BUFFER_INDEX_EVENT].read = 0;

        nxt_trace_rtt_command_complete(
                NXT_TRACE_OK,
                0,
                0);
        break;
    case NXT_TRACE_CMD_TEST:

        nxt_test_response_t response;
        nxt_test_command_t command;

        command.sequence = cmd->sequence;
        command.id = (nxt_test_command_id_t)cmd->param0;
        command.param.run.test_id = cmd->param1;

        bool result = nxt_test_command_process(
                &command,
                &response);

        if(result) {
            nxt_rtt_control.response.status = NXT_TRACE_OK;
        }
        else {
            nxt_rtt_control.response.status = NXT_TRACE_ERR;
        }

        nxt_trace_rtt_write_response(
                (const uint8_t *)&response,
                sizeof(response));

        nxt_trace_memory_barrier();

        break;
    default:


        nxt_trace_rtt_command_complete(
                NXT_TRACE_ERR_INVALID_COMMAND,
                0,
                0);

        break;

    }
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