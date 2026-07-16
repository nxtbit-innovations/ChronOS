#include "nxt_debug.h"
#include "stm32f401xe.h"
#include "core_cm4.h"   // CMSIS
#include <stdio.h>
#include "nxt_kernel.h"
/* =========================================================
 * INIT ITM (SWO)
 * ========================================================= */
void nxt_debug_init(void)
{
#if NXT_DEBUG_USE_ITM
// #ifdef ITM_LAR
    ITM->LAR = 0xC5ACCE55;
// #endif

    /* Disable all stimulus ports */
    ITM->TER = 0;


    /* Enable only port 0 */
    ITM->TER = (1 << 0);

    /* Enable ITM */
    ITM->TCR =
        ITM_TCR_ITMENA_Msk |
        ITM_TCR_SYNCENA_Msk |
        ITM_TCR_TSENA_Msk;
#endif
}

/* =========================================================
 * SEND EVENT (lightweight trace packet)
 * Format:
 * [event_id][a][b][cycle_count]
 * ========================================================= */
void nxt_debug_event(nxt_debug_event_t evt, uint32_t a, uint32_t b)
{
#if NXT_DEBUG_ENABLE && NXT_DEBUG_USE_ITM && 0
    uint32_t ts = DWT->CYCCNT;

    /* stimulus port 0 */

    // __disable_irq();

    char buffer[96];


    int len = snprintf(buffer, sizeof(buffer),
                       "[%d] A:%ul B:%d\r\n",
                       (uint32_t)evt,
                       (uint32_t)a,
                       (uint32_t)b);

    // while (ITM->PORT[0].u32 == 0U)
    // {
    //     /* wait until port ready */
    // }
    if (len <= 0)
        return;

    for (int i = 0; i < len; i++)
    {
        ITM->PORT[0].u8 = buffer[i];
    }
    // __enable_irq();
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
