/**
 * =========================================================
 * NxtCore-SRT
 * Kernel Panic
 * ========================================================= *
 *
 * A kernel panic represents a non-recoverable error inside
 * the RTOS.
 *
 * After a panic occurs:
 *
 *  - Scheduler is stopped
 *  - Panic information is stored
 *  - Debug event is emitted
 *  - User hook is called
 *  - CPU enters infinite halt
 *
 *  * Supports:
 *  - Assertions
 *  - Kernel panic
 *  - HardFault / MemManage / BusFault / UsageFault decode
 *  - Optional stack dump
 *  - Register snapshot (Cortex-M exception frame)
 *
 * Designed for:
 *  - Debug visibility (ITM/UART)
 *  - Future secure crash logging
 *  - Minimal overhead in normal execution
 * 
 * Future versions:
 *      - Crash dump
 *      - Memory dump
 *      - Flash logging
 *      - Watchdog reset
 *
 * =========================================================
 */

#ifndef NXT_PANIC_H
#define NXT_PANIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================
 * CONFIG
 * ========================================================= */

#ifndef NXT_PANIC_ENABLE_STACK_DUMP
#define NXT_PANIC_ENABLE_STACK_DUMP 1
#endif

#ifndef NXT_PANIC_STACK_DUMP_SIZE
#define NXT_PANIC_STACK_DUMP_SIZE   10
#endif

/* =========================================================
 * PANIC REASON
 * ========================================================= */
typedef enum
{
    NXT_PANIC_UNKNOWN = 0,
    NXT_PANIC_OS_INIT,
    NXT_PANIC_NULL_POINTER,
    NXT_PANIC_STACK_OVERFLOW,
    NXT_PANIC_HEAP_CORRUPTION,
    NXT_PANIC_INVALID_STATE,
    NXT_PANIC_INVALID_PRIORITY,
    NXT_PANIC_LIST_CORRUPTION,
    NXT_PANIC_SCHEDULER_ERROR,
    NXT_PANIC_CONTEXT_SWITCH,
    NXT_PANIC_ASSERT,
    NXT_PANIC_HARDFAULT,
    NXT_PANIC_MEMFAULT,
    NXT_PANIC_BUSFAULT,
    NXT_PANIC_USAGEFAULT,
    NXT_PANIC_USER
} nxt_panic_reason_t;

/* =========================================================
 * CPU CONTEXT (exception frame)
 * ========================================================= */

typedef struct
{
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;

    uint32_t lr;
    uint32_t pc;
    uint32_t sp;
    uint32_t xpsr;

    uint32_t msp;
    uint32_t psp;

    uint32_t control;
    uint32_t primask;
    uint32_t basepri;
    uint32_t faultmask;
} nxt_cpu_context_t;

/* =========================================================
 * FAULT REGISTERS
 * ========================================================= */

typedef struct
{
    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t mmfar;
    uint32_t bfar;
    uint32_t shcsr;
} nxt_fault_regs_t;

/* =========================================================
 * PANIC INFORMATION
 * ========================================================= */
typedef struct
{
    nxt_panic_reason_t reason;

    const char *file;
    uint32_t line;
    const char *message;

    /* runtime info */
    uint32_t tick;

    /* task */
    void *task;

    /* CPU context (if available) */
    nxt_cpu_context_t cpu;

    /* fault registers */
    nxt_fault_regs_t fault;

#if NXT_PANIC_ENABLE_STACK_DUMP
    uint32_t stack[NXT_PANIC_STACK_DUMP_SIZE];
    uint32_t stack_size;
#endif

} nxt_panic_info_t;

/* =========================================================
 * API
 * ========================================================= */
void nxt_kernel_panic(
    nxt_panic_reason_t reason,
    const char *file,
    uint32_t    line,
    const char *message);

const nxt_panic_info_t *nxt_panic_get_info(void);

/* Called from HardFault handler */
void nxt_panic_from_exception(nxt_panic_reason_t reason,
                              nxt_cpu_context_t *ctx);

/* retrieve last panic */
const nxt_panic_info_t *nxt_panic_get_info(void);

/* =========================================================
 * USER OVERRIDE
 * ========================================================= */
__attribute__((weak))
void nxt_panic_user_hook(const nxt_panic_info_t *info);

/* =========================================================
 * FAULT HANDLER
 * ========================================================= */
void nxt_panic_hardfault_handler_c(uint32_t *stack_frame);

/* =========================================================
 * ASSERT
 * ========================================================= */
#define NXT_ASSERT(expr)                         \
    do                                           \
    {                                            \
        if (!(expr))                             \
        {                                        \
            nxt_kernel_panic(                    \
                NXT_PANIC_ASSERT,                \
                __FILE__,                        \
                __LINE__,                        \
                #expr);                          \
        }                                        \
    } while (0)


#define NXT_KERNEL_PANIC(reason, message)        \
    do                                           \
    {                                            \
        nxt_kernel_panic(                        \
            reason,                              \
            __FILE__,                            \
            __LINE__,                            \
            message);                            \
    } while(0)      

#ifdef __cplusplus
}
#endif

#endif
