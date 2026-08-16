/**
 * ============================================================================
 * @file    nxt_channel.h
 *
 * @brief   NxChannel Generic Communication Channel Interface
 *
 * ============================================================================
 *
 * NxChannel provides a hardware-independent abstraction between NxCore
 * modules and communication channel implementations.
 *
 * A physical channel may provide multiple logical channel IDs.
 *
 * Example:
 *
 *      nxt_channel_rtt
 *          |
 *          +-- NXT_CHANNEL_ID_TRACE
 *          +-- NXT_CHANNEL_ID_CONTROL
 *          +-- NXT_CHANNEL_ID_RESPONSE
 *
 * Typical users:
 *      - NxTrace
 *      - NxTest
 *      - NxCLI
 *      - NxDownload
 *      - Diagnostic modules
 *
 * Typical physical channel implementations:
 *      - RTT
 *      - ITM / SWO
 *      - UART
 *      - USB
 *      - CAN
 *      - Ethernet
 *
 * The channel layer is responsible for:
 *      - Physical channel initialization
 *      - Logical channel routing
 *      - Data transmission
 *      - Data reception
 *      - Optional flushing
 *      - Capability reporting
 *
 * The channel layer is NOT responsible for:
 *      - Trace event generation
 *      - Test execution
 *      - Command interpretation
 *      - Protocol decoding
 *      - Application-specific packet formatting
 *
 * Design principles:
 *      - Hardware independent
 *      - No dynamic allocation
 *      - Deterministic execution
 *      - Reusable by multiple NxCore modules
 *      - Supports multiple physical backends
 *      - Supports multiple logical channels per backend
 *
 * ============================================================================
 */

#ifndef NXT_CHANNEL_H
#define NXT_CHANNEL_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include <stdbool.h>


/**
 * ============================================================================
 * Logical Channel IDs
 * ============================================================================
 *
 * Identifies a logical communication endpoint.
 *
 * Multiple logical IDs may be mapped to the same physical channel.
 *
 * Example:
 *
 *      TRACE
 *      CONTROL
 *      RESPONSE
 *
 * may all be provided by one RTT channel.
 */
typedef enum
{
    NXT_CHANNEL_ID_NONE = 0,

    /* NxtTrace event stream. */
    NXT_CHANNEL_ID_TRACE,

    /* Host-to-target command/control stream. */
    NXT_CHANNEL_ID_CONTROL,

    /* CLI communication. */
    NXT_CHANNEL_ID_CLI,

    /* Reserved for future logical channels. */
    NXT_CHANNEL_ID_CUSTOM,

    NXT_CHANNEL_ID_MAX

} nxt_channel_id_t;


/**
 * ============================================================================
 * Channel Types
 * ============================================================================
 *
 * Identifies the underlying physical communication mechanism.
 */
typedef enum
{
    NXT_CHANNEL_TYPE_NONE = 0,

    /* Debug / trace channels. */
    NXT_CHANNEL_TYPE_ITM,
    NXT_CHANNEL_TYPE_RTT,

    /* Serial communication. */
    NXT_CHANNEL_TYPE_UART,

    /* USB communication. */
    NXT_CHANNEL_TYPE_USB,

    /* CAN communication. */
    NXT_CHANNEL_TYPE_CAN,

    /* Network communication. */
    NXT_CHANNEL_TYPE_ETHERNET,

    /* Reserved for future channel implementations. */
    NXT_CHANNEL_TYPE_CUSTOM

} nxt_channel_type_t;


/**
 * ============================================================================
 * Channel Capability Flags
 * ============================================================================
 */

#define NXT_CHANNEL_CAP_NONE              (0UL)
#define NXT_CHANNEL_CAP_WRITE             (1UL << 0)
#define NXT_CHANNEL_CAP_READ              (1UL << 1)
#define NXT_CHANNEL_CAP_BIDIRECTIONAL     (1UL << 2)
#define NXT_CHANNEL_CAP_NON_BLOCKING      (1UL << 3)
#define NXT_CHANNEL_CAP_STREAMING         (1UL << 4)
#define NXT_CHANNEL_CAP_BINARY            (1UL << 5)
#define NXT_CHANNEL_CAP_TEXT              (1UL << 6)
#define NXT_CHANNEL_CAP_HW_TIMESTAMP      (1UL << 7)
#define NXT_CHANNEL_CAP_DEBUGGER          (1UL << 8)
#define NXT_CHANNEL_CAP_NO_EXTERNAL_IO    (1UL << 9)
#define NXT_CHANNEL_CAP_PRODUCTION        (1UL << 10)
#define NXT_CHANNEL_CAP_FLUSH             (1UL << 11)
#define NXT_CHANNEL_CAP_MULTIPLEXED       (1UL << 12)


/**
 * ============================================================================
 * Channel Status
 * ============================================================================
 */

typedef enum
{
    NXT_CHANNEL_STATUS_OK = 0,

    NXT_CHANNEL_STATUS_ERROR,

    NXT_CHANNEL_STATUS_NOT_INITIALIZED,

    NXT_CHANNEL_STATUS_NOT_SUPPORTED,

    NXT_CHANNEL_STATUS_BUSY,

    NXT_CHANNEL_STATUS_NO_DATA,

    NXT_CHANNEL_STATUS_OVERFLOW,

    NXT_CHANNEL_STATUS_TIMEOUT

} nxt_channel_status_t;


/**
 * ============================================================================
 * Channel Operations
 * ============================================================================
 *
 * Operations implemented by a physical channel backend.
 *
 * The logical channel ID is passed to read/write operations so that one
 * physical backend can expose multiple logical communication endpoints.
 *
 * Example:
 *
 *      RTT
 *       |
 *       +-- TRACE     -> RTT event buffer
 *       +-- CONTROL   -> RTT command area
 *       +-- RESPONSE  -> RTT response buffer
 *
 * Not every backend needs to support every operation.
 */
