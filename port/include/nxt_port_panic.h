
/******************************************************************************
 * @file    nxt_port_panic.h
 * @brief   Generic processor-port panic diagnostic interface.
 ******************************************************************************/

#ifndef NXT_PORT_PANIC_H
#define NXT_PORT_PANIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Capture processor-specific panic diagnostics.
 *
 * @param[in]  exception_context Opaque exception context, or NULL for software panic entry.
 * @param[out] diagnostics_size  Captured diagnostic record size in bytes.
 *
 * @return Pointer to the port-owned diagnostic record, or NULL if
 *         diagnostic capture is unavailable.
 *
 * @note
 * The returned record must remain valid after this function returns.
 */
const void *nxt_port_panic_capture(
    const void *exception_context,
    uint32_t *diagnostics_size);

#ifdef __cplusplus
}
#endif

#endif /* NXT_PORT_PANIC_H */
