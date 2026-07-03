#include "nxt_syscall.h"
#include "nxt_port.h"
#include "nxt_kernel.h"

/* Called from assembly SVC handler */
void nxt_svc_handler_c(uint32_t *stack_frame)
{
    uint16_t *pc = (uint16_t *)stack_frame[6];

    uint8_t svc_number =
        ((uint8_t *)pc)[-2];

    switch (svc_number)
    {
        case NXT_SVC_START_BOOTSTRAP:
            if(nxt_kernel_is_running()){
                while(1){
                    /* Should never return */
                }
            }
            nxt_kernel_set_running();
            nxt_start_first_task();
            break;

        case NXT_SVC_SYSCALL:

            nxt_syscall_dispatch((nxt_syscall_req_t *)stack_frame[0]);
            break;

        default:

            while (1)
            {
            }
    }
}