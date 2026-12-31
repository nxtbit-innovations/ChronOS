/******************************************************************************
 * @file    nxt_channel.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Logical communication-channel interface for NxtCore modules.
 *
 * @details
 * NxtChannel maps logical endpoints such as trace, control, and CLI traffic
 * to physical communication backends. A backend supplies an operation table,
 * capability bitmap, type, and name through nxt_channel_t.
 *
 * The current core uses a compile-time channel table. It performs no dynamic
 * allocation, buffering, protocol decoding, or synchronization of its own;
 * those properties are determined by the selected backend.
 *
 * Typical use:
 * @code
 * if (nxt_channel_init(NXT_CHANNEL_ID_TRACE) == NXT_CHANNEL_STATUS_OK)
 * {
 *     (void)nxt_channel_write(NXT_CHANNEL_ID_TRACE, data, length);
 * }
 * @endcode
 *
 * @note A physical backend may be mapped to more than one logical channel.
 *       Initializing or deinitializing one logical ID therefore acts on the
 *       shared physical backend used by every mapped ID.
 *
 * @warning The generic API does not serialize concurrent calls. Callers must
 *          obey the selected backend's task/ISR and producer constraints.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_CHANNEL_H
#define NXT_CHANNEL_H

#ifdef __cplusplus
extern "C"
{
#endif

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>


/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/**
 * @brief Logical communication endpoints understood by NxtChannel.
 */
typedef enum
{
    NXT_CHANNEL_ID_NONE = 0, /**< Invalid or unassigned logical endpoint. */
    NXT_CHANNEL_ID_TRACE,    /**< Target-to-host trace event stream. */
    NXT_CHANNEL_ID_CONTROL,  /**< Host command and target response endpoint. */
    NXT_CHANNEL_ID_CLI,      /**< Command-line interface endpoint. */
    NXT_CHANNEL_ID_CUSTOM,   /**< Reserved application-defined endpoint. */
    NXT_CHANNEL_ID_MAX       /**< Sentinel; not a valid channel ID. */

} nxt_channel_id_t;


/**
 * @brief Physical transport implemented by a channel backend.
 */
typedef enum
{
    NXT_CHANNEL_TYPE_NONE = 0, /**< No physical transport is mapped. */
    NXT_CHANNEL_TYPE_ITM,      /**< ARM ITM/SWO debug transport. */
    NXT_CHANNEL_TYPE_RTT,      /**< Shared-memory real-time transfer. */
    NXT_CHANNEL_TYPE_UART,     /**< Asynchronous serial transport. */
    NXT_CHANNEL_TYPE_USB,      /**< USB transport. */
    NXT_CHANNEL_TYPE_CAN,      /**< CAN-bus transport. */
    NXT_CHANNEL_TYPE_ETHERNET, /**< Ethernet transport. */
    NXT_CHANNEL_TYPE_CUSTOM    /**< Application-defined transport. */

} nxt_channel_type_t;


/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/** @brief No channel capabilities are advertised. */
#define NXT_CHANNEL_CAP_NONE              (0UL)
/** @brief Backend accepts target-originated writes. */
#define NXT_CHANNEL_CAP_WRITE             (1UL << 0)
/** @brief Backend provides target-side reads. */
#define NXT_CHANNEL_CAP_READ              (1UL << 1)
/** @brief Backend supports traffic in both directions. */
#define NXT_CHANNEL_CAP_BIDIRECTIONAL     (1UL << 2)
/** @brief Backend operations do not wait for capacity or completion. */
#define NXT_CHANNEL_CAP_NON_BLOCKING      (1UL << 3)
/** @brief Backend transports a continuous byte stream. */
#define NXT_CHANNEL_CAP_STREAMING         (1UL << 4)
/** @brief Backend can carry binary data. */
#define NXT_CHANNEL_CAP_BINARY            (1UL << 5)
/** @brief Backend can carry textual data. */
#define NXT_CHANNEL_CAP_TEXT              (1UL << 6)
/** @brief Backend provides hardware-generated timestamps. */
#define NXT_CHANNEL_CAP_HW_TIMESTAMP      (1UL << 7)
/** @brief Transport depends on an attached debugger. */
#define NXT_CHANNEL_CAP_DEBUGGER          (1UL << 8)
/** @brief Transport requires no external target I/O pins. */
#define NXT_CHANNEL_CAP_NO_EXTERNAL_IO    (1UL << 9)
/** @brief Transport is intended for deployed production use. */
#define NXT_CHANNEL_CAP_PRODUCTION        (1UL << 10)
/** @brief Backend implements the flush operation. */
#define NXT_CHANNEL_CAP_FLUSH             (1UL << 11)
/** @brief One physical backend carries multiple logical endpoints. */
#define NXT_CHANNEL_CAP_MULTIPLEXED       (1UL << 12)


/*==============================================================================
 *                         PUBLIC STATUS VALUES
 *============================================================================*/

/**
 * @brief Status values returned by channel control operations.
 */
