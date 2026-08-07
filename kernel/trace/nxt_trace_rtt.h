/*
 * ============================================================================
 * File: nxt_trace_rtt.h
 *
 * Description:
 *     NxTrace RTT transport interface.
 *
 *     This file defines the shared memory protocol between:
 * Ownership:
 *     Target owns:
 *          - write index
 *          - trace buffer content
 *          - response/status fields
 *     Host owns:
 *          - read index
 *          - command fields
 * Design goals:
 *     - Zero copy
 *     - Lock free
 *     - ISR safe
 *     - Debugger discoverable
 *     - Version extensible
 * ============================================================================
 */

#ifndef NXT_TRACE_RTT_H
#define NXT_TRACE_RTT_H


#include <stdint.h>
#include <stddef.h>


#ifdef __cplusplus
extern "C" {
#endif


/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */
#define NXT_TRACE_RTT_MAX_BUFFER     4U



/*
 * ============================================================================
 * RTT Buffer Mode
 * ============================================================================
 */
typedef enum
{
    /* Writer stops when buffer is full. Not recommended for RTOS tracing. */
    NXT_TRACE_RTT_BLOCKING = 0,

    /* New events are dropped when buffer is full. */
    NXT_TRACE_RTT_DROP = 1

} nxt_trace_rtt_mode_t;


/*
 * ============================================================================
 * Trace Buffer Descriptor
 * ============================================================================
 * Circular buffer shared between target and host.
 *
 *           TARGET                 HOST
 *          write  ------------>
 *          read   <------------
 */

typedef struct
{
    /* Buffer name */
    char name[16];

    /* Start address of buffer memory. */
    uint8_t *buffer;

    /* Buffer size in bytes. */
    uint32_t size;

    /* Producer index. */
    volatile uint32_t write;

    /* Consumer index. */
    volatile uint32_t read;

    /* Buffer operation mode. */
    uint32_t mode;

    /* Number of dropped bytes/events. */
    volatile uint32_t dropped;

} nxt_trace_rtt_buffer_t;


/*
 * ============================================================================
 * Host Command Interface
 * ============================================================================
 * Host writes commands here.
 * Target periodically checks and executes them.
 *
 */

typedef enum
{
    NXT_TRACE_CMD_NONE = 0,

    /* Trace Engine */
    NXT_TRACE_CMD_START,
    NXT_TRACE_CMD_STOP,
    NXT_TRACE_CMD_CLEAR_BUFFER,
    NXT_TRACE_CMD_SET_EVENT_MASK,

    /* RTOS Discovery */
    NXT_TRACE_CMD_GET_TASK_LIST,
    NXT_TRACE_CMD_GET_MUTEX_LIST,
    NXT_TRACE_CMD_GET_SEMAPHORE_LIST,
    NXT_TRACE_CMD_GET_TIMER_LIST,
    NXT_TRACE_CMD_GET_QUEUE_LIST,

    /* Runtime Information */
    NXT_TRACE_CMD_GET_CPU_STATS,
    NXT_TRACE_CMD_GET_MEMORY_INFO,
    NXT_TRACE_CMD_GET_SCHEDULER_INFO,
    NXT_TRACE_CMD_GET_INTERRUPT_INFO,

    /* Object Inspection */
    NXT_TRACE_CMD_GET_OBJECT,

    /* Memory Access */
    NXT_TRACE_CMD_READ_MEMORY,

    /* Configuration */
    NXT_TRACE_CMD_GET_VERSION,
    NXT_TRACE_CMD_GET_BUILD_INFO,
    NXT_TRACE_CMD_GET_CONFIG,

    /* Dynamic Control */
    NXT_TRACE_CMD_ENABLE_EVENT,
    NXT_TRACE_CMD_DISABLE_EVENT,
    NXT_TRACE_CMD_SET_TASK_FILTER,

    /* Profiling */
    NXT_TRACE_CMD_GET_FUNCTION_STATS,
    NXT_TRACE_CMD_GET_ISR_STATS,

    /* User */
    NXT_TRACE_CMD_USER = 0x8000,

    /* Test */
    NXT_TRACE_CMD_TEST = 0x8001

} nxt_trace_command_id_t;

/*
 * ============================================================================
 * Command Structure
 * ============================================================================
 * Host ---> Target
 */
typedef struct
{
    /* Command identifier. */
    volatile uint32_t id;

    /* Command sequence number. Target returns same number after completion. */
    volatile uint32_t sequence;

    /* Command arguments. */
    volatile uint32_t param0;
    volatile uint32_t param1;

} nxt_trace_command_t;


/*
 * ============================================================================
 * Command Execution Status
 * ============================================================================
 */
typedef enum
{
    /* No command running. */
    NXT_TRACE_CMD_IDLE = 0,

    /* Command received. */
    NXT_TRACE_CMD_RECEIVED,

    /* Command executing. */
    NXT_TRACE_CMD_BUSY,

    /* Command completed successfully. */
    NXT_TRACE_CMD_DONE,

    /* Command failed. */
    NXT_TRACE_CMD_ERROR
} nxt_trace_command_status_t;


/*
 * ============================================================================
 * Command Result Codes
 * ============================================================================
 */
typedef enum
{
    NXT_TRACE_OK = 0,

    NXT_TRACE_ERR = -1,

    /* Unknown command. */
    NXT_TRACE_ERR_INVALID_COMMAND = -2,

    /* Target busy. */
    NXT_TRACE_ERR_BUSY = -3,

    /* Invalid parameter. */
    NXT_TRACE_ERR_PARAMETER = -4,

    /* Security permission denied. */
    NXT_TRACE_ERR_PERMISSION = -5

} nxt_trace_result_t;


/*
 * ============================================================================
 * Command Response
 * ============================================================================
 * Target ---> Host
 */

typedef struct
{
    /* Command execution state. */
    volatile uint32_t status;

    /* Completed command sequence. */
    volatile uint32_t sequence;

    /* Result code. */
    volatile int32_t result;

    /* Optional response data. */
    volatile uint32_t data0;
    volatile uint32_t data1;

} nxt_trace_response_t;


/*
 * ============================================================================
 * Trace Runtime Status
 * ============================================================================
 */
typedef struct
{
    /* Trace enabled state. */
    volatile uint32_t enabled;

    /* Total lost events. */
    volatile uint32_t lost_events;

    /* CPU load percentage. */
    volatile uint32_t cpu_load;

    uint32_t reserved;

} nxt_trace_status_t;


/*
 * ============================================================================
 * NxTrace RTT Control Block
 * ============================================================================
 * This structure is placed in a dedicated RAM section:
 * Host debugger searches this block.
 */

typedef struct
{
    /* Identification string. */
    char id[16];

    /* Protocol version. */
    volatile uint32_t version;

    /* Size of structure. */
    volatile uint32_t size;

    /* Host -> Target commands. */
    volatile nxt_trace_command_t command;

    /* Target -> Host response. */
    volatile nxt_trace_response_t response;

    /* Runtime trace status. */
    volatile nxt_trace_status_t status;

    /* Number of RTT buffers. */
    volatile uint32_t buffer_count;

    /* Pointer to RTT buffers. */
    volatile nxt_trace_rtt_buffer_t *buffers;

    /* Reserved for future protocol extensions. */
    volatile uint32_t reserved[8];

} nxt_trace_rtt_control_t;



/*
 * ============================================================================
 * RTT API
 * ============================================================================
 */


/*
 * Initialize RTT transport.
 */
// void nxt_trace_rtt_init(void);



/*
 * Write trace packet.
 *
 * Returns number of bytes written.
 */
// uint32_t nxt_trace_rtt_write(
//         const uint8_t *data,
//         uint32_t length);



/*
 * Process host commands.
 *
 * Called from kernel background task.
 */
// void nxt_trace_rtt_process_command(void);



/*
 * Get used buffer size.
 */
// uint32_t nxt_trace_rtt_get_used(void);



/*
 * Clear trace buffer.
 */
// void nxt_trace_rtt_flush(void);



#ifdef __cplusplus
}
#endif


#endif /* NXT_TRACE_RTT_H */