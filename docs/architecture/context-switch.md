# Cortex-M4 PendSV context switch

PendSV runs in Handler mode using MSP. The interrupted task uses PSP, so its hardware exception frame is on its task stack. Entry from Thread mode stacks R0?R3, R12, LR, PC, and xPSR for a basic frame. The Cortex-M4 port gives PendSV the lowest configurable exception priority.

## Save, commit and restore

1. The assembly handler loads the outgoing TCB and reads PSP. It calls `nxt_port_check_context_save()` on MSP before writing the software frame.
2. The handler saves R4?R11 and EXC_RETURN on the outgoing stack and writes the updated PSP to the outgoing TCB. With floating-point context support enabled, an extended frame also requires the software save of S16?S31.
3. `nxt_scheduler_pendsv_commit()` commits the scheduler decision and returns the selected TCB. The assembly checks the returned TCB and the saved stack pointer before restoring it.
4. The handler restores R4?R11 and the selected task's EXC_RETURN. It restores S16?S31 for an extended frame when floating-point support is enabled.
5. It writes the selected PSP, executes DSB and ISB, and branches to the saved EXC_RETURN. The processor restores the selected hardware frame and resumes Thread mode.

```text
Lower addresses                          Higher addresses
saved SP -> [R4?R11, EXC_RETURN] [optional S16?S31] [hardware frame]
              restored by the port                    restored by CPU
```

The first task starts through bootstrap SVC. The port builds an initial frame at task creation so this path can restore the task without an outgoing context.

## Qualification checks

Exercise first-task start, higher-priority preemption, equal-priority rotation, ISR wakeup, register preservation and stack guard failure on target. Validate extended frames separately when enabling floating-point context support. The Test-Proj firmware profiles use the software floating-point ABI.