typedef enum
{
    NXT_CHANNEL_STATUS_OK = 0,        /**< Operation completed successfully. */
    NXT_CHANNEL_STATUS_ERROR,         /**< Unspecified channel failure. */
    NXT_CHANNEL_STATUS_NOT_INITIALIZED, /**< Backend is not initialized. */
    NXT_CHANNEL_STATUS_NOT_SUPPORTED, /**< Backend does not implement the operation. */
    NXT_CHANNEL_STATUS_BUSY,          /**< Backend cannot accept the operation now. */
    NXT_CHANNEL_STATUS_NO_DATA,       /**< No receive data is available. */
    NXT_CHANNEL_STATUS_OVERFLOW,      /**< Backend capacity was exceeded. */
    NXT_CHANNEL_STATUS_TIMEOUT        /**< Operation exceeded its time limit. */

} nxt_channel_status_t;


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Operations and metadata supplied by a physical channel backend.
 *
 * @note An operation pointer may be NULL when that operation is unsupported.
 */
typedef struct
{
    /**
     * @brief Initialize or reset the physical backend.
     *
     * @return Backend-specific channel status.
     */
    nxt_channel_status_t
    (*init)(void);

    /**
     * @brief Deinitialize the physical backend.
     *
     * @return Backend-specific channel status.
     */
    nxt_channel_status_t
    (*deinit)(void);

    /**
     * @brief Transmit data through a logical endpoint.
     *
     * @param[in] channel_id Logical endpoint being written.
     * @param[in] data       Source buffer interpreted by the backend.
     * @param[in] length     Number of bytes requested.
     *
     * @return Number of bytes accepted by the backend.
     */
    uint32_t
    (*write)(
        nxt_channel_id_t channel_id,
        const uint8_t *data,
        uint32_t length
    );

    /**
     * @brief Receive data from a logical endpoint.
     *
     * @param[in]  channel_id Logical endpoint being read.
     * @param[out] data       Destination buffer interpreted by the backend.
     * @param[in]  length     Available destination capacity in bytes.
     *
     * @return Number of bytes copied to @p data.
     */
    uint32_t
    (*read)(
        nxt_channel_id_t channel_id,
        uint8_t *data,
        uint32_t length
    );

    /**
     * @brief Publish or flush pending channel output.
     *
     * @param[in] channel_id Logical endpoint to flush.
     *
     * @return Backend-specific channel status.
     */
    nxt_channel_status_t
    (*flush)(
        nxt_channel_id_t channel_id
    );

    /**
     * @brief Test whether receive data is available.
     *
     * @param[in] channel_id Logical endpoint to query.
     *
     * @retval true  At least one receive item is available.
     * @retval false No item is available or the endpoint is unsupported.
     */
    bool
    (*rx_available)(
        nxt_channel_id_t channel_id
    );

    /**
     * @brief Publish a structured command response.
     *
     * @param[in] channel_id Logical endpoint associated with the command.
     * @param[in] result     Command result code.
     * @param[in] data0      First result-specific value.
     * @param[in] data1      Second result-specific value.
     *
     * @return Backend-specific channel status.
     */
    nxt_channel_status_t
    (*response)(
        nxt_channel_id_t channel_id,
        uint32_t result,
        uint32_t data0,
        uint32_t data1
    );

    uint32_t capabilities;  /**< Bitwise OR of NXT_CHANNEL_CAP_* flags. */
    nxt_channel_type_t type; /**< Physical transport type. */
    const char *name;        /**< Null-terminated backend name. */

} nxt_channel_ops_t;


/**
 * @brief Physical channel instance routed by the NxtChannel core.
 *
 * @details
 * The core uses @ref ops for dispatch. @ref context is reserved for backend
 * state but is not interpreted by the current generic implementation.
 */
typedef struct
{
    const nxt_channel_ops_t *ops; /**< Backend operation table; may be NULL. */
    void *context;                /**< Optional backend-owned context. */

} nxt_channel_t;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initialize the backend mapped to a logical channel.
 *
 * @param[in] channel_id Logical endpoint whose backend is initialized.
 *
 * @retval NXT_CHANNEL_STATUS_OK Backend initialization succeeded.
 * @retval NXT_CHANNEL_STATUS_ERROR No backend is mapped, its operation table
 *                                  is missing, or backend initialization failed.
 * @retval NXT_CHANNEL_STATUS_NOT_SUPPORTED The backend has no init callback.
 *
 * @note The current implementation invokes the backend on every call, even
 *       when another logical ID maps to the same physical channel.
 */
nxt_channel_status_t
nxt_channel_init(
    nxt_channel_id_t channel_id
);


/**
 * @brief Deinitialize the backend mapped to a logical channel.
 *
 * @param[in] channel_id Logical endpoint whose backend is deinitialized.
 *
 * @return The status returned by the backend deinitialization callback.
 * @retval NXT_CHANNEL_STATUS_ERROR No backend or operation table is mapped.
 * @retval NXT_CHANNEL_STATUS_NOT_SUPPORTED No deinit callback is installed.
 *
 * @warning Deinitializing a shared backend also affects its other logical IDs.
 */
nxt_channel_status_t
nxt_channel_deinit(
    nxt_channel_id_t channel_id
);


