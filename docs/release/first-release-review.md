# First-release architecture reassessment

Review date: 2026-12-07. Scope: first-party API, kernel and port documentation scan, targeted source reassessment, and existing correctness evidence. This is not an independent exhaustive proof of every path. Vendor code and hardware execution were not audited in this pass.

## Pre-release documentation pass, 2026-12-11

- Scanned the tracked NxtCore text files for file-banner identity and formatting. Corrected the scheduler firmware test banners and reviewed the public API and syscall declarations for Doxygen contract structure.
- Updated the public ISR overview, binary semaphore contract, mailbox validation and snapshot comments, and missing public return descriptions. The revision reorganizes current guides, design references, release records and historical drafts.
- Replaced the historical PendSV example with the current save, commit and restore flow. The old example omitted the stack-bound check and saved EXC_RETURN.
- The repository has no tracked project license or notice file. Confirm redistribution terms and package third-party notices before publishing.
- Verification passed for 9 host tests, both ReleaseSoak and Minimal firmware builds, and warning-free Doxygen and NxtDoc generation. Source and generated documentation links were checked.
- R07 remains open for a function-by-function semantic audit of private contracts beyond the targeted review. Hardware validation, timing bounds and final soak qualification remain open.

## Assessment

NxtCore-SRT is a promising early RTOS with useful hardware evidence, but commercial release readiness is not yet demonstrated. The 24-hour PASS supports the tested configuration and workload. It does not establish worst-case timing, arbitrary interleavings, isolation, or all lifecycle boundaries. Freeze features and close the release gates below before calling the first version stable.

## Hardware evidence update, 2026-12-12

- The full-test report records 22/22 hardware regression cases passing on the
  NUCLEO-F401RE, with 66,749 analyzed NxTrace events and no reported trace loss.
- Four Saleae tick captures completed. They are short, single captures and do
  not establish worst-case timing. IRQ-wakeup analysis is incomplete because
  the required trigger, ISR, and worker signals were not captured on the
  analyzer inputs.
- The capture set is not tied to a recorded source commit. It is baseline
  evidence and does not close R01 or qualify a release candidate.
- First-pre-release preparation remains **NO-GO** until the open correctness,
  timing, provenance, soak, and distribution gates are closed. See the
  [pre-release readiness plan](pre-release-readiness-2026-12-12.md) and
  [full hardware report](../../../../hardware-test-results/full-test-report-2026-12-12.md).

## What is good

- Scheduler, scheduling policy and processor port have separate responsibilities.
- Caller-owned storage makes allocation and object lifetime visible to applications.
- Dedicated typed API/syscall wrappers and explicit table handlers make service contracts reviewable. Shared private SVC invocation avoids duplicated architecture entry logic.
- Registry membership, object identity, permission checks and request framing provide defensive validation.
- Host regressions exercise real wrappers, handlers and component backends. Firmware builds cover enabled and disabled components.
- Trace invariants and the hardware soak provide useful behavioral evidence beyond compilation.

## What needs improvement

- Critical sections include copies and object/wait-list scans. Interrupt latency depends on configured sizes and population; average tick measurements do not establish worst-case bounds.
- Timer callbacks execute during masked tick processing. Callback duration directly affects interrupt response. Document and measure bounded, nonblocking callbacks for this release.
- Logical privilege checks provide no MPU/CONTROL isolation. Treat applications as trusted; do not advertise protection from malicious or corrupted tasks.
- Priority inheritance is absent. Bound mutex hold times and analyze priority inversion for supported applications; do not promise unrestricted hard-real-time suitability.
- The kernel core file contains many service handlers. Typed routing is clearer, but a later behavior-preserving split into component-owned privileged handlers would improve maintenance. Avoid another generic dispatcher.
- Private backend declarations remain in component headers. Release installation should distinguish supported application headers from internal headers; document that direct backend access is unsupported.
- Queue, mailbox, stream and pool operations do not implement blocking waits. Publish the exact support matrix and error behavior. Mailbox/stream static lifetime is an explicit limitation.
- Host transport mocks do not prove SVC validation, exception stacking, PendSV behavior or actual interrupt interleavings. Hardware testing is a release gate.

## Historical comment consistency findings, 2026-12-07

The syscall header now documents all 76 functions with brief, parameter directions and returns. The wider tree still mixes Doxygen retval-only blocks, short implementation comments, and full function contracts. Retval-only descriptions are useful but do not satisfy the requested explicit return convention. Do not mechanically invent contracts from parameter names.

This pass corrected a stale stream validation warning and missing range-validation parameter documentation. Preserve file banners, section order and CRLF. Prioritize public headers and safety-sensitive internal functions; notes should explain constraints rather than repeat the brief.

### Parameterized documentation blocks lacking both return and retval

