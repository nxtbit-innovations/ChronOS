/*
 * ============================================================================
 * @file    nxt_channel_rtt.h
 *
 * @brief   NxChannel RTT Transport Interface
 *
 * ============================================================================
 *
 * RTT (Real Time Transfer) communication channel using shared target RAM.
 *
 * Data paths:
 *
 *      Trace Events:
 *          Target  --->  Event Buffer  --->  Host
 *
 *      Commands:
 *          Host    --->  Command Structure  --->  Target
 *
 *      Responses:
 *          Target  --->  Response Buffer  --->  Host
 *
 *      Runtime Status:
 *          Target  --->  Status Structure  --->  Host
 *
 * The host/debugger accesses the RTT control block directly from target RAM.
 *
 * The target does NOT provide a read() operation because command data is
 * supplied through the shared command structure and event/response data is
 * consumed directly by the host.
 *
 * Design goals:
 *      - Zero copy
 *      - Lock free
 *      - ISR safe for event transmission
 *      - Debugger discoverable
 *      - No dynamic allocation
 *      - Deterministic execution
 *      - Version extensible
 *
 * ============================================================================
 */

#ifndef NXT_CHANNEL_RTT_H
#define NXT_CHANNEL_RTT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * ============================================================================
 * RTT Channel Instance
 * ============================================================================
 *
 * Global RTT channel instance.
 *
 * The object is owned by the RTT backend and must be accessed through the
 * generic NxChannel API.
 * ============================================================================
 */
extern nxt_channel_t nxt_channel_rtt;
/*
 * ============================================================================
 * Configuration
 * ============================================================================
 */

/*
 * Maximum number of RTT buffers supported by the protocol.
 */
#define NXT_CHANNEL_RTT_MAX_BUFFER       4U

/*
 * Buffer name size including the terminating NULL character.
 */
#define NXT_CHANNEL_RTT_NAME_SIZE        16U


/*
 * Protocol version.
 *
 * Format:
 *
 *      0xMMMMmmmm
 *
 *      MMMM = major version
 *      mmmm = minor version
 */
#define NXT_CHANNEL_RTT_VERSION           0x00010000U


/*
 * ============================================================================
 * RTT Buffer Indices
 * ============================================================================
 *
 * These indices identify the standard buffers provided by the RTT channel.
 *
 *      EVENT       Target -> Host trace events
 *      RESPONSE    Target -> Host command responses
 *
 * Additional buffers may be added in future protocol versions.
 */

#define NXT_CHANNEL_RTT_BUFFER_EVENT      0U
#define NXT_CHANNEL_RTT_BUFFER_RESPONSE   1U


/*
 * ============================================================================
 * RTT Buffer Mode
 * ============================================================================
 */

typedef enum
{
    /*
     * Writer waits/stops when the buffer is full.
     *
     * Generally not recommended for RTOS tracing because it can introduce
     * unbounded blocking into the target.
     */
    NXT_CHANNEL_RTT_BLOCKING = 0U,

    /*
     * New data is dropped when the buffer is full.
     *
     * Recommended for trace/event buffers.
     */
    NXT_CHANNEL_RTT_DROP = 1U

} nxt_channel_rtt_mode_t;


/*
 * ============================================================================
 * RTT Buffer Descriptor
 * ============================================================================
 *
 * Circular buffer shared between target and host.
 *
 * Ownership:
 *
 *      Target:
 *          - buffer
 *          - write
 *          - dropped
 *
 *      Host:
 *          - read
 *
 * The target never modifies the read index.
 */

typedef struct
{
    /*
     * Human-readable buffer name.
     */
    char name[NXT_CHANNEL_RTT_NAME_SIZE];

    /*
     * Start address of the circular buffer.
     */
    uint8_t *buffer;

    /*
     * Buffer capacity in bytes.
     */
    uint32_t size;

    /*
     * Producer/write index.
     *
     * Owned by target.
     */
    volatile uint32_t write;

    /*
     * Consumer/read index.
     *
     * Owned by host/debugger.
     */
    volatile uint32_t read;

    /*
     * Buffer operation mode.
     */
    uint32_t mode;

    /*
     * Number of bytes/events dropped because the buffer was full.
     *
     * Owned by target.
     */
    volatile uint32_t dropped;

} nxt_channel_rtt_buffer_t;


