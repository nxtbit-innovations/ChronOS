/******************************************************************************
 * @file    module_name.h
 * @author  Your Name
 * @date    YYYY-MM-DD
 * @version 1.0.0
 * @brief   Public interface for the Module Name module.
 *
 * @details
 * This header file defines the public API, data types, constants, macros,
 * and configuration structures used by the Module Name module.
 *
 * The module provides:
 * - Feature/functionality 1
 * - Feature/functionality 2
 * - Feature/functionality 3
 *
 * Typical usage:
 * @code
 * Module_Status_t status;
 *
 * status = Module_Init();
 *
 * if (status == MODULE_STATUS_OK)
 * {
 *     Module_Start(0U);
 * }
 * @endcode
 *
 * @note
 * Call Module_Init() before using any other module API unless otherwise
 * specified.
 *
 * @warning
 * Do not call blocking APIs from interrupt context unless explicitly
 * documented as interrupt-safe.
 *
 * @copyright
 * Copyright (c) YYYY Company Name.
 * All rights reserved.
 ******************************************************************************/

#ifndef MODULE_NAME_H
#define MODULE_NAME_H


/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>


/*==============================================================================
 *                         C++ COMPATIBILITY
 *============================================================================*/

#ifdef __cplusplus
extern "C" {
#endif


/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/**
 * @brief Module software version major number.
 */
#define MODULE_VERSION_MAJOR        (1U)

/**
 * @brief Module software version minor number.
 */
#define MODULE_VERSION_MINOR        (0U)

/**
 * @brief Module software version patch number.
 */
#define MODULE_VERSION_PATCH        (0U)


/**
 * @brief Maximum number of devices supported by the module.
 */
#define MODULE_MAX_DEVICES          (4U)


/**
 * @brief Default operation timeout in milliseconds.
 */
#define MODULE_DEFAULT_TIMEOUT_MS   (1000U)


/**
 * @brief Invalid device identifier.
 */
#define MODULE_INVALID_DEVICE_ID    (0xFFU)


/**
 * @brief Checks whether a device index is valid.
 *
 * @param[in] index Device index.
 *
 * @retval true  Index is valid.
 * @retval false Index is invalid.
 */
#define MODULE_IS_VALID_INDEX(index) \
    ((uint8_t)(index) < MODULE_MAX_DEVICES)


/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/**
 * @brief Module API return status.
 *
 * This enumeration defines the possible return values from the module's
 * public API functions.
 */
typedef enum
{
    MODULE_STATUS_OK = 0,          /**< Operation completed successfully. */
    MODULE_STATUS_ERROR,           /**< General operation failure. */
    MODULE_STATUS_INVALID_PARAM,   /**< One or more parameters are invalid. */
    MODULE_STATUS_NOT_INITIALIZED, /**< Module has not been initialized. */
    MODULE_STATUS_BUSY,            /**< Module is currently busy. */
    MODULE_STATUS_TIMEOUT,         /**< Operation timed out. */
    MODULE_STATUS_NOT_SUPPORTED    /**< Requested operation is not supported. */

} Module_Status_t;


/**
 * @brief Public operating states of the module.
 */
typedef enum
{
    MODULE_PUBLIC_STATE_UNINITIALIZED = 0, /**< Module is not initialized. */
    MODULE_PUBLIC_STATE_IDLE,              /**< Module is initialized and idle. */
    MODULE_PUBLIC_STATE_BUSY,              /**< Module is processing an operation. */
    MODULE_PUBLIC_STATE_ERROR              /**< Module encountered an error. */

} Module_State_t;


/**
 * @brief Supported module operating modes.
 */
typedef enum
{
    MODULE_MODE_NORMAL = 0, /**< Normal operating mode. */
    MODULE_MODE_LOW_POWER,  /**< Low-power operating mode. */
    MODULE_MODE_TEST        /**< Test/debug operating mode. */

} Module_Mode_t;


/*==============================================================================
 *                         PUBLIC TYPE DEFINITIONS
 *============================================================================*/

/**
 * @brief Device identifier type.
 */
typedef uint8_t Module_DeviceId_t;


/**
 * @brief Module event callback function type.
 *
 * @param[in] event_id Identifier of the generated event.
 * @param[in] context  User-provided callback context.
 *
 * @return None.
 *
 * @note
 * The callback may execute from interrupt or task context depending on the
 * module implementation. Refer to the specific API documentation.
 */
typedef void (*Module_Callback_t)(uint32_t event_id, void *context);


/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

/**
 * @brief Module initialization configuration.
 *
 * This structure contains configuration parameters supplied to the module
 * during initialization.
 */
typedef struct
{
    uint32_t timeout_ms;      /**< Default operation timeout in milliseconds. */

    uint8_t device_count;     /**< Number of configured devices.
                               *   Valid range: 1 to MODULE_MAX_DEVICES.
                               */

    Module_Mode_t mode;       /**< Initial module operating mode. */

    bool enable_feature_x;    /**< Enables optional feature X when true. */

} Module_Config_t;


/**
 * @brief Information associated with a device.
 */
typedef struct
{
    Module_DeviceId_t id; /**< Device identifier. */

    bool active;          /**< Indicates whether the device is active. */

    uint32_t error_count; /**< Number of errors associated with the device. */

} Module_DeviceInfo_t;


/**
 * @brief Module diagnostic information.
 */
typedef struct
{
    uint32_t total_operations; /**< Total number of operations performed. */

    uint32_t error_count;      /**< Total number of detected errors. */

    uint32_t timeout_count;    /**< Total number of operation timeouts. */

} Module_Diagnostics_t;


/*==============================================================================
 *                            PUBLIC CONSTANTS
 *============================================================================*/

/*
 * If global constant objects need to be exposed, declare them here using
 * extern and define them once in the corresponding .c file.
 */

/**
 * @brief Human-readable module name.
 */
extern const char g_moduleName[];


/*==============================================================================
 *                         EXTERNAL VARIABLES
 *============================================================================*/

/*
 * Global variables should generally be avoided.
 * Prefer getter/setter functions where practical.
 *
 * If a global variable must be exposed:
 */

/**
 * @brief Number of errors detected by the module.
 *
 * @note
 * Prefer Module_GetDiagnostics() over direct access when possible.
 */
extern uint32_t g_moduleErrorCount;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initializes the module.
 *
 * @details
 * Initializes internal module state and configures all hardware resources
 * required by the module.
 *
 * This function must be called before using other module APIs.
 *
 * @retval MODULE_STATUS_OK
 *         Module initialized successfully.
 *
 * @retval MODULE_STATUS_ERROR
 *         Hardware or internal initialization failed.
 *
 * @retval MODULE_STATUS_BUSY
 *         Module initialization is already in progress.
 *
 * @note
 * Calling this function more than once may either return success without
 * reinitializing the module or may reinitialize it depending on the
 * implementation.
 *
 * @see Module_DeInit()
 */
Module_Status_t Module_Init(void);


/**
 * @brief Initializes the module using user-supplied configuration.
 *
 * @param[in] config Pointer to the module configuration structure.
 *
 * @retval MODULE_STATUS_OK
 *         Module initialized successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         @p config is NULL or contains invalid configuration values.
 *
 * @retval MODULE_STATUS_ERROR
 *         Module initialization failed.
 *
 * @pre
 * @p config must remain valid for the duration of this function call.
 *
 * @see Module_Config_t
 * @see Module_DeInit()
 */
Module_Status_t Module_InitWithConfig(const Module_Config_t *config);


/**
 * @brief Deinitializes the module.
 *
 * @details
 * Releases resources associated with the module and restores it to the
 * uninitialized state.
 *
 * @return None.
 *
 * @note
 * Any operation currently in progress should be stopped before calling
 * this function.
 *
 * @see Module_Init()
 */
void Module_DeInit(void);


/**
 * @brief Starts an operation for the specified device.
 *
 * @param[in] device_id Device identifier.
 *
 * @retval MODULE_STATUS_OK
 *         Operation started successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         @p device_id is invalid.
 *
 * @retval MODULE_STATUS_NOT_INITIALIZED
 *         Module has not been initialized.
 *
 * @retval MODULE_STATUS_BUSY
 *         Module is already processing another operation.
 *
 * @pre
 * Module_Init() must have completed successfully.
 *
 * @post
 * On success, the module enters MODULE_PUBLIC_STATE_BUSY.
 */
Module_Status_t Module_Start(Module_DeviceId_t device_id);


/**
 * @brief Stops the currently active operation.
 *
 * @retval MODULE_STATUS_OK
 *         Operation stopped successfully.
 *
 * @retval MODULE_STATUS_NOT_INITIALIZED
 *         Module has not been initialized.
 *
 * @retval MODULE_STATUS_ERROR
 *         Operation could not be stopped.
 *
 * @post
 * On success, the module returns to MODULE_PUBLIC_STATE_IDLE.
 */
Module_Status_t Module_Stop(void);


/**
 * @brief Gets the current module state.
 *
 * @return Current module state.
 *
 * @see Module_State_t
 */
Module_State_t Module_GetState(void);


/**
 * @brief Sets the module operating mode.
 *
 * @param[in] mode Requested operating mode.
 *
 * @retval MODULE_STATUS_OK
 *         Operating mode changed successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         The supplied mode is invalid.
 *
 * @retval MODULE_STATUS_BUSY
 *         Operating mode cannot be changed while the module is busy.
 */
Module_Status_t Module_SetMode(Module_Mode_t mode);


/**
 * @brief Gets the current module operating mode.
 *
 * @return Current operating mode.
 */
Module_Mode_t Module_GetMode(void);


/**
 * @brief Gets information for a specified device.
 *
 * @param[in]  device_id Device identifier.
 * @param[out] info      Pointer to the structure where device information
 *                       will be stored.
 *
 * @retval MODULE_STATUS_OK
 *         Device information was retrieved successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         @p device_id is invalid or @p info is NULL.
 */
Module_Status_t Module_GetDeviceInfo(Module_DeviceId_t device_id,
                                     Module_DeviceInfo_t *info);


/**
 * @brief Processes input data.
 *
 * @param[in]     input      Pointer to input data.
 * @param[in]     input_len  Number of bytes in the input buffer.
 * @param[out]    output     Pointer to output buffer.
 * @param[in,out] output_len On input, size of @p output buffer.
 *                           On output, number of bytes written.
 *
 * @retval MODULE_STATUS_OK
 *         Data processed successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         One or more arguments are invalid.
 *
 * @retval MODULE_STATUS_ERROR
 *         Data processing failed.
 *
 * @note
 * @p output_len must point to a variable containing the available output
 * buffer size before the function is called.
 */
Module_Status_t Module_Process(const uint8_t *input,
                               size_t input_len,
                               uint8_t *output,
                               size_t *output_len);


/**
 * @brief Registers a module event callback.
 *
 * @param[in] callback Callback function to register.
 * @param[in] context  Optional user-defined callback context.
 *
 * @retval MODULE_STATUS_OK
 *         Callback registered successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         @p callback is NULL.
 *
 * @warning
 * If callbacks execute from interrupt context, the callback must not perform
 * blocking operations.
 */
Module_Status_t Module_RegisterCallback(Module_Callback_t callback,
                                        void *context);


/**
 * @brief Retrieves module diagnostic information.
 *
 * @param[out] diagnostics Pointer to the diagnostics structure.
 *
 * @retval MODULE_STATUS_OK
 *         Diagnostic information returned successfully.
 *
 * @retval MODULE_STATUS_INVALID_PARAM
 *         @p diagnostics is NULL.
 */
Module_Status_t Module_GetDiagnostics(Module_Diagnostics_t *diagnostics);


/**
 * @brief Clears module diagnostic counters.
 *
 * @return None.
 */
void Module_ClearDiagnostics(void);


/**
 * @brief Performs periodic module processing.
 *
 * @details
 * This function can be called periodically from the main loop or from an
 * RTOS task if the module requires background processing.
 *
 * @return None.
 *
 * @note
 * The required call frequency depends on the module implementation.
 */
void Module_ProcessTask(void);


/*==============================================================================
 *                          INLINE FUNCTIONS
 *============================================================================*/

/**
 * @brief Checks whether the module is currently busy.
 *
 * @retval true  Module is busy.
 * @retval false Module is not busy.
 */
static inline bool Module_IsBusy(void)
{
    return (Module_GetState() == MODULE_PUBLIC_STATE_BUSY);
}


/*==============================================================================
 *                         C++ COMPATIBILITY
 *============================================================================*/

#ifdef __cplusplus
}
#endif


#endif /* MODULE_NAME_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/