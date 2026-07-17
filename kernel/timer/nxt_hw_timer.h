// /******************************************************************************
//  * @file    nxt_hw_timer.h
//  * @brief   Hardware timer abstraction layer
//  *
//  * This module provides the hardware time base for NxtCore-SRT.
//  *
//  * Responsibilities:
//  *  - Configure MCU timer peripheral
//  *  - Generate periodic interrupt
//  *  - Provide tick interrupt to kernel
//  *
//  * Hardware independent users should NOT access SysTick directly.
//  ******************************************************************************/

// #ifndef NXT_HW_TIMER_H
// #define NXT_HW_TIMER_H


// #include <stdint.h>


// /*
//  * Kernel tick frequency
//  *
//  * 1 tick = 1ms
//  */
// #define NXT_HW_TIMER_TICK_HZ     1000U



// /******************************************************************************
//  * Initialize hardware timer
//  *
//  * Called during kernel initialization.
//  ******************************************************************************/
// void nxt_hw_timer_init(void);



// /******************************************************************************
//  * Start hardware timer
//  ******************************************************************************/
// void nxt_hw_timer_start(void);



// /******************************************************************************
//  * Stop hardware timer
//  ******************************************************************************/
// void nxt_hw_timer_stop(void);



// /******************************************************************************
//  * Get hardware tick count
//  ******************************************************************************/
// uint32_t nxt_hw_timer_get_tick(void);



// /******************************************************************************
//  * Hardware ISR callback
//  *
//  * Called from MCU interrupt handler.
//  *
//  ******************************************************************************/
// void nxt_hw_timer_isr(void);



// #endif