typedef struct
{
    /**
     * Initialize the physical channel.
     */
    nxt_channel_status_t
    (*init)(void);


    /**
     * Deinitialize the physical channel.
     */
    nxt_channel_status_t
    (*deinit)(void);


    /**
     * Transmit data through a logical channel.
     *
     * @param channel_id Logical channel endpoint.
     * @param data       Data to transmit.
     * @param length     Number of bytes to transmit.
     *
     * @return Number of bytes accepted.
     */
    uint32_t
    (*write)(
        nxt_channel_id_t channel_id,
        const uint8_t *data,
        uint32_t length
    );


    /**
     * Receive data from a logical channel.
     *
     * @param channel_id Logical channel endpoint.
     * @param data       Destination buffer.
     * @param length     Maximum number of bytes to receive.
     *
     * @return Number of bytes received.
     */
    uint32_t
    (*read)(
        nxt_channel_id_t channel_id,
        uint8_t *data,
        uint32_t length
    );


    /**
     * Flush pending channel output.
     *
     * @param channel_id Logical channel endpoint.
     */
    nxt_channel_status_t
    (*flush)(
        nxt_channel_id_t channel_id
    );


    /**
     * Check whether data is available for reception.
     *
     * @param channel_id Logical channel endpoint.
     */
    bool
    (*rx_available)(
        nxt_channel_id_t channel_id
    );

    /**
     * Set command response
     *
     * @param channel_id Logical channel endpoint.
     * @param result     Command result
     * @param data0      data 0
     * @param data1      data 1
     */
    nxt_channel_status_t
    (*response)(
        nxt_channel_id_t channel_id,
        uint32_t result,
        uint32_t data0,
        uint32_t data1
    );


    /**
     * Physical channel capability bitmap.
     */
    uint32_t capabilities;


    /**
     * Physical channel type.
     */
    nxt_channel_type_t type;


    /**
     * Human-readable physical channel name.
     */
    const char *name;

} nxt_channel_ops_t;


/**
 * ============================================================================
 * Channel Object
 * ============================================================================
 *
 * Represents one physical communication backend.
 *
 * One channel object may provide multiple logical channel IDs.
 *
 * Example:
 *
 *      nxt_channel_rtt
 *
 *          TRACE
 *          CONTROL
 *          RESPONSE
 *
 *          all use the same nxt_channel_t object.
 */
typedef struct
{
    /**
     * Channel operations.
     */
    const nxt_channel_ops_t *ops;


    /**
     * Optional backend-specific context.
     */
    void *context;

} nxt_channel_t;


/**
 * ============================================================================
 * Channel API
 * ============================================================================
 */


/**
 * Initialize the physical channel associated with the logical channel ID.
 */
nxt_channel_status_t
nxt_channel_init(
    nxt_channel_id_t channel_id
);


/**
 * Deinitialize the physical channel associated with the logical channel ID.
 */
nxt_channel_status_t
nxt_channel_deinit(
    nxt_channel_id_t channel_id
);


/**
 * Write data to a logical channel.
 *
 * The NxChannel subsystem resolves the logical channel ID to the configured
 * physical backend.
 *
 * @return Number of bytes accepted by the channel.
 */
uint32_t
nxt_channel_write(
    nxt_channel_id_t channel_id,
    const uint8_t *data,
    uint32_t length
);


/**
 * Read data from a logical channel.
 *
 * @return Number of bytes received.
 */
uint32_t
nxt_channel_read(
    nxt_channel_id_t channel_id,
    uint8_t *data,
    uint32_t length
);


/**
 * Flush pending output for a logical channel.
 */
nxt_channel_status_t
nxt_channel_flush(
    nxt_channel_id_t channel_id
);


/**
 * Check whether RX data is available.
 */
bool
nxt_channel_rx_available(
    nxt_channel_id_t channel_id
);

/**
 * Response for the command
 */
nxt_channel_status_t
nxt_channel_response(
    nxt_channel_id_t channel_id,
    uint32_t result,
    uint32_t data0,
    uint32_t data1);

/**
 * Get the physical channel capabilities associated with a logical channel.
 */
uint32_t
nxt_channel_capabilities(
    nxt_channel_id_t channel_id
);


/**
 * Get the physical channel type associated with a logical channel.
 */
nxt_channel_type_t
nxt_channel_type(
    nxt_channel_id_t channel_id
);


/**
 * Get the physical channel name associated with a logical channel.
 */
const char *
nxt_channel_name(
    nxt_channel_id_t channel_id
);


/**
 * Check whether the channel associated with a logical ID supports a
 * capability.
 */
bool
nxt_channel_has_capability(
    nxt_channel_id_t channel_id,
    uint32_t capability
);


/**
 * ============================================================================
 * Channel Registration / Lookup
 * ============================================================================
 *
 * Internal channel management.
 *
 * A physical channel may be registered against multiple logical IDs.
 *
 * Example:
 *
 *      TRACE    -> nxt_channel_rtt
 *      CONTROL  -> nxt_channel_rtt
 *      RESPONSE -> nxt_channel_rtt
 *
 * These functions are primarily intended for the NxtChannel implementation
 * and backend registration.
 */


/**
 * Register a physical channel for a logical channel ID.
 */
nxt_channel_status_t
nxt_channel_register(
    nxt_channel_id_t channel_id,
    nxt_channel_t *channel
);


/**
 * Get the physical channel associated with a logical channel ID.
 *
 * The returned object is owned by NxtChannel.
 * The caller must not modify or destroy it.
 */
nxt_channel_t *
nxt_channel_get(
    nxt_channel_id_t channel_id
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_CHANNEL_H */