/*
 * ============================================================================
 * Command Structure
 * ============================================================================
 *
 * Host -> Target
 *
 * The host writes a command into this structure.
 *
 * The target detects a new command by observing the sequence number.
 *
 * Ownership:
 *
 *      Host:
 *          - id
 *          - sequence
 *          - param0
 *          - param1
 *
 *      Target:
 *          - reads all fields
 */

typedef struct
{
    /*
     * Command identifier.
     */
    volatile uint32_t id;

    /*
     * Command sequence number.
     *
     * The host increments this value for every new command.
     */
    volatile uint32_t sequence;

    /*
     * Command-specific parameter.
     */
    volatile uint32_t param0;

    /*
     * Command-specific parameter.
     */
    volatile uint32_t param1;

} nxt_channel_rtt_command_t;


/*
 * ============================================================================
 * Command Execution Status
 * ============================================================================
 */

typedef enum
{
    /*
     * No command has been received.
     */
    NXT_CHANNEL_RTT_CMD_IDLE = 0U,

    /*
     * Target detected a new command.
     */
    NXT_CHANNEL_RTT_CMD_RECEIVED,

    /*
     * Command is currently executing.
     */
    NXT_CHANNEL_RTT_CMD_BUSY,

    /*
     * Command completed successfully.
     */
    NXT_CHANNEL_RTT_CMD_DONE,

    /*
     * Command failed.
     */
    NXT_CHANNEL_RTT_CMD_ERROR

} nxt_channel_rtt_command_status_t;


/*
 * ============================================================================
 * Command Result Codes
 * ============================================================================
 */

typedef enum
{
    /*
     * Command completed successfully.
     */
    NXT_CHANNEL_RTT_OK = 0,

    /*
     * Generic error.
     */
    NXT_CHANNEL_RTT_ERR = -1,

    /*
     * Command identifier is not supported.
     */
    NXT_CHANNEL_RTT_ERR_INVALID_COMMAND = -2,

    /*
     * Target is currently busy.
     */
    NXT_CHANNEL_RTT_ERR_BUSY = -3,

    /*
     * Command parameter is invalid.
     */
    NXT_CHANNEL_RTT_ERR_PARAMETER = -4,

    /*
     * Command is not permitted.
     */
    NXT_CHANNEL_RTT_ERR_PERMISSION = -5

} nxt_channel_rtt_result_t;


/*
 * ============================================================================
 * Response Structure
 * ============================================================================
 *
 * Target -> Host
 *
 * This structure contains the result of the command currently being
 * processed. Additional command output can be sent through the response
 * buffer.
 *
 * Ownership:
 *
 *      Target:
 *          - status
 *          - sequence
 *          - result
 *          - data0
 *          - data1
 *
 *      Host:
 *          - reads fields
 */

typedef struct
{
    /*
     * Command execution state.
     */
    volatile uint32_t status;

    /*
     * Sequence number of the completed command.
     */
    volatile uint32_t sequence;

    /*
     * Command result.
     */
    volatile int32_t result;

    /*
     * Command-specific response data.
     */
    volatile uint32_t data0;

    /*
     * Command-specific response data.
     */
    volatile uint32_t data1;

} nxt_channel_rtt_response_t;


/*
 * ============================================================================
 * Runtime Status
 * ============================================================================
 *
 * Target -> Host
 *
 * Provides lightweight runtime information that can be read directly by
 * the host.
 */

typedef struct
{
    /*
     * Channel/event tracing enabled state.
     *
     *      0 = disabled
     *      1 = enabled
     */
    volatile uint32_t enabled;

    /*
     * Total number of lost trace events.
     */
    volatile uint32_t lost_events;

    /*
     * Current CPU load.
     *
     * Representation is implementation-defined.
     */
    volatile uint32_t cpu_load;

    /*
     * Reserved for future use.
     */
    uint32_t reserved;

} nxt_channel_rtt_status_t;


/*
 * ============================================================================
 * RTT Control Block
 * ============================================================================
 *
 * This structure is placed in a dedicated RAM section so that the host/debugger
 * can discover it.
 *
 * Example memory layout:
 *
 *      +--------------------------------------+
 *      | NxChannel RTT Control Block          |
 *      +--------------------------------------+
 *      | Command                              |
 *      +--------------------------------------+
 *      | Response                             |
 *      +--------------------------------------+
 *      | Status                               |
 *      +--------------------------------------+
 *      | Buffer descriptors                   |
 *      +--------------------------------------+
 *      | Reserved                             |
 *      +--------------------------------------+
 *
 * The host locates this structure and then follows the buffer pointers.
 */