- `kernel/core/nxt_kernel.h`: 1 blocks need manual classification (including possible macros). 
- `kernel/core/nxt_object.c`: 1 blocks need manual classification (including possible macros). 
- `kernel/core/nxt_object.h`: 1 blocks need manual classification (including possible macros). 
- `kernel/panic/nxt_panic.c`: 3 blocks need manual classification (including possible macros). 
- `kernel/panic/nxt_panic.h`: 6 blocks need manual classification (including possible macros). 
- `kernel/scheduler/nxt_scheduler.c`: 10 blocks need manual classification (including possible macros). 
- `kernel/scheduler/nxt_scheduler.h`: 5 blocks need manual classification (including possible macros). 
- `kernel/scheduler/nxt_scheduler_policy.c`: 2 blocks need manual classification (including possible macros). 
- `kernel/scheduler/nxt_scheduler_policy.h`: 3 blocks need manual classification (including possible macros). 
- `kernel/scheduler/policy/nxt_policy_edf.c`: 3 blocks need manual classification (including possible macros). 
- `kernel/scheduler/policy/nxt_policy_fixed_priority.c`: 3 blocks need manual classification (including possible macros). 
- `kernel/scheduler/policy/nxt_policy_priority_rr.c`: 3 blocks need manual classification (including possible macros). 
- `kernel/scheduler/policy/nxt_policy_rms.c`: 3 blocks need manual classification (including possible macros). 
- `kernel/stats/nxt_cpu_stats.h`: 3 blocks need manual classification (including possible macros). 
- `kernel/sync/event_flag/nxt_event_flags.c`: 2 blocks need manual classification (including possible macros). 
- `kernel/sync/mutex/nxt_mutex.c`: 2 blocks need manual classification (including possible macros). 
- `kernel/syscall/nxt_syscall.c`: 1 blocks need manual classification (including possible macros). 
- `kernel/syscall/nxt_syscall_handler.c`: 2 blocks need manual classification (including possible macros). 
- `kernel/task/nxt_idle_task.c`: 1 blocks need manual classification (including possible macros). 
- `kernel/task/nxt_stack.h`: 1 blocks need manual classification (including possible macros). 
- `kernel/timer/nxt_timeout.c`: 1 blocks need manual classification (including possible macros). 
- `kernel/timer/nxt_timeout.h`: 4 blocks need manual classification (including possible macros). 
- `kernel/timer/nxt_timer.c`: 1 blocks need manual classification (including possible macros). 
- `kernel/timer/nxt_timer.h`: 1 blocks need manual classification (including possible macros). 
- `kernel/utils/nxt_list.h`: 5 blocks need manual classification (including possible macros). 
- `port/arch/arm/cortex_m4/nxt_port.c`: 1 blocks need manual classification (including possible macros). 
- `port/include/nxt_port.h`: 3 blocks need manual classification (including possible macros). 

## First-release checklist

- [ ] R01 Re-run hardware regressions on the final source revision, then repeat the 24-hour soak. Archive firmware, source commit, compiler, configuration, specifications and analyzer revision.
- [ ] R02 Exercise task return/self-destroy, idle/blocked/owner destroy rejection, suspend/resume, TCB reuse and grant revocation through real SVC/PendSV. Check each scheduler state/list invariant.
- [ ] R03 Exercise semaphore timeout versus give, mutex transfer/recursion, event ANY/ALL/auto-clear/destroy, timer stop/rearm/destroy and same-tick expirations under interrupt load.
- [ ] R04 Verify malformed SVC requests, stack origin, alignment, overflow, null outputs, wrong/stale objects, capability denial, unsupported contexts and disabled services on target.
- [ ] R05 Measure maximum interrupt masking, wakeup latency, context switch and tick duration across documented maximum object/task/transfer counts. Record CPU clock and timestamp units.
- [ ] R06 Check tick/cycle wraparound and timeout boundaries with accelerated tests. Validate minimum stack, guard handling, alignment and FPU context on supported hardware.
- [ ] R07 Complete function-comment audit against actual behavior: brief, every parameter and direction, return, and useful notes. Resolve stale claims and encoding corruption without broad reformatting.
- [ ] R08 Freeze ABI/API version 2, publish migration notes, supported configuration/component matrix, callback/ISR rules and object-storage lifetime requirements.
- [ ] R09 Review compiler warnings and static-analysis findings; classify and resolve correctness-relevant findings. Require reproducible builds and the host/target matrix in CI.
- [ ] R10 Establish license and third-party notices, supported board/toolchain, versioned release artifacts, known limitations, issue reporting and maintenance policy.

Recommended order: R07/R08 contract cleanup, R02-R04 correctness hardware cases, R05/R06 bounds, then R01 final soak and R09/R10 packaging. Keep unchecked gates open until evidence is attached. Certification and security isolation are separate future objectives, not claims supported by this review.


## Proposed first pre-release timeline

