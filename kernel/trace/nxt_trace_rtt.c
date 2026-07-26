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

#include <stdint.h>
#include <stdbool.h>
#include <string.h>



#if (NXT_CONFIG_TRACE_BACKEND == NXT_TRACE_BACKEND_RTT)

/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */

#ifndef NXT_TRACE_RTT_BUFFER_SIZE
#define NXT_TRACE_RTT_BUFFER_SIZE     4096U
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

#ifndef NXT_TRACE_RTT_BUFFER_COUNT
#define NXT_TRACE_RTT_BUFFER_COUNT    1U
#endif

/*
 * ============================================================================
 * RTT Memory
 * ============================================================================
 * Keep RTT structures in RAM.
 * The linker script should keep .nxt_trace section.
 */

NXT_SECTION_TRACE
static uint8_t
nxt_rtt_memory[NXT_TRACE_RTT_BUFFER_SIZE]
__attribute__((aligned(4)));

NXT_SECTION_TRACE
static nxt_trace_rtt_buffer_t
nxt_rtt_buffer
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
    /* Initialize RTT Memory */
    memset( nxt_rtt_memory, 0, sizeof(nxt_rtt_memory));

    /* Initialize RTT buffer */
    memset( &nxt_rtt_buffer, 0, sizeof(nxt_rtt_buffer));

    memcpy(nxt_rtt_buffer.name, NXT_TRACE_RTT_NAME, sizeof(NXT_TRACE_RTT_NAME));

    nxt_rtt_buffer.buffer = nxt_rtt_memory;
    nxt_rtt_buffer.size   = NXT_TRACE_RTT_BUFFER_SIZE;

    /* Initialize RTT control */
    memset( &nxt_rtt_control, 0, sizeof(nxt_rtt_control));

    /* RTT identification string. */
    memcpy(nxt_rtt_control.id, NXT_TRACE_RTT_ID, sizeof(NXT_TRACE_RTT_ID));

    nxt_rtt_control.version = NXT_TRACE_RTT_VERSION;
    nxt_rtt_control.size    = sizeof(nxt_trace_rtt_control_t);

    nxt_rtt_control.buffer_count = NXT_TRACE_RTT_BUFFER_COUNT;
    nxt_rtt_control.buffers =  &nxt_rtt_buffer;
}


/*
 * ============================================================================
 * Write RTT Data
 * ============================================================================
 */
static bool nxt_trace_rtt_write(
        const uint8_t *data,
        uint32_t length) {

    uint32_t written = 0U;

    if(data == NULL || length == 0U) {
        return false;
    }

    while(written < length) {
        uint32_t write = nxt_rtt_buffer.write;
        uint32_t next  = write + 1U;

        if(next >= nxt_rtt_buffer.size) {
            next = 0U;
        }

        /* Buffer full. */
        if(next == nxt_rtt_buffer.read) {
            nxt_rtt_buffer.dropped += (length-written);
            break;
        }

        /*  Copy byte. */
        nxt_rtt_buffer.buffer[write] = data[written];

        /*
         * Ensure memory write completes
         * before publishing index.
         */
        // __DMB();

        nxt_rtt_buffer.write = next;

        written++;

    }

    return (written == length);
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
    nxt_rtt_control.response.data0 = data0;
    nxt_rtt_control.response.data1 = data1;

    /*
     * Publish sequence number last.
     *
     * Host knows command is finished
     * after seeing matching sequence.
     */

    nxt_trace_memory_barrier();


    nxt_rtt_control.response.sequence =
        nxt_rtt_control.command.sequence;

    nxt_rtt_control.response.status =
        NXT_TRACE_CMD_DONE;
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


    nxt_trace_command_t *cmd =
        &nxt_rtt_control.command;


    /* No new command */
    if(cmd->sequence == last_sequence) {
        return;
    }

    last_sequence = cmd->sequence;


    /* Mark received */
    nxt_rtt_control.response.status =
        NXT_TRACE_CMD_RECEIVED;


    nxt_trace_memory_barrier();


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

        nxt_rtt_buffer.write = 0;
        nxt_rtt_buffer.read = 0;

        nxt_trace_rtt_command_complete(
                NXT_TRACE_OK,
                0,
                0);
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
    if(!nxt_rtt_control.status.enabled) {
        return;
    }
    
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