typedef struct
{
    /*
     * Protocol identification string.
     */
    char id[NXT_CHANNEL_RTT_NAME_SIZE];

    /*
     * RTT protocol version.
     */
    volatile uint32_t version;

    /*
     * Size of this control block.
     *
     * Allows the host to determine which fields are available when the
     * protocol is extended.
     */
    volatile uint32_t size;

    /*
     * Host -> Target command interface.
     */
    volatile nxt_channel_rtt_command_t command;

    /*
     * Target -> Host command response.
     */
    volatile nxt_channel_rtt_response_t response;

    /*
     * Target -> Host runtime status.
     */
    volatile nxt_channel_rtt_status_t status;

    /*
     * Number of valid RTT buffers.
     */
    volatile uint32_t buffer_count;

    /*
     * Pointer to RTT buffer descriptors.
     */
    volatile nxt_channel_rtt_buffer_t *buffers;

    /*
     * Reserved for future protocol extensions.
     */
    volatile uint32_t reserved[8];

} nxt_channel_rtt_control_t;


/*
 * ============================================================================
 * RTT Channel API
 * ============================================================================
 *
 * The RTT channel intentionally does NOT expose a read() function.
 *
 * Host-to-target commands are delivered through the shared command structure.
 *
 * Target-to-host data is delivered through the event and response buffers.
 *
 * The host reads those buffers directly from target RAM.
 */


/*
 * ============================================================================
 * Channel Initialization
 * ============================================================================
 *
 * Initializes the RTT control block, buffer descriptors and buffer state.
 *
 * Must be called once during NxChannel/NxCore initialization.
 */
// void
// nxt_channel_rtt_init(void);


/*
 * ============================================================================
 * Write Trace Event
 * ============================================================================
 *
 * Writes trace/event data to the EVENT buffer.
 *
 * This function is intended to be lightweight and suitable for use from
 * RTOS tracing paths and, where supported by the implementation, ISRs.
 *
 * Returns:
 *
 *      true    Data was written.
 *      false   Data could not be written.
 */
// bool
// nxt_channel_rtt_write_event(
//     const uint8_t *data,
//     uint32_t length);


/*
 * ============================================================================
 * Write Command Response
 * ============================================================================
 *
 * Writes response/message data to the RESPONSE buffer.
 *
 * This is normally used by NxTrace, NxTest or other modules after processing
 * a host command.
 *
 * Returns:
 *
 *      true    Data was written.
 *      false   Data could not be written.
 */
// bool
// nxt_channel_rtt_write_response(
//     const uint8_t *data,
//     uint32_t length);


/*
 * ============================================================================
 * Process Host Command
 * ============================================================================
 *
 * Checks the shared command structure for a new command.
 *
 * The command itself is supplied by the host through the RTT control block.
 *
 * The implementation is responsible for:
 *
 *      1. Detecting a new command.
 *      2. Updating command status.
 *      3. Dispatching the command.
 *      4. Generating the command response.
 *
 * This function does not read from an RTT RX buffer.
 */
// void
// nxt_channel_rtt_process_command(void);


/*
 * ============================================================================
 * Get RTT Control Block
 * ============================================================================
 *
 * Returns the address of the RTT control block.
 *
 * This can be useful for debugger discovery or for registering the control
 * block with another subsystem.
 */
// nxt_channel_rtt_control_t *
// nxt_channel_rtt_get_control(void);


/*
 * ============================================================================
 * Get Buffer
 * ============================================================================
 *
 * Returns the descriptor for the requested RTT buffer.
 *
 * Returns:
 *
 *      Pointer to buffer descriptor on success.
 *      NULL if buffer_index is invalid.
 */
// nxt_channel_rtt_buffer_t *
// nxt_channel_rtt_get_buffer(
//     uint32_t buffer_index);


/*
 * ============================================================================
 * Flush / Service
 * ============================================================================
 *
 * RTT itself does not require a physical flush operation because the host
 * reads target RAM asynchronously.
 *
 * This service function may be used by NxCore's idle/background processing
 * path to process pending host commands.
 */
// void
// nxt_channel_rtt_service(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_CHANNEL_RTT_H */