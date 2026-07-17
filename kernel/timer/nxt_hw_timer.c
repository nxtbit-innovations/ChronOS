// /******************************************************************************
//  * @file    nxt_hw_timer.c
//  * @brief   STM32F401 hardware timer implementation
//  ******************************************************************************/

// #include "nxt_hw_timer.h"

// #include "stm32f401xe.h"

// #include "nxt_timer.h"
// #include "nxt_scheduler.h"
// #include "nxt_kernel.h"



// /*
//  * Kernel tick counter
//  */
// static volatile uint32_t g_hw_tick = 0;



// /******************************************************************************
//  * Initialize SysTick
//  ******************************************************************************/
// void nxt_hw_timer_init(void)
// {

//     /*
//      * Configure SysTick
//      *
//      * SystemCoreClock / 1000
//      *
//      * gives 1ms interrupt
//      */


//     SysTick_Config(
//         SystemCoreClock /
//         NXT_HW_TIMER_TICK_HZ
//     );


//     /*
//      * SysTick priority
//      *
//      * Must be higher priority than PendSV
//      */
//     NVIC_SetPriority(
//         SysTick_IRQn,
//         0xFE
//     );

// }



// /******************************************************************************
//  * Start timer
//  ******************************************************************************/
// void nxt_hw_timer_start(void)
// {
//     /*
//      * SysTick_Config already enables timer.
//      *
//      * Nothing required here.
//      */
// }



// /******************************************************************************
//  * Stop timer
//  ******************************************************************************/
// void nxt_hw_timer_stop(void)
// {
//     SysTick->CTRL = 0;
// }



// /******************************************************************************
//  * Get current hardware tick
//  ******************************************************************************/
// uint32_t nxt_hw_timer_get_tick(void)
// {
//     return g_hw_tick;
// }



// /******************************************************************************
//  * SysTick ISR
//  ******************************************************************************/

// void SysTick_Handler(void)
// {
//     nxt_hw_timer_isr();
// }



// /******************************************************************************
//  * Hardware timer ISR
//  ******************************************************************************/
// void nxt_hw_timer_isr(void)
// {

//     g_hw_tick++;


//     /*
//      * Update kernel timeouts
//      *
//      * - delay()
//      * - mutex timeout
//      * - semaphore timeout
//      */
//     nxt_scheduler_update_timeout(
//             g_hw_tick);



//     /*
//      * Update software timers
//      */
//     nxt_timer_tick();


//     /*
//      * Request reschedule
//      */
//     if(nxt_scheduler_need_reschedule())
//     {
//         SCB->ICSR =
//             SCB_ICSR_PENDSVSET_Msk;


//         __DSB();
//         __ISB();
//     }

// }