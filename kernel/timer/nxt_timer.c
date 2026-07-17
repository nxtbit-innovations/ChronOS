// /******************************************************************************
//  * @file    nxt_timer.c
//  * @brief   Software timer implementation
//  ******************************************************************************/
// #include "nxt_timer.h"
// #include "nxt_kernel.h"



// typedef struct
// {
//     /* Active timer list */
//     nxt_list_t active_list;

//     /* Current tick */
//     uint32_t tick;

// } nxt_timer_manager_t;



// static nxt_timer_manager_t g_timer;



// /******************************************************************************
//  * Initialize timer manager
//  ******************************************************************************/

// void nxt_timer_init(void)
// {

//     nxt_list_init(
//         &g_timer.active_list
//     );

//     g_timer.tick = 0;

// }




// /******************************************************************************
//  * Create timer
//  ******************************************************************************/

// void nxt_timer_create
// (
//     nxt_timer_t *timer,

//     uint32_t period,

//     bool periodic,

//     nxt_timer_callback_t callback,

//     void *arg
// )
// {

//     if(timer == NULL)
//         return;

//     timer->period   = period;
//     timer->periodic = periodic;
//     timer->callback = callback;
//     timer->arg      =  args;
//     timer->state    = NXT_TIMER_STOPPED;

//     timer->expiry_tick = 0;

// }



// /******************************************************************************
//  * Start timer
//  ******************************************************************************/

// void nxt_timer_start ( nxt_timer_t *timer )
// {
//     uint32_t irq;

//     if(timer == NULL)
//         return;

//     irq = nxt_kernel_enter_critical();

//     timer->expiry_tick = g_timer.tick + timer->period;

//     timer->state = NXT_TIMER_RUNNING;



//     nxt_list_push_back(
//         &g_timer.active_list,
//         &timer->node
//     );

//     nxt_kernel_exit_critical(irq);

// }



// /******************************************************************************
//  * Stop timer
//  ******************************************************************************/
// void nxt_timer_stop( nxt_timer_t *timer )
// {
//     uint32_t irq;

//     if(timer == NULL)
//         return;

//     irq = nxt_kernel_enter_critical();

//     if(timer->state == NXT_TIMER_RUNNING) {
//         nxt_list_remove(
//             &g_timer.active_list,
//             &timer->node
//         );

//         timer->state = NXT_TIMER_STOPPED;
//     }

//     nxt_kernel_exit_critical(irq);
// }



// /******************************************************************************
//  * Timer tick
//  ******************************************************************************/
// void nxt_timer_tick(void)
// {
//     nxt_list_node_t *node;

//     g_timer.tick++;

//     node =  g_timer.active_list.head;

//     while(node != NULL)
//     {

//         nxt_list_node_t *next = node->next;

//         nxt_timer_t *timer = NXT_CONTAINER_OF(
//                                     node,
//                                     nxt_timer_t,
//                                     node);

//         if((int32_t)(g_timer.tick - timer->expiry_tick) >= 0) {

//             if(timer->callback != NULL) {
//                 timer->callback(
//                     timer->arg
//                 );
//             }

//             if(timer->periodic) {
//                 timer->expiry_tick = g_timer.tick + timer->period;
//             }
//             else {
//                 nxt_timer_stop(timer);
//             }
//         }

//         node = next;
//     }
// }
