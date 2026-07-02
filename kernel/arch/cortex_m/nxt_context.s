.syntax unified
.cpu cortex-m4
.thumb

.global PendSV_Handler
.global SVC_Handler

.extern nxt_tcb_t *nxt_current_tcb;
.extern nxt_tcb_t *nxt_next_tcb;


/* =========================================================
 * PendSV_Handler - Context Switch
 * ========================================================= */
PendSV_Handler:

    /* -----------------------------------------------------
     * 1. Get current task PSP
     * ----------------------------------------------------- */
    MRS     R0, PSP

    /* -----------------------------------------------------
     * 2. Save R4-R11 (callee-saved registers)
     * ----------------------------------------------------- */
    STMDB   R0!, {R4-R11}

    /* -----------------------------------------------------
     * 3. Save updated stack pointer of current task
     * ----------------------------------------------------- */
    LDR     R1, =nxt_current_tcb
    LDR     R2, [R1]             /* current_tcb           */
    STR     R0, [R2]             /* current_tcb->sp = PSP */

    /* -----------------------------------------------------
     * 4. Load next task stack pointer
     * ----------------------------------------------------- */
    LDR     R1, =nxt_next_tcb
    LDR     R2, [R1]             /* next_tcb             */
    LDR     R0, [R2]             /* next_tcb->sp         */

    /* -----------------------------------------------------
     * 5. Restore R4-R11 of next task
     * ----------------------------------------------------- */
    LDMIA   R0!, {R4-R11}

    /* -----------------------------------------------------
     * 6. Update PSP with next task stack
     * ----------------------------------------------------- */
    MSR     PSP, R0

    /* -----------------------------------------------------
     * 7. Return to Thread mode using PSP
     * ----------------------------------------------------- */
    ORR     LR, LR, #0x04
    BX      LR

/*----------------------------------------------------------
 * SVC_Handler - Starts the very first task.
 *---------------------------------------------------------*/
SVC_Handler:

    /* Load current task's PSP */
    LDR     R0, =nxt_current_tcb
    LDR     R0, [R0]

    /* Load current_tcb->sp */
    LDR     R1, [R0]

    /* Restore R4-R11 */
    LDMIA   R1!, {R4-R11}

    /* Set PSP */
    MSR     PSP, R1

    /* Switch to PSP */
    MOVS    R2, #2
    MSR     CONTROL, R2
    ISB

    /* Exception return */
    LDR     LR, =0xFFFFFFFD
    BX      LR
