# NxtCore-SRT First Pre-Release Readiness

**Review date:** 2026-12-12  
**Planned pre-release decision:** 2026-12-23 (Sri Lanka time)  
**Current decision:** **NO-GO — preparation is in progress; release gates remain open.**

This document turns the first-release review and the 2026-12-12 hardware report
into a release preparation plan. It does not declare the current tree a release
candidate, tag a version, or authorize publication.

## Current position

The current evidence supports continued pre-release work, not a stable release
claim:

- The 2026-12-12 report records 22/22 listed hardware regression cases passing
  on a NUCLEO-F401RE with NxTrace enabled and no analyzer-reported trace drops.
- Four short Saleae tick captures completed. They show useful initial timing
  distributions, but are single captures and do not establish worst-case bounds.
- IRQ-wakeup capture is incomplete: the analyzer saw no transitions on channels
  1–3 and produced no latency pairs.
- The report does not tie those hardware captures to a recorded source commit,
  so they cannot yet qualify a release candidate.
- The existing release review identifies open task lifecycle, syscall safety,
  timeout race, stack/wraparound, timing, documentation, and packaging gates.
- No tracked project license or third-party notice file was found by the
  previous release review. Redistribution terms remain unresolved.

The hardware test report is at
[`../../../../hardware-test-results/full-test-report-2026-12-12.md`](../../../../hardware-test-results/full-test-report-2026-12-12.md).
The detailed gate descriptions remain in
[`first-release-review.md`](first-release-review.md) and
[`architecture-correctness-checklist.md`](architecture-correctness-checklist.md).

## Release scope to freeze

Before building a candidate, publish a short support contract that names:

- Supported port and board: Cortex-M4 / STM32F401RE / NUCLEO-F401RE, if that
  remains the only qualified hardware target.
- Supported scheduler policy and the exact production Kconfig profile.
- Supported public APIs and enabled components, including which operations
  block, which are nonblocking, and which may be called from trusted ISRs.
- Static storage and object lifetime requirements; trusted-task security model;
  callback restrictions; stack and interrupt-priority constraints.
- Explicit exclusions: MPU isolation, priority inheritance, tickless idle,
  SMP, EDF/RMS, and any other unimplemented or unqualified capabilities.
- API/ABI version and migration policy. Do not call ABI version 2 frozen until
  its compatibility promise is agreed and documented.

Use the release profile for the candidate, not the trace-heavy soak profile or
the GPIO benchmark profiles. Record the resolved `.config` and compiler flags
with every artifact. The exact candidate Kconfig has not yet been selected in
this preparation pass.

## Go/no-go gates

Every gate must have a linked result or reviewed disposition before publication.

| Gate | Status | Required evidence |
|---|---|---|
| Release scope and API/ABI | OPEN | Approved support matrix, compatibility version, limitations and migration notes |
| Task lifecycle on target | OPEN | Return/self-destroy, deletion restrictions, suspend/resume, TCB reuse, grant revocation and scheduler invariants through SVC/PendSV |
| Synchronization and timers | OPEN | Timeout-versus-give, mutex handoff/recursion, event ANY/ALL/auto-clear/destroy, timer stop/rearm/destroy, same-tick expirations under IRQ load |
| Syscall and object validation | OPEN | Malformed request, stack origin/alignment/overflow, bad pointers, stale/wrong objects, permission denial, unsupported contexts and disabled services on target |
| Stack and counter boundaries | OPEN | Tick/cycle wraparound, timeout boundaries, minimum stack, guards, alignment, and FPU context for the declared support scope |
| Timing qualification | OPEN | Correctly wired Saleae IRQ capture; repeated tick, interrupt-mask, wakeup, context-switch and ISR-to-task measurements at documented maximum loads; acceptance limits |
| Documentation and comments | OPEN | Function-by-function semantic comment review and support documentation with no stale or corrupted text |
| Build, warnings and CI | OPEN | Reproducible Debug/Release and component matrix; host and target CI evidence; relevant warnings/static-analysis findings reviewed |
| Final regression and soak | OPEN | Full suite and uninterrupted 24-hour soak on the frozen candidate; source commit, toolchain, config, firmware hashes, specs and analyzer versions archived |
| Distribution and maintenance | OPEN | Project license, third-party notices, versioned artifact, release notes, known limitations, supported board/toolchain, reporting and maintenance policy |

## Preparation sequence

### 1. Freeze scope and configuration

- [ ] Agree the supported API, ABI version, board, compiler and Kconfig profile.
- [ ] Produce the public support matrix and known limitations.
- [ ] Confirm ISR-safe APIs, allowed interrupt priorities, timer callback rules,
  object storage lifetime, and trusted-task assumptions.
- [ ] Keep benchmark and trace instrumentation out of the production profile
  unless explicitly intended and measured.

### 2. Close correctness gates

- [ ] Add/run the target lifecycle cases listed in R02 of
  `first-release-review.md`.
- [ ] Add/run timeout race and destruction cases listed in R03.
- [ ] Add/run malformed syscall and object validation cases listed in R04.
- [ ] Add/run wraparound and stack boundary cases listed in R06.
- [ ] Resolve correctness-relevant compiler and static-analysis findings.

### 3. Complete timing capture

- [ ] Wire Saleae to PB0 tick, PB1 ISR and PB10 worker markers, plus the
  external PA0 trigger; verify each signal on the intended analyzer channel.
- [ ] Repeat each tick scenario and the IRQ-wakeup scenario; include the
  documented maximum task/object/transfer loads.
- [ ] Measure maximum interrupt masking, IRQ-to-ISR response, ISR-to-worker
  wakeup, context switch and tick cost separately.
- [ ] Set acceptance limits before comparing results; archive raw captures,
  CSV files, analyzer JSON, firmware hashes, clock and sample-rate metadata.

### 4. Package and qualify one candidate

- [ ] Resolve license and third-party redistribution terms; add the approved
  license and notices.
- [ ] Freeze the source commit and create a clean candidate build directory.
- [ ] Record compiler/tool versions, CMake options, Kconfig, build flags and
  hashes for all release artifacts.
- [ ] Run host tests, firmware build matrix, and the full hardware regression
  suite against that exact source revision.
- [ ] Run the uninterrupted 24-hour soak on the same candidate and archive
  its trace and analysis.
- [ ] Review all open high/critical issues, documentation, release notes and
  installation instructions. Hold the go/no-go review.

## Artifact manifest required for a candidate

The release folder should contain at minimum:

- Versioned firmware/library artifacts and SHA-256 hashes.
- Source commit ID and a clean-tree confirmation.
- Compiler, build tools, resolved Kconfig, and exact build commands.
- Supported board/port and API/ABI compatibility statement.
- Test summary with individual host, firmware, hardware, soak and timing
  results, plus raw trace/capture links.
- Release notes, known limitations, license and third-party notices.

Do not reuse the existing `ReleaseSoak` configuration as the production
configuration without reviewing the trace/channel settings. The report's
current captures are qualification evidence for the tested scenarios, not
candidate artifacts until they are rebuilt and rerun from the frozen commit.

## Decision rule

The 23 December date is a target, not a requirement. If a correctness, licensing,
source-provenance, timing, regression, or soak gate remains open, move the date
and keep the release at **NO-GO**. Any code change after candidate qualification
requires a clean rebuild, affected test reruns, full hardware regression, and a
new 24-hour soak before publication.