**Target pre-release: Wednesday, 23 December 2026.** Dates use Sri Lanka time. This plan
assumes one STM32F401RE bench, regular access to the Saleae analyzer, and a
feature freeze starting 11 December. Scope decisions, bug fixes, regression
coverage, and documentation can proceed during the freeze.

| Dates | Milestone | Exit evidence |
| --- | --- | --- |
| 11-15 December | Baseline the API, ABI, and supported configuration. Close documentation and warning findings that affect evaluation. Prepare notices and artifacts in parallel. R07-R10 | Scope, known limitations, documented ISR and callback rules, and a review of correctness-relevant warnings. |
| 16-18 December | Run targeted hardware regressions and timing measurements. Resolve findings that block evaluation, then freeze the pre-release build. R02-R06, R09 | Passing targeted tests, timing and boundary evidence for the published scope, and archived firmware and configuration. |
| 21-22 December | Run the full hardware regression suite, then complete the uninterrupted 24-hour soak on the same frozen build. R01 | Passing hardware suite and completed soak report tied to the exact source revision, firmware, and trace. |
| 23 December | Make the go/no-go decision, then publish the verified pre-release for evaluation if the gates pass. | Passing qualification evidence, versioned artifacts, pre-release notes, known limitations, and distribution notices. |
| 24 December | Reserve a day for packaging or publication delays and review of test evidence. | Publish only after the go/no-go review passes. |

Treat the previously reported soak as baseline evidence. The pre-release build
needs its own recorded pass. If a gate remains open after the buffer, move the
pre-release date. A firmware fix after the freeze requires a new build,
a rerun of the affected checks, and a fresh full hardware regression and
24-hour soak before the pre-release decision.

The first stable release has a separate decision after pre-release feedback,
closure of remaining release gates, and qualification of the final revision.

## ISR semaphore signalling

The public semaphore give function now serves tasks and trusted external
interrupts. Typed wrappers build the same ABI request. The invocation helper
routes task calls through SVC and external IRQ calls directly to the shared
dispatcher. Semaphore give, immediate semaphore take, tick read, event flags set and
queue send have ISR eligibility.
System exceptions and other services are rejected. The design uses the current
single-core PRIMASK port.

The shared handler validates storage, registration and object type. The SVC
path enforces task ownership. The peripheral give path uses trusted-driver
authority independently of the interrupted task. The existing semaphore
backend transfers a token to the oldest waiter or increments the count. On
wakeup it cancels the timeout, completes the pending wait and requests PendSV.
The dispatcher publishes the SVC result before restoring interrupts so that an
ISR cannot complete a wait and then have SVC overwrite the result.

Benefits: one public API, one table handler and one wakeup implementation.
The table denies ISR entry by default. ABI service IDs and request layout are
preserved. Event-flag reads also preserve their output on invocation failure.

Tradeoffs: the IRQ path builds a request on MSP and scans the object registry
with interrupts masked. Validation now holds the mask for more of the SVC path.
All external IRQs are trusted by this port policy. A writable memory range
check does not establish request ownership or provide isolation. Drivers must
quiesce the IRQ before semaphore destruction or reuse.

- [x] ISR01 Verify routing, blocked-wait completion, saturation, task ownership,
  unsupported contexts and saved-mask behavior in host regressions.
- [x] ISR02 Build the Release firmware matrix and disabled-component idle target.
- [ ] ISR03 Verify actual IRQ arrival around SVC and PendSV, nested IRQs,
  timeout-versus-give ordering, and single completion on hardware.
- [ ] ISR04 Measure MSP usage, interrupt masking and IRQ-to-task latency with
  tracing enabled and disabled, including full trace buffers and the largest
  supported registry. Repeat the soak on the release candidate.

Host tests simulate exception identity, mask state and scheduling. They do not
exercise processor exception entry or establish latency bounds.


The syscall policy review preserves existing startup access for immediate IPC
and configuration calls. Semaphore take requires NXT_NO_WAIT in bootstrap
and external IRQ context. The ISR take path avoids the interrupted task's
ownership and pending request. Timer creation explicitly carries KERNEL_ONLY
alongside BOOTSTRAP. All other operations retain their task and startup flags.
Hardware gates ISR03 and ISR04 also apply to the new ISR operations.


Direct ISR event-flags set rejects lists with more than eight enrolled
waiters before changing the bits. It uses the existing wait completion and
auto-clear logic. Direct ISR queue send requires NXT_NO_WAIT, copies at most
64 bytes and rejects source overlap with queue storage. A full queue returns
NXT_KERNEL_QUEUE_FULL. Queue send does not wake a consumer, so drivers can
signal a worker separately after a successful send.

These are initial API limits, not measured latency guarantees. The registry
lookup remains part of the masked work. On hardware, measure both operations
at their limits and check event timeout races, auto-clear, full queues and
the signal-after-send handoff.
