# First-release architecture reassessment

Review date: 2026-12-07. Scope: first-party API, kernel and port documentation scan, targeted source reassessment, and existing correctness evidence. This is not an independent exhaustive proof of every path. Vendor code and hardware execution were not audited in this pass.

## Assessment

NxtCore-SRT is a promising early RTOS with useful hardware evidence, but commercial release readiness is not yet demonstrated. The 24-hour PASS supports the tested configuration and workload. It does not establish worst-case timing, arbitrary interleavings, isolation, or all lifecycle boundaries. Freeze features and close the release gates below before calling the first version stable.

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

## Comment consistency findings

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