/**
 * @brief Write data to a logical channel.
 *
 * @param[in] channel_id Logical endpoint to route.
 * @param[in] data       Source buffer passed unchanged to the backend.
 * @param[in] length     Requested byte count.
 *
 * @return Number of bytes accepted by the backend, or 0U when the endpoint or
 *         write callback is unavailable. Buffer validation is backend-specific.
 */
uint32_t
nxt_channel_write(
    nxt_channel_id_t channel_id,
    const uint8_t *data,
    uint32_t length
);


/**
 * @brief Read data from a logical channel.
 *
 * @param[in]  channel_id Logical endpoint to route.
 * @param[out] data       Destination buffer passed unchanged to the backend.
 * @param[in]  length     Available destination capacity in bytes.
 *
 * @return Number of bytes returned by the backend, or 0U when no backend,
 *         read callback, or data is available.
 */
uint32_t
nxt_channel_read(
    nxt_channel_id_t channel_id,
    uint8_t *data,
    uint32_t length
);


/**
 * @brief Flush or publish output for a logical channel.
 *
 * @param[in] channel_id Logical endpoint to flush.
 *
 * @return The status returned by the backend flush callback.
 * @retval NXT_CHANNEL_STATUS_ERROR No backend or operation table is mapped.
 * @retval NXT_CHANNEL_STATUS_NOT_SUPPORTED No flush callback is installed.
 */
nxt_channel_status_t
nxt_channel_flush(
    nxt_channel_id_t channel_id
);


/**
 * @brief Check whether a logical channel has receive data available.
 *
 * @param[in] channel_id Logical endpoint to query.
 *
 * @retval true  The backend reports available receive data.
 * @retval false The endpoint or callback is unavailable, or no data is ready.
 */
bool
nxt_channel_rx_available(
    nxt_channel_id_t channel_id
);


/**
 * @brief Publish a structured response for a control command.
 *
 * @param[in] channel_id Logical endpoint associated with the command.
 * @param[in] result     Command result code.
 * @param[in] data0      First result-specific value.
 * @param[in] data1      Second result-specific value.
 *
 * @return The status returned by the backend response callback.
 * @retval NXT_CHANNEL_STATUS_ERROR No backend or operation table is mapped.
 * @retval NXT_CHANNEL_STATUS_NOT_SUPPORTED No response callback is installed.
 */
nxt_channel_status_t
nxt_channel_response(
    nxt_channel_id_t channel_id,
    uint32_t result,
    uint32_t data0,
    uint32_t data1);


/**
 * @brief Get the capabilities of the mapped physical backend.
 *
 * @param[in] channel_id Logical endpoint to query.
 *
 * @return Bitwise OR of NXT_CHANNEL_CAP_* values, or NXT_CHANNEL_CAP_NONE when
 *         no backend operation table is available.
 */
uint32_t
nxt_channel_capabilities(
    nxt_channel_id_t channel_id
);


/**
 * @brief Get the physical transport type mapped to a logical channel.
 *
 * @param[in] channel_id Logical endpoint to query.
 *
 * @return Backend transport type, or NXT_CHANNEL_TYPE_NONE when unavailable.
 */
nxt_channel_type_t
nxt_channel_type(
    nxt_channel_id_t channel_id
);


/**
 * @brief Get the physical backend name mapped to a logical channel.
 *
 * @param[in] channel_id Logical endpoint to query.
 *
 * @return Backend-owned null-terminated name, or NULL when unavailable.
 */
const char *
nxt_channel_name(
    nxt_channel_id_t channel_id
);


/**
 * @brief Test whether a backend advertises every requested capability bit.
 *
 * @param[in] channel_id Logical endpoint to query.
 * @param[in] capability Capability mask to test.
 *
 * @retval true  Every bit in @p capability is advertised. A zero mask also
 *               evaluates true.
 * @retval false One or more requested bits are absent.
 */
bool
nxt_channel_has_capability(
    nxt_channel_id_t channel_id,
    uint32_t capability
);


/**
 * @brief Register a physical backend for a logical channel.
 *
 * @param[in] channel_id Logical endpoint to associate.
 * @param[in] channel    Backend object to associate with the endpoint.
 *
 * @return Channel status from the registration operation.
 *
 * @warning This function is declared as part of the interface but has no
 *          implementation in the current NxtChannel component.
 */
nxt_channel_status_t
nxt_channel_register(
    nxt_channel_id_t channel_id,
    nxt_channel_t *channel
);


/**
 * @brief Get the physical backend mapped to a logical channel.
 *
 * @param[in] channel_id Logical endpoint to resolve.
 *
 * @return Borrowed backend pointer, or NULL when no channel is mapped.
 *
 * @warning The returned object remains owned by its backend. Do not destroy
 *          it or modify its operation table.
 */
nxt_channel_t *
nxt_channel_get(
    nxt_channel_id_t channel_id
);


/*==============================================================================
 *                         C++ COMPATIBILITY
 *============================================================================*/

#ifdef __cplusplus
}
#endif

#endif /* NXT_CHANNEL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
