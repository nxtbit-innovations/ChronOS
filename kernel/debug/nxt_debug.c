#include "nxt_debug.h"
#include "stm32f401xe.h"
#include "core_cm4.h"   // CMSIS

/* =========================================================
 * INIT ITM (SWO)
 * ========================================================= */
void nxt_debug_init(void)
{
#if NXT_DEBUG_USE_ITM
    /* Enable trace */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    /* Enable ITM */
    ITM->LAR = 0xC5ACCE55;
    ITM->TCR = ITM_TCR_ITMENA_Msk |
               ITM_TCR_TSENA_Msk  |
               ITM_TCR_SYNCENA_Msk;

    ITM->TER = 1; // enable stimulus port 0
#endif
}

/* =========================================================
 * SEND EVENT (lightweight trace packet)
 * Format:
 * [event_id][a][b][cycle_count]
 * ========================================================= */
void nxt_debug_event(nxt_debug_event_t evt, uint32_t a, uint32_t b)
{
#if NXT_DEBUG_ENABLE && NXT_DEBUG_USE_ITM
    uint32_t ts = DWT->CYCCNT;

    /* stimulus port 0 */
    ITM->PORT[0].u32 = evt;
    ITM->PORT[0].u32 = a;
    ITM->PORT[0].u32 = b;
    ITM->PORT[0].u32 = ts;
#else
    (void)evt; (void)a; (void)b;
#endif
}

/* Optional human debug */
void nxt_debug_task(const char *name, uint32_t state)
{
    (void)name;
    (void)state;